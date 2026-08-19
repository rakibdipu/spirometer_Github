/*
 * =====================================================================
 * SmartSpiro - Configuration & Pin Definitions
 * =====================================================================
 * Target: ESP32-S3
 * Sensors: HX710B (Differential Pressure) + MAX30102 (PPG Pulse Oximeter)
 * Display: SSD1306 128x64 I2C OLED
 * =====================================================================
 */

#ifndef SMARTSPIRO_CONFIG_H
#define SMARTSPIRO_CONFIG_H

#include <Arduino.h>

// =====================================================================
// HARDWARE PIN DEFINITIONS (ESP32-S3)
// =====================================================================
// HX710B Differential Pressure ADC
#define PIN_HX710_DOUT            46
#define PIN_HX710_SCK             5

// I2C Bus (Shared between OLED SSD1306 and MAX30102)
#define PIN_I2C_SDA               8
#define PIN_I2C_SCL               9
#define I2C_FREQUENCY             400000UL  // 400 kHz Fast-Mode I2C

// Status / Indicator LED (Optional onboard LED)
#define PIN_STATUS_LED            -1

// =====================================================================
// OLED DISPLAY SETTINGS
// =====================================================================
#define SCREEN_WIDTH              128
#define SCREEN_HEIGHT             64
#define OLED_RESET_PIN            -1
#define OLED_I2C_ADDRESS          0x3C

// =====================================================================
// MAX30102 PULSE OXIMETER SETTINGS
// =====================================================================
#define MAX30102_I2C_ADDRESS      0x57
#define MAX30102_SAMPLE_COUNT     100       // samples for PPG heart rate & SpO2 averaging

// =====================================================================
// SPIROMETRY SAMPLING & MANEUVER SETTINGS
// =====================================================================
#define SAMPLE_RATE_HZ            500       // 500 Hz high-resolution sampling
#define SAMPLE_PERIOD_US          2000      // 1,000,000 / 500 = 2000 us (2 ms)
#define MAX_BLOW_DURATION_S       6         // ATS/ERS standard forced exhalation target
#define MAX_SAMPLES               (SAMPLE_RATE_HZ * MAX_BLOW_DURATION_S) // 3000 samples

#define CALIBRATION_SAMPLES       200       // Baseline offset calibration samples
#define ONSET_STD_DEV_FACTOR      5.0f      // Maneuver onset threshold: mean + 5 * sigma
#define ATS_TERMINATION_FLOW_LPS  0.025f    // ATS/ERS end-of-test zero flow threshold (25 mL/s)
#define ATS_TERMINATION_TIME_MS   500       // Plateau duration for test termination (ms)

// =====================================================================
// FLUID DYNAMICS & PHYSICAL CONSTANTS
// =====================================================================
// Pressure Scale: Pa per raw ADC count (for 24-bit HX710B)
#define PRESSURE_SCALE_PA_PER_CNT 0.00212f

// Orifice & Air Properties (Standard Ambient Temperature & Pressure)
#define DISCHARGE_COEFF_CD        0.87f     // Calibrated discharge coefficient
#define AIR_DENSITY_RHO_KGM3      1.20f     // Air density (kg/m^3) at 20 deg C
#define ORIFICE_DIAMETER_M        0.008f    // Internal orifice diameter (8 mm)

// =====================================================================
// PATIENT DEFAULT DEMOGRAPHICS (Can be updated via Serial / Web API)
// =====================================================================
#define DEFAULT_PATIENT_AGE       30.0f
#define DEFAULT_PATIENT_SEX       1         // 0: Female, 1: Male
#define DEFAULT_PATIENT_HEIGHT    172.0f    // cm
#define DEFAULT_PATIENT_WEIGHT    70.0f     // kg

#endif // SMARTSPIRO_CONFIG_H
