/*
 * =====================================================================
 * SmartSpiro - Telemetry & JSON Protocol Manager
 * =====================================================================
 * Streams high-speed raw flow curves, computed indices, vital signs,
 * and AI classifications over Serial / USB / Wi-Fi.
 * =====================================================================
 */

#ifndef TELEMETRY_H
#define TELEMETRY_H

#include <Arduino.h>
#include "SignalProcessing.h"

class SpiroTelemetry {
public:
    static void printHumanReadableReport(const SpirometryAnalysisReport &r) {
        Serial.println();
        Serial.println(F("=========================================================="));
        Serial.println(F("           SmartSpiro - Clinical Spirometry Report        "));
        Serial.println(F("=========================================================="));
        Serial.print(F("FEV1 (Forced Expiratory Volume 1s) : ")); Serial.print(r.fev1, 3); Serial.println(F(" L"));
        Serial.print(F("FVC  (Forced Vital Capacity)       : ")); Serial.print(r.fvc, 3); Serial.println(F(" L"));
        Serial.print(F("FEV1/FVC Ratio (Tiffeneau Index)   : ")); Serial.print(r.fev1_fvc_percent, 1); Serial.println(F(" %"));
        Serial.print(F("PEFR (Peak Expiratory Flow Rate)   : ")); Serial.print(r.pefr_lpm, 1); Serial.print(F(" L/min (")); Serial.print(r.pefr_lps, 2); Serial.println(F(" L/s)"));
        Serial.print(F("FEF25-75 (Mid-Expiratory Flow)     : ")); Serial.print(r.fef25_75, 3); Serial.println(F(" L/s"));
        Serial.print(F("Maneuver Exhalation Duration       : ")); Serial.print(r.maneuver_duration_s, 2); Serial.println(F(" s"));
        Serial.print(F("Time to Peak Flow (t_PEFR)         : ")); Serial.print(r.time_to_pefr_s * 1000.0f, 0); Serial.println(F(" ms"));
        Serial.print(F("Flow-Volume Loop Area              : ")); Serial.print(r.flow_volume_area, 3); Serial.println(F(" L^2/s"));
        Serial.print(F("Back-Extrapolated Volume (Vextrap) : ")); Serial.print(r.extrap_volume_l * 1000.0f, 0); Serial.println(F(" mL"));
        Serial.print(F("ATS/ERS 2019 Quality Criteria      : ")); Serial.println(r.ats_quality_pass ? F("PASSED (Acceptable)") : F("BORDERLINE / REPEAT"));
        Serial.println(F("----------------------------------------------------------"));
        Serial.print(F("Oxygen Saturation (SpO2)           : ")); Serial.print(r.spo2, 1); Serial.println(F(" %"));
        Serial.print(F("Resting Heart Rate                 : ")); Serial.print(r.heart_rate, 0); Serial.println(F(" BPM"));
        Serial.println(F("----------------------------------------------------------"));
        Serial.print(F("Edge AI Risk Classification        : ")); Serial.println(get_diagnosis_string(r.ml_diagnosis));
        Serial.print(F("Classification Confidence          : ")); Serial.print(r.ml_confidence * 100.0f, 1); Serial.println(F(" %"));
        Serial.println(F("=========================================================="));
        Serial.println();
    }

    static void streamJsonPacket(
        const SpirometryAnalysisReport &r,
        const float *flowLps,
        const float *volumeL,
        uint32_t sampleCount)
    {
        // JSON Packet header
        Serial.print(F("{\"type\":\"SMARTSPIRO_REPORT\","));
        Serial.print(F("\"fev1\":")); Serial.print(r.fev1, 3); Serial.print(F(","));
        Serial.print(F("\"fvc\":")); Serial.print(r.fvc, 3); Serial.print(F(","));
        Serial.print(F("\"fev1_fvc\":")); Serial.print(r.fev1_fvc_percent, 2); Serial.print(F(","));
        Serial.print(F("\"pefr_lpm\":")); Serial.print(r.pefr_lpm, 2); Serial.print(F(","));
        Serial.print(F("\"pefr_lps\":")); Serial.print(r.pefr_lps, 3); Serial.print(F(","));
        Serial.print(F("\"fef2575\":")); Serial.print(r.fef25_75, 3); Serial.print(F(","));
        Serial.print(F("\"duration\":")); Serial.print(r.maneuver_duration_s, 2); Serial.print(F(","));
        Serial.print(F("\"time_to_pefr\":")); Serial.print(r.time_to_pefr_s, 3); Serial.print(F(","));
        Serial.print(F("\"fv_area\":")); Serial.print(r.flow_volume_area, 3); Serial.print(F(","));
        Serial.print(F("\"ats_pass\":")); Serial.print(r.ats_quality_pass ? "true" : "false"); Serial.print(F(","));
        Serial.print(F("\"spo2\":")); Serial.print(r.spo2, 1); Serial.print(F(","));
        Serial.print(F("\"heart_rate\":")); Serial.print(r.heart_rate, 1); Serial.print(F(","));
        Serial.print(F("\"diagnosis_code\":")); Serial.print((int)r.ml_diagnosis); Serial.print(F(","));
        Serial.print(F("\"diagnosis_text\":\"")); Serial.print(get_diagnosis_string(r.ml_diagnosis)); Serial.print(F("\","));
        Serial.print(F("\"confidence\":")); Serial.print(r.ml_confidence, 3); Serial.print(F(","));

        // Subsample curve for lightweight telemetry (e.g. 100 points)
        Serial.print(F("\"flow_samples\":["));
        uint32_t step = (sampleCount > 120) ? (sampleCount / 100) : 1;
        bool first = true;
        for (uint32_t i = 0; i < sampleCount; i += step) {
            if (!first) Serial.print(F(","));
            Serial.print(flowLps[i], 2);
            first = false;
        }
        Serial.print(F("],"));

        Serial.print(F("\"volume_samples\":["));
        first = true;
        for (uint32_t i = 0; i < sampleCount; i += step) {
            if (!first) Serial.print(F(","));
            Serial.print(volumeL[i], 2);
            first = false;
        }
        Serial.println(F("]}"));
    }
};

#endif // TELEMETRY_H
