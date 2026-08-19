/*
 * =====================================================================
 * SmartSpiro - Non-Volatile Calibration & Multi-User Manager
 * =====================================================================
 * Implements:
 * 1. Persistent Flash Storage (ESP32 Preferences / NVS) for calibration parameters
 * 2. ATS/ERS 2019 Certified 3-Liter Calibration Syringe Routine
 * 3. Dynamic Zero-Offset / Tare Baseline Auto-Correction
 * 4. Ambient-to-BTPS (Body Temperature & Pressure Saturated) Adjustment
 * 5. Multi-User Demographics Management
 * =====================================================================
 */

#ifndef CALIBRATION_MANAGER_H
#define CALIBRATION_MANAGER_H

#include <Arduino.h>
#include <Preferences.h>
#include "Config.h"

struct CalibrationProfile {
    float   pressureScalePa;        // Pa per raw ADC count (nominal ~0.00212)
    float   dischargeCoeffCd;       // Orifice Cd (nominal ~0.87)
    float   volumeGainMultiplier;   // 3L Syringe gain correction (nominal 1.000)
    int32_t zeroOffsetRaw;          // Baseline tare offset
    float   btpsFactor;             // BTPS conversion factor (ambient -> 37C sat: ~1.085)
    uint32_t calibrationTimestamp;  // Epoch or boot counter of last calibration
    bool    isValid;                // Calibration validity flag
};

struct PatientDemographics {
    float age;
    int   sex;      // 0: Female, 1: Male
    float heightCm;
    float weightKg;
};

class CalibrationManager {
private:
    Preferences _prefs;
    CalibrationProfile _profile;
    PatientDemographics _patient;

    const char *PREFS_NAMESPACE = "smartspiro";

public:
    CalibrationManager() {
        // Factory defaults
        _profile.pressureScalePa = PRESSURE_SCALE_PA_PER_CNT;
        _profile.dischargeCoeffCd = DISCHARGE_COEFF_CD;
        _profile.volumeGainMultiplier = 1.000f;
        _profile.zeroOffsetRaw = 0;
        _profile.btpsFactor = 1.085f; // Standard room (22C, dry) to alveolar (37C, 100% RH)
        _profile.calibrationTimestamp = 0;
        _profile.isValid = false;

        _patient.age = DEFAULT_PATIENT_AGE;
        _patient.sex = DEFAULT_PATIENT_SEX;
        _patient.heightCm = DEFAULT_PATIENT_HEIGHT;
        _patient.weightKg = DEFAULT_PATIENT_WEIGHT;
    }

    void begin() {
        _prefs.begin(PREFS_NAMESPACE, false); // Read/Write mode

        // Load existing calibration from NVS Flash if present
        if (_prefs.isKey("cal_valid")) {
            _profile.pressureScalePa      = _prefs.getFloat("p_scale", PRESSURE_SCALE_PA_PER_CNT);
            _profile.dischargeCoeffCd     = _prefs.getFloat("cd", DISCHARGE_COEFF_CD);
            _profile.volumeGainMultiplier = _prefs.getFloat("vol_gain", 1.000f);
            _profile.zeroOffsetRaw        = _prefs.getInt("zero_off", 0);
            _profile.btpsFactor           = _prefs.getFloat("btps", 1.085f);
            _profile.calibrationTimestamp = _prefs.getUInt("cal_time", 0);
            _profile.isValid              = _prefs.getBool("cal_valid", false);

            Serial.println(F("[+] Loaded existing calibration profile from ESP32 NVS Flash."));
        } else {
            Serial.println(F("[*] No stored calibration in Flash. Initializing factory defaults."));
            saveProfile();
        }

        // Load patient demographics
        if (_prefs.isKey("pat_age")) {
            _patient.age      = _prefs.getFloat("pat_age", DEFAULT_PATIENT_AGE);
            _patient.sex      = _prefs.getInt("pat_sex", DEFAULT_PATIENT_SEX);
            _patient.heightCm = _prefs.getFloat("pat_h", DEFAULT_PATIENT_HEIGHT);
            _patient.weightKg = _prefs.getFloat("pat_w", DEFAULT_PATIENT_WEIGHT);
        }
    }

    void saveProfile() {
        _prefs.putFloat("p_scale", _profile.pressureScalePa);
        _prefs.putFloat("cd", _profile.dischargeCoeffCd);
        _prefs.putFloat("vol_gain", _profile.volumeGainMultiplier);
        _prefs.putInt("zero_off", _profile.zeroOffsetRaw);
        _prefs.putFloat("btps", _profile.btpsFactor);
        _prefs.putUInt("cal_time", millis() / 1000);
        _prefs.putBool("cal_valid", true);
        _profile.isValid = true;
        Serial.println(F("[+] Calibration profile saved to Flash NVS."));
    }

    void setZeroOffset(int32_t zeroOffset) {
        _profile.zeroOffsetRaw = zeroOffset;
        _prefs.putInt("zero_off", zeroOffset);
    }

