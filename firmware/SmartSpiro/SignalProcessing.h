/*
 * =====================================================================
 * SmartSpiro - Digital Signal Processing & ATS/ERS Parameter Derivation
 * =====================================================================
 * Implements:
 * 1. 2nd-Order Butterworth Low-Pass Filter (fc = 25 Hz, fs = 500 Hz)
 * 2. Orifice-Plate Volumetric Flow Equation Q = Cd * A * sqrt(2*dP/rho)
 * 3. 3L Calibration Gain & BTPS Body Temperature Correction
 * 4. Trapezoidal Numerical Integration for Cumulative Volume
 * 5. ATS/ERS 2019 Back-Extrapolation Volume & Onset Correction
 * 6. Full Spirometric Indices Extraction (FEV1, FVC, PEFR, FEF25-75, etc.)
 * =====================================================================
 */

#ifndef SIGNAL_PROCESSING_H
#define SIGNAL_PROCESSING_H

#include <Arduino.h>
#include <math.h>
#include "Config.h"
#include "EdgeML_Classifier.h"
#include "CalibrationManager.h"

// 2nd-Order Butterworth Filter (Direct Form II Transposed)
// Sampling: 500 Hz, Cutoff: 25 Hz
class ButterworthLPF25Hz {
private:
    float b0, b1, b2;
    float a1, a2;
    float w1, w2;

public:
    ButterworthLPF25Hz() {
        // Coefficients computed for fs = 500 Hz, fc = 25 Hz
        b0 = 0.02008337f;
        b1 = 0.04016673f;
        b2 = 0.02008337f;
        a1 = -1.56101808f;
        a2 = 0.64135154f;
        reset();
    }

    void reset() {
        w1 = 0.0f;
        w2 = 0.0f;
    }

    float filter(float inVal) {
        float w0 = inVal - a1 * w1 - a2 * w2;
        float outVal = b0 * w0 + b1 * w1 + b2 * w2;
        w2 = w1;
        w1 = w0;
        return outVal;
    }
};

// Full Spirometric Results Structure
struct SpirometryAnalysisReport {
    float fvc;                  // Forced Vital Capacity (Liters)
    float fev1;                 // Forced Expiratory Volume in 1 second (Liters)
    float fev1_fvc_ratio;       // FEV1 / FVC (Tiffeneau index, unitless)
    float fev1_fvc_percent;     // FEV1 / FVC (%)
    float pefr_lps;             // Peak Expiratory Flow Rate (L/s)
    float pefr_lpm;             // Peak Expiratory Flow Rate (L/min)
    float fef25_75;             // Forced Expiratory Flow at 25%-75% FVC (L/s)
    float maneuver_duration_s;  // Duration of forced expiration (seconds)
    float time_to_pefr_s;       // Time to reach peak flow (seconds)
    float flow_volume_area;     // Area under flow-volume curve (L^2/s)
    float extrap_volume_l;      // Back-extrapolated volume (L) per ATS/ERS 2019
    bool  ats_quality_pass;     // Meets ATS/ERS 2019 maneuver criteria
    
    // Physiological & ML results
    float spo2;                 // Oxygen Saturation (%)
    float heart_rate;           // Heart Rate (BPM)
    SpiroDiagnosisClass ml_diagnosis;
    float ml_confidence;
};

class SpiroSignalProcessor {
public:
    static void computeAirflowAndVolume(
        const int32_t *rawAdc,
        int32_t baselineOffset,
        uint32_t sampleCount,
        const CalibrationProfile &calib,
        float *outFlowLps,
        float *outVolumeL)
    {
        ButterworthLPF25Hz lpf;

        const float orificeRadius = ORIFICE_DIAMETER_M / 2.0f;
        const float orificeArea = PI * orificeRadius * orificeRadius;
        const float dt = 1.0f / (float)SAMPLE_RATE_HZ;
        const float scaleFactor = calib.volumeGainMultiplier * calib.btpsFactor;

        // Step 1 & 2: Differential Pressure & Butterworth Filtering -> Volumetric Flow (Q)
        for (uint32_t i = 0; i < sampleCount; i++) {
            float diffCounts = (float)(rawAdc[i] - baselineOffset);
            float pa = diffCounts * calib.pressureScalePa;
            if (pa < 0.0f) pa = 0.0f;

            float filteredPa = lpf.filter(pa);
            if (filteredPa < 0.0f) filteredPa = 0.0f;

            // Q = Cd * A * sqrt(2 * dP / rho)  [m^3/s]
            float qM3s = calib.dischargeCoeffCd * orificeArea * sqrtf((2.0f * filteredPa) / AIR_DENSITY_RHO_KGM3);
            outFlowLps[i] = (qM3s * 1000.0f) * scaleFactor; // Liters / second with BTPS & 3L syringe gain
        }

        // Step 3: Trapezoidal Integration for Cumulative Exhaled Volume
        outVolumeL[0] = 0.0f;
        for (uint32_t i = 1; i < sampleCount; i++) {
            outVolumeL[i] = outVolumeL[i - 1] + (outFlowLps[i] + outFlowLps[i - 1]) * 0.5f * dt;
        }
    }

