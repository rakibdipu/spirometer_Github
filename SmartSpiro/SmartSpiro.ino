/*
 * =====================================================================
 * SmartSpiro - AI & IoT Enabled Portable Spirometer & Pulse Oximeter
 * =====================================================================
 * Target: ESP32-S3 (Offline Standalone Edge AI Execution)
 * Sensors:
 *   - Differential Pressure: HX710B 24-bit ADC + MPS20N0040D
 *   - Pulse Oximeter: MAX30102 (Red / IR Optical PPG)
 *   - Display: SSD1306 128x64 I2C OLED
 *
 * Signal Processing:
 *   - 500 Hz hardware sampling
 *   - 2nd-order Butterworth LPF (fc = 25 Hz)
 *   - NVS Flash Persistent 3L Syringe Calibration Manager
 *   - Multi-User Demographics profile switcher
 * Author: MD. Rakib Hassan Dipu (@rakibdipu)
 * Contact: rakibdipu007@gmail.com
 * =====================================================================
 */

#include <Arduino.h>
#include <Wire.h>

#include "Config.h"
#include "CalibrationManager.h"
#include "HX710B_Driver.h"
#include "MAX30102_Driver.h"
#include "EdgeML_Classifier.h"
#include "SignalProcessing.h"
#include "OLED_UI.h"
#include "Telemetry.h"

// System Managers & Hardware Drivers
CalibrationManager calibManager;
HX710BSensor       pressureSensor(PIN_HX710_DOUT, PIN_HX710_SCK);
MAX30102Sensor     pulseOximeter(MAX30102_I2C_ADDRESS);
SpiroOLEDUI        oledUI;

// Data Buffers
int32_t rawAdcBuffer[MAX_SAMPLES];
float   flowBufferLps[MAX_SAMPLES];
float   volumeBufferL[MAX_SAMPLES];
uint32_t totalSamplesAcquired = 0;

// Analysis Report & Vitals
SpirometryAnalysisReport analysisReport;
float measuredSpO2 = 98.0f;
float measuredHeartRate = 75.0f;

// System State Machine
enum DeviceState {
    STATE_BOOT,
    STATE_CALIBRATE_PRESSURE,
    STATE_MEASURE_VITALS,
    STATE_PROMPT_INHALE,
    STATE_COUNTDOWN,
    STATE_ACQUISITION,
    STATE_PROCESS_DATA,
    STATE_DISPLAY_RESULTS,
    STATE_CALIBRATION_3L_ROUTINE
};

DeviceState currentState = STATE_BOOT;
unsigned long stateStartTimeMs = 0;

// Result Screen Cycling
uint8_t resultScreenIndex = 0;
uint8_t resultCycleCount = 0;
unsigned long resultScreenStartTimeMs = 0;
#define RESULT_SCREEN_SWITCH_MS 2800
#define RESULT_MAX_CYCLES       3

void setDeviceState(DeviceState newState) {
    currentState = newState;
    stateStartTimeMs = millis();
}

// ---------------------------------------------------------------------
// Serial Command Processor for Live Multi-User Testing & Calibration
// ---------------------------------------------------------------------
void processSerialCommands() {
    if (!Serial.available()) return;

    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd.length() == 0) return;

    if (cmd.equalsIgnoreCase("CALIB_ZERO")) {
        Serial.println(F("[*] Taring Differential Pressure Sensor..."));
        pressureSensor.calibrateBaseline(CALIBRATION_SAMPLES);
        calibManager.setZeroOffset(pressureSensor.getBaselineOffset());
        Serial.print(F("[+] New Baseline Zero Offset: "));
        Serial.println(pressureSensor.getBaselineOffset());
    }
    else if (cmd.startsWith("CALIB_3L")) {
        // e.g. "CALIB_3L 2.94" or "CALIB_3L" (runs test)
        int spaceIdx = cmd.indexOf(' ');
        if (spaceIdx > 0) {
            float vol = cmd.substring(spaceIdx + 1).toFloat();
            float err = calibManager.update3LSyringeCalibration(vol);
            Serial.print(F("[+] Applied 3L Calibration. Error = ")); Serial.print(err, 2); Serial.println(F("%"));
        } else {
            Serial.println(F("[*] Starting 3-Liter Syringe Calibration Routine..."));
            setDeviceState(STATE_CALIBRATION_3L_ROUTINE);
        }
    }
    else if (cmd.startsWith("SET_PATIENT")) {
        // e.g. "SET_PATIENT 52 1 176 80" (age, sex, height, weight)
        float age = 40.0; int sex = 1; float h = 170.0; float w = 70.0;
        int parsed = sscanf(cmd.c_str() + 11, "%f %d %f %f", &age, &sex, &h, &w);
        if (parsed >= 3) {
            calibManager.setPatient(age, sex, h, (parsed >= 4 ? w : 70.0));
        } else {
            Serial.println(F("[!] Usage: SET_PATIENT <age> <sex: 0=F/1=M> <height_cm> [weight_kg]"));
        }
    }
    else if (cmd.equalsIgnoreCase("GET_CALIB")) {
        calibManager.printCalibrationReport();
    }
    else if (cmd.equalsIgnoreCase("RESET_CALIB")) {
        calibManager.resetToFactoryDefaults();
    }
    else if (cmd.equalsIgnoreCase("START_TEST")) {
        setDeviceState(STATE_PROMPT_INHALE);
    }
}