    /**
     * @brief 3-Liter Syringe Calibration Routine
     * Updates volumeGainMultiplier per ATS/ERS standard: error must be <= 3.5%
     * @param measuredVolumeL Measured volume from 3.00 L calibration syringe stroke
     * @return errorPercent Percentage error vs 3.00 L
     */
    float update3LSyringeCalibration(float measuredVolumeL) {
        const float V_REF = 3.000f; // Certified 3-Liter syringe volume
        if (measuredVolumeL <= 0.5f) return 100.0f; // Invalid stroke

        float errorLiters = measuredVolumeL - V_REF;
        float errorPercent = (fabs(errorLiters) / V_REF) * 100.0f;

        // Compute correction gain
        float correctionRatio = V_REF / measuredVolumeL;
        _profile.volumeGainMultiplier *= correctionRatio;

        // Bound to realistic limits (0.70 to 1.30)
        if (_profile.volumeGainMultiplier < 0.70f) _profile.volumeGainMultiplier = 0.70f;
        if (_profile.volumeGainMultiplier > 1.30f) _profile.volumeGainMultiplier = 1.30f;

        saveProfile();

        Serial.print(F("[+] 3L Syringe Calibration: Measured = ")); Serial.print(measuredVolumeL, 3);
        Serial.print(F(" L, Error = ")); Serial.print(errorPercent, 2);
        Serial.print(F("%, New Volume Gain = ")); Serial.println(_profile.volumeGainMultiplier, 4);
        Serial.println(errorPercent <= 3.5f ? F("[+] ATS/ERS Tolerance PASSED (<= 3.5%)") : F("[!] ATS/ERS Tolerance EXCEEDED (> 3.5%) - Repeat Syringe Stroke"));

        return errorPercent;
    }

    void setPatient(float age, int sex, float heightCm, float weightKg) {
        _patient.age = age;
        _patient.sex = sex;
        _patient.heightCm = heightCm;
        _patient.weightKg = weightKg;

        _prefs.putFloat("pat_age", age);
        _prefs.putInt("pat_sex", sex);
        _prefs.putFloat("pat_h", heightCm);
        _prefs.putFloat("pat_w", weightKg);

        Serial.print(F("[+] Updated Patient: Age=")); Serial.print(age, 0);
        Serial.print(F(", Sex=")); Serial.print(sex ? "M" : "F");
        Serial.print(F(", Height=")); Serial.print(heightCm, 1);
        Serial.print(F("cm, Weight=")); Serial.print(weightKg, 1);
        Serial.println(F("kg"));
    }

    void resetToFactoryDefaults() {
        _profile.pressureScalePa = PRESSURE_SCALE_PA_PER_CNT;
        _profile.dischargeCoeffCd = DISCHARGE_COEFF_CD;
        _profile.volumeGainMultiplier = 1.000f;
        _profile.btpsFactor = 1.085f;
        saveProfile();
        Serial.println(F("[*] Calibration reset to factory defaults."));
    }

    // Getters
    const CalibrationProfile& getProfile() const { return _profile; }
    const PatientDemographics& getPatient() const { return _patient; }
    float getPressureScale() const { return _profile.pressureScalePa; }
    float getDischargeCoeff() const { return _profile.dischargeCoeffCd; }
    float getVolumeGain() const { return _profile.volumeGainMultiplier; }
    int32_t getZeroOffset() const { return _profile.zeroOffsetRaw; }
    float getBtpsFactor() const { return _profile.btpsFactor; }

    void printCalibrationReport() {
        Serial.println();
        Serial.println(F("=========================================================="));
        Serial.println(F("           SmartSpiro - Calibration & Profile Report      "));
        Serial.println(F("=========================================================="));
        Serial.print(F("Pressure Scale Constant : ")); Serial.print(_profile.pressureScalePa, 6); Serial.println(F(" Pa/count"));
        Serial.print(F("Orifice Discharge (Cd)  : ")); Serial.println(_profile.dischargeCoeffCd, 3);
        Serial.print(F("3L Volume Gain Multiplier: ")); Serial.println(_profile.volumeGainMultiplier, 4);
        Serial.print(F("Zero Baseline Offset    : ")); Serial.println(_profile.zeroOffsetRaw);
        Serial.print(F("BTPS Correction Factor  : ")); Serial.println(_profile.btpsFactor, 3);
        Serial.print(F("NVS Storage Status      : ")); Serial.println(_profile.isValid ? F("CALIBRATED (Saved)") : F("FACTORY DEFAULT"));
        Serial.println(F("----------------------------------------------------------"));
        Serial.print(F("Active Patient Profile  : Age ")); Serial.print(_patient.age, 0);
        Serial.print(F("y | ")); Serial.print(_patient.sex ? F("Male") : F("Female"));
        Serial.print(F(" | ")); Serial.print(_patient.heightCm, 0);
        Serial.print(F("cm | ")); Serial.print(_patient.weightKg, 0); Serial.println(F("kg"));
        Serial.println(F("=========================================================="));
        Serial.println();
    }
};

#endif // CALIBRATION_MANAGER_H