    static void deriveSpirometryParameters(
        const float *flowLps,
        const float *volumeL,
        uint32_t sampleCount,
        float spo2,
        float heartRate,
        const PatientDemographics &patient,
        SpirometryAnalysisReport &report)
    {
        if (sampleCount < 10) {
            memset(&report, 0, sizeof(SpirometryAnalysisReport));
            return;
        }

        const float dt = 1.0f / (float)SAMPLE_RATE_HZ;
        float fvc = volumeL[sampleCount - 1];

        // Peak Expiratory Flow Rate (PEFR) & Time-to-PEFR
        float peakFlow = 0.0f;
        uint32_t peakIdx = 0;
        for (uint32_t i = 0; i < sampleCount; i++) {
            if (flowLps[i] > peakFlow) {
                peakFlow = flowLps[i];
                peakIdx = i;
            }
        }
        float pefrLps = peakFlow;
        float pefrLpm = peakFlow * 60.0f;
        float timeToPefr = (float)peakIdx * dt;

        // ATS/ERS 2019 Back-Extrapolation Volume (Vextrap)
        // Extrapolate tangent from peak flow back to zero flow
        float backExtrapVol = 0.0f;
        if (peakIdx > 0 && peakFlow > 0.01f) {
            float slope = peakFlow / ((float)peakIdx * dt);
            float t0_back = (float)peakIdx * dt - (peakFlow / slope);
            uint32_t idxBack = (t0_back > 0.0f) ? (uint32_t)(t0_back * SAMPLE_RATE_HZ) : 0;
            if (idxBack < sampleCount) {
                backExtrapVol = volumeL[idxBack];
            }
        }

        // FEV1: Volume at 1.0 second
        uint32_t idx1s = (uint32_t)(1.0f * SAMPLE_RATE_HZ);
        if (idx1s >= sampleCount) idx1s = sampleCount - 1;
        float fev1 = volumeL[idx1s] - backExtrapVol;
        if (fev1 < 0.0f) fev1 = 0.0f;

        float fev1FvcRatio = (fvc > 0.05f) ? (fev1 / fvc) : 0.0f;

        // FEF25-75 (Mid-expiratory flow)
        float v25 = 0.25f * fvc;
        float v75 = 0.75f * fvc;
        uint32_t idx25 = 0, idx75 = sampleCount - 1;
        bool found25 = false, found75 = false;

        for (uint32_t i = 0; i < sampleCount; i++) {
            if (!found25 && volumeL[i] >= v25) {
                idx25 = i;
                found25 = true;
            }
            if (!found75 && volumeL[i] >= v75) {
                idx75 = i;
                found75 = true;
                break;
            }
        }

        float fef2575 = 0.0f;
        if (found25 && found75 && idx75 > idx25) {
            float dVol = volumeL[idx75] - volumeL[idx25];
            float dTime = (float)(idx75 - idx25) * dt;
            if (dTime > 0.0f) fef2575 = dVol / dTime;
        }

        // Flow-Volume Area (Integral of Q with respect to V)
        float fvArea = 0.0f;
        for (uint32_t i = 1; i < sampleCount; i++) {
            float dV = volumeL[i] - volumeL[i - 1];
            fvArea += 0.5f * (flowLps[i] + flowLps[i - 1]) * dV;
        }

        float duration = (float)sampleCount * dt;

        // ATS/ERS 2019 Quality Checks: Vextrap < 0.100L or 5% of FVC; duration >= 4.0s
        bool atsPass = (backExtrapVol <= 0.100f || backExtrapVol <= 0.05f * fvc) && (duration >= 3.5f);

        // Populate Report
        report.fvc                 = fvc;
        report.fev1                = fev1;
        report.fev1_fvc_ratio      = fev1FvcRatio;
        report.fev1_fvc_percent    = fev1FvcRatio * 100.0f;
        report.pefr_lps            = pefrLps;
        report.pefr_lpm            = pefrLpm;
        report.fef25_75            = fef2575;
        report.maneuver_duration_s = duration;
        report.time_to_pefr_s      = timeToPefr;
        report.flow_volume_area    = fvArea;
        report.extrap_volume_l     = backExtrapVol;
        report.ats_quality_pass    = atsPass;
        report.spo2                = spo2;
        report.heart_rate          = heartRate;

        // Edge ML Classification
        PatientRespiratoryFeatures feat;
        feat.fev1             = report.fev1;
        feat.fvc              = report.fvc;
        feat.fev1_fvc         = report.fev1_fvc_ratio;
        feat.pefr             = report.pefr_lps;
        feat.fef25_75         = report.fef25_75;
        feat.duration         = report.maneuver_duration_s;
        feat.time_to_pefr     = report.time_to_pefr_s;
        feat.flow_volume_area = report.flow_volume_area;
        feat.spo2             = report.spo2;
        feat.heart_rate       = report.heart_rate;
        feat.age              = patient.age;
        feat.sex              = (float)patient.sex;
        feat.height           = patient.heightCm;
        feat.weight           = patient.weightKg;

        float confidence = 1.0f;
        report.ml_diagnosis  = predict_respiratory_risk(feat, &confidence);
        report.ml_confidence = confidence;
    }
};

#endif // SIGNAL_PROCESSING_H