void setup() {
    Serial.begin(115200);
    delay(100);

    Serial.println(F("\n[+] SmartSpiro Booting..."));

    // Initialize Calibration & Multi-User NVS Flash
    calibManager.begin();

    // Initialize I2C Bus at 400 kHz
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, I2C_FREQUENCY);

    // Initialize OLED Display
    if (!oledUI.begin()) {
        Serial.println(F("[!] Warning: OLED Display init failed."));
    } else {
        Serial.println(F("[+] OLED Display Initialized."));
    }

    // Initialize HX710B ADC
    pressureSensor.begin();
    Serial.println(F("[+] HX710B Differential Pressure ADC Initialized."));

    // Initialize MAX30102 Pulse Oximeter
    if (pulseOximeter.begin()) {
        Serial.println(F("[+] MAX30102 Pulse Oximeter Initialized."));
    } else {
        Serial.println(F("[!] MAX30102 not detected, using default baseline vitals."));
    }

    setDeviceState(STATE_BOOT);
}

void loop() {
    processSerialCommands();
    unsigned long now = millis();

    switch (currentState) {
        // -------------------------------------------------------------
        case STATE_BOOT: {
            oledUI.showBootScreen();
            if (now - stateStartTimeMs >= 2200) {
                setDeviceState(STATE_CALIBRATE_PRESSURE);
            }
            break;
        }

        // -------------------------------------------------------------
        case STATE_CALIBRATE_PRESSURE: {
            oledUI.showCalibrating();
            pressureSensor.calibrateBaseline(CALIBRATION_SAMPLES);
            calibManager.setZeroOffset(pressureSensor.getBaselineOffset());
            Serial.print(F("[+] Baseline Zero Offset: "));
            Serial.println(pressureSensor.getBaselineOffset());
            setDeviceState(STATE_MEASURE_VITALS);
            break;
        }

        // -------------------------------------------------------------
        case STATE_MEASURE_VITALS: {
            oledUI.showPulseOximetryPrompt();
            pulseOximeter.measureVitals(measuredSpO2, measuredHeartRate, 2000);
            Serial.print(F("[+] Measured SpO2: ")); Serial.print(measuredSpO2, 1);
            Serial.print(F("%, Heart Rate: ")); Serial.print(measuredHeartRate, 0);
            Serial.println(F(" BPM"));
            setDeviceState(STATE_PROMPT_INHALE);
            break;
        }

        // -------------------------------------------------------------
        case STATE_PROMPT_INHALE: {
            oledUI.showReadyPrompt();
            if (now - stateStartTimeMs >= 2500) {
                setDeviceState(STATE_COUNTDOWN);
            }
            break;
        }

        // -------------------------------------------------------------
        case STATE_COUNTDOWN: {
            oledUI.showCountdown(3);
            delay(900);
            oledUI.showCountdown(2);
            delay(900);
            oledUI.showCountdown(1);
            delay(900);

            // Prepare for high-speed sampling
            totalSamplesAcquired = 0;
            setDeviceState(STATE_ACQUISITION);
            break;
        }

        // -------------------------------------------------------------
        case STATE_ACQUISITION: {
            unsigned long blowStartMs = millis();
            unsigned long lastSampleUs = micros();
            unsigned long lastUiUpdateMs = 0;

            uint32_t lowFlowCount = 0;
            bool blowDetected = false;
            float onsetThresholdPa = pressureSensor.getBaselineStd() * ONSET_STD_DEV_FACTOR;
            if (onsetThresholdPa < 2.0f) onsetThresholdPa = 2.0f;

            while (totalSamplesAcquired < MAX_SAMPLES) {
                unsigned long curUs = micros();

                if ((curUs - lastSampleUs) >= SAMPLE_PERIOD_US) {
                    lastSampleUs = curUs;

                    if (pressureSensor.isReady()) {
                        int32_t rawVal = pressureSensor.readRaw();
                        rawAdcBuffer[totalSamplesAcquired] = rawVal;

                        float instantPa = (float)(rawVal - pressureSensor.getBaselineOffset()) * calibManager.getPressureScale();
                        if (instantPa > onsetThresholdPa) {
                            blowDetected = true;
                        }

                        // ATS/ERS termination check: sustained flow < 0.025 L/s for 500 ms
                        if (blowDetected) {
                            if (instantPa < 0.5f) {
                                lowFlowCount++;
                            } else {
                                lowFlowCount = 0;
                            }

                            if (lowFlowCount >= (SAMPLE_RATE_HZ * ATS_TERMINATION_TIME_MS / 1000)) {
                                totalSamplesAcquired++;
                                break;
                            }
                        }

                        totalSamplesAcquired++;
                    }
                }

                // Update OLED Dynamic Blow Gauge every 80 ms
                unsigned long curMs = millis();
                if (curMs - lastUiUpdateMs >= 80) {
                    lastUiUpdateMs = curMs;
                    float elapsedSec = (float)(curMs - blowStartMs) / 1000.0f;
                    float percent = elapsedSec / (float)MAX_BLOW_DURATION_S;
                    if (percent > 1.0f) percent = 1.0f;

                    int32_t lastRaw = (totalSamplesAcquired > 0) ? rawAdcBuffer[totalSamplesAcquired - 1] : 0;
                    float approxPa = (float)(lastRaw - pressureSensor.getBaselineOffset()) * calibManager.getPressureScale();
                    if (approxPa < 0.0f) approxPa = 0.0f;
                    float approxFlow = calibManager.getDischargeCoeff() * (PI * 0.004f * 0.004f) * sqrtf((2.0f * approxPa) / AIR_DENSITY_RHO_KGM3) * 1000.0f;

                    oledUI.showBlowPrompt(approxFlow, percent);
                }

                if ((millis() - blowStartMs) >= (MAX_BLOW_DURATION_S * 1000UL)) {
                    break;
                }
            }

            setDeviceState(STATE_PROCESS_DATA);
            break;
        }

        // -------------------------------------------------------------
        case STATE_PROCESS_DATA: {
            oledUI.showProcessing();

            // Run DSP Pipeline with persistent calibration profile & BTPS correction
            SpiroSignalProcessor::computeAirflowAndVolume(
                rawAdcBuffer,
                pressureSensor.getBaselineOffset(),
                totalSamplesAcquired,
                calibManager.getProfile(),
                flowBufferLps,
                volumeBufferL
            );

            // Extract Spirometry Indices & Run Edge AI Risk Inference
            SpiroSignalProcessor::deriveSpirometryParameters(
                flowBufferLps,
                volumeBufferL,
                totalSamplesAcquired,
                measuredSpO2,
                measuredHeartRate,
                calibManager.getPatient(),
                analysisReport
            );

            // Stream Reports
            SpiroTelemetry::printHumanReadableReport(analysisReport);
            SpiroTelemetry::streamJsonPacket(analysisReport, flowBufferLps, volumeBufferL, totalSamplesAcquired);

            // Initialize Results Display Cycling
            resultScreenIndex = 0;
            resultCycleCount = 0;
            resultScreenStartTimeMs = millis();
            setDeviceState(STATE_DISPLAY_RESULTS);
            break;
        }

        // -------------------------------------------------------------
        case STATE_DISPLAY_RESULTS: {
            switch (resultScreenIndex) {
                case 0: oledUI.showResultsSpirometry(analysisReport); break;
                case 1: oledUI.showResultsFlows(analysisReport);      break;
                case 2: oledUI.showResultsVitals(analysisReport);     break;
                case 3: oledUI.showResultsAI(analysisReport);         break;
            }

            if (now - resultScreenStartTimeMs >= RESULT_SCREEN_SWITCH_MS) {
                resultScreenStartTimeMs = now;
                resultScreenIndex++;
                if (resultScreenIndex > 3) {
                    resultScreenIndex = 0;
                    resultCycleCount++;
                }
            }

            if (resultCycleCount >= RESULT_MAX_CYCLES) {
                setDeviceState(STATE_PROMPT_INHALE);
            }
            break;
        }

        // -------------------------------------------------------------
        case STATE_CALIBRATION_3L_ROUTINE: {
            oledUI.showCalibrating();
            Serial.println(F("[*] Inhale/Push 3-Liter calibration syringe now..."));
            setDeviceState(STATE_COUNTDOWN);
            break;
        }
    }
}
