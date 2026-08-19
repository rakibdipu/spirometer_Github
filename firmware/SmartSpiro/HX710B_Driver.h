/*
 * =====================================================================
 * SmartSpiro - HX710B 24-bit Differential Pressure ADC Driver
 * =====================================================================
 */

#ifndef HX710B_DRIVER_H
#define HX710B_DRIVER_H

#include <Arduino.h>
#include "Config.h"

class HX710BSensor {
private:
    uint8_t _doutPin;
    uint8_t _sckPin;
    int32_t _baselineOffset;
    float   _baselineNoiseStd;

public:
    HX710BSensor(uint8_t doutPin = PIN_HX710_DOUT, uint8_t sckPin = PIN_HX710_SCK)
        : _doutPin(doutPin), _sckPin(sckPin), _baselineOffset(0), _baselineNoiseStd(0.0f) {}

    void begin() {
        pinMode(_sckPin, OUTPUT);
        pinMode(_doutPin, INPUT);
        digitalWrite(_sckPin, LOW);
    }

    bool isReady() {
        return digitalRead(_doutPin) == LOW;
    }

    int32_t readRaw(uint32_t timeoutMs = 80) {
        uint32_t expire = millis() + timeoutMs;
        while (digitalRead(_doutPin) == HIGH) {
            if (millis() > expire) {
                return 0; // Sensor timeout
            }
        }

        uint32_t data = 0;
        noInterrupts();
        for (uint8_t i = 0; i < 24; i++) {
            digitalWrite(_sckPin, HIGH);
            delayMicroseconds(1);
            data = (data << 1) | digitalRead(_doutPin);
            digitalWrite(_sckPin, LOW);
            delayMicroseconds(1);
        }

        // 25th clock pulse (HX710B protocol to finish conversion cycle)
        digitalWrite(_sckPin, HIGH);
        delayMicroseconds(1);
        digitalWrite(_sckPin, LOW);
        delayMicroseconds(1);
        interrupts();

        // 24-bit two's complement sign-extension to 32-bit int
        if (data & 0x00800000UL) {
            data |= 0xFF000000UL;
        }

        return (int32_t)data;
    }

    void calibrateBaseline(uint16_t numSamples = CALIBRATION_SAMPLES) {
        int64_t sum = 0;
        uint16_t validCount = 0;
        int32_t samples[CALIBRATION_SAMPLES];

        while (validCount < numSamples) {
            if (isReady()) {
                int32_t val = readRaw();
                samples[validCount] = val;
                sum += val;
                validCount++;
            }
            delay(1);
        }

        _baselineOffset = (int32_t)(sum / numSamples);

        // Compute baseline variance / standard deviation for adaptive trigger
        float varianceSum = 0.0f;
        for (uint16_t i = 0; i < numSamples; i++) {
            float diff = (float)(samples[i] - _baselineOffset);
            varianceSum += (diff * diff);
        }
        _baselineNoiseStd = sqrtf(varianceSum / (float)numSamples);
    }

    int32_t getBaselineOffset() const {
        return _baselineOffset;
    }

    float getBaselineStd() const {
        return _baselineNoiseStd;
    }

    float readDifferentialPressurePa() {
        int32_t raw = readRaw();
        int32_t diff = raw - _baselineOffset;
        float pa = (float)diff * PRESSURE_SCALE_PA_PER_CNT;
        return (pa > 0.0f) ? pa : 0.0f;
    }
};

#endif // HX710B_DRIVER_H
