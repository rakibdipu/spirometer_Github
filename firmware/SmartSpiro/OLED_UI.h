/*
 * =====================================================================
 * SmartSpiro - OLED Graphical User Interface & Display Manager
 * =====================================================================
 * Target: SSD1306 128x64 I2C OLED Display
 * =====================================================================
 */

#ifndef OLED_UI_H
#define OLED_UI_H

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "Config.h"
#include "SignalProcessing.h"

class SpiroOLEDUI {
private:
    Adafruit_SSD1306 _display;

    void drawCentered(const String &text, int y, uint8_t textSize = 1) {
        _display.setTextSize(textSize);
        int16_t x1, y1;
        uint16_t w, h;
        _display.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
        int16_t x = (SCREEN_WIDTH - w) / 2;
        _display.setCursor(x, y);
        _display.print(text);
    }

    void drawHeader(const String &title) {
        _display.drawFastHLine(0, 11, SCREEN_WIDTH, SSD1306_WHITE);
        drawCentered(title, 1, 1);
    }

public:
    SpiroOLEDUI() : _display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET_PIN) {}

    bool begin() {
        if (!_display.begin(SSD1306_SWITCHCAPVCC, OLED_I2C_ADDRESS)) {
            return false;
        }
        _display.clearDisplay();
        _display.setTextColor(SSD1306_WHITE);
        _display.display();
        return true;
    }

    void showBootScreen() {
        _display.clearDisplay();
        _display.drawRoundRect(2, 2, SCREEN_WIDTH - 4, SCREEN_HEIGHT - 4, 4, SSD1306_WHITE);
        drawCentered("SMARTSPIRO", 14, 2);
        drawCentered("AI IoT Spirometer", 36, 1);
        drawCentered("v2.0 ATS/ERS 2019", 48, 1);
        _display.display();
    }

    void showCalibrating() {
        _display.clearDisplay();
        drawHeader("CALIBRATION");
        drawCentered("Zeroing Pressure...", 24, 1);
        drawCentered("Keep sensor still", 42, 1);
        _display.display();
    }

    void showPulseOximetryPrompt() {
        _display.clearDisplay();
        drawHeader("VITAL SIGNS");
        drawCentered("Place finger on", 20, 1);
        drawCentered("MAX30102 PPG", 32, 1);
        drawCentered("Measuring SpO2...", 46, 1);
        _display.display();
    }

    void showReadyPrompt() {
        _display.clearDisplay();
        drawHeader("READY");
        drawCentered("Deep Inhale...", 22, 1);
        drawCentered("Get Ready To Blow", 38, 1);
        _display.display();
    }

    void showCountdown(int number) {
        _display.clearDisplay();
        drawHeader("GET READY");
        drawCentered(String(number), 20, 4);
        _display.display();
    }

    void showBlowPrompt(float currentFlowLps, float percentTime) {
        _display.clearDisplay();
        drawCentered("BLOW HARD!", 2, 2);

        // Dynamic Flow Bar
        _display.drawRect(8, 24, SCREEN_WIDTH - 16, 12, SSD1306_WHITE);
        int flowWidth = (int)((currentFlowLps / 10.0f) * (SCREEN_WIDTH - 20));
        if (flowWidth > (SCREEN_WIDTH - 20)) flowWidth = SCREEN_WIDTH - 20;
        if (flowWidth < 0) flowWidth = 0;
        _display.fillRect(10, 26, flowWidth, 8, SSD1306_WHITE);

        // Time Progress Bar
        _display.drawRect(8, 44, SCREEN_WIDTH - 16, 8, SSD1306_WHITE);
        int timeWidth = (int)(percentTime * (SCREEN_WIDTH - 20));
        if (timeWidth > (SCREEN_WIDTH - 20)) timeWidth = SCREEN_WIDTH - 20;
        if (timeWidth < 0) timeWidth = 0;
        _display.fillRect(10, 46, timeWidth, 4, SSD1306_WHITE);

        _display.setTextSize(1);
        _display.setCursor(8, 55);
        _display.print("Flow: ");
        _display.print(currentFlowLps, 1);
        _display.print(" L/s");

        _display.display();
    }

    void showProcessing() {
        _display.clearDisplay();
        drawHeader("ANALYZING");
        drawCentered("DSP & Edge ML...", 24, 1);
        drawCentered("Computing Curves", 40, 1);
        _display.display();
    }

    // Results Screen 1: Primary Spirometry
    void showResultsSpirometry(const SpirometryAnalysisReport &r) {
        _display.clearDisplay();
        drawHeader("SPIROMETRY (1/4)");

        _display.setTextSize(1);
        _display.setCursor(6, 16);
        _display.print("FEV1 : ");
        _display.print(r.fev1, 2);
        _display.print(" L");

        _display.setCursor(6, 30);
        _display.print("FVC  : ");
        _display.print(r.fvc, 2);
        _display.print(" L");

        _display.setCursor(6, 44);
        _display.print("Ratio: ");
        _display.print(r.fev1_fvc_percent, 1);
        _display.print(" %");

        _display.setCursor(6, 56);
        _display.print("ATS Grade: ");
        _display.print(r.ats_quality_pass ? "PASS (A)" : "CHECK");

        _display.display();
    }

    // Results Screen 2: Dynamic Flows
    void showResultsFlows(const SpirometryAnalysisReport &r) {
        _display.clearDisplay();
        drawHeader("DYNAMIC FLOW (2/4)");

        _display.setTextSize(1);
        _display.setCursor(6, 16);
        _display.print("PEFR   : ");
        _display.print(r.pefr_lpm, 1);
        _display.print(" L/m");

        _display.setCursor(6, 30);
        _display.print("FEF2575: ");
        _display.print(r.fef25_75, 2);
        _display.print(" L/s");

        _display.setCursor(6, 44);
        _display.print("Duration: ");
        _display.print(r.maneuver_duration_s, 2);
        _display.print(" s");

        _display.display();
    }

    // Results Screen 3: Vitals
    void showResultsVitals(const SpirometryAnalysisReport &r) {
        _display.clearDisplay();
        drawHeader("PHYSIOLOGY (3/4)");

        _display.setTextSize(1);
        _display.setCursor(6, 20);
        _display.print("SpO2       : ");
        _display.print(r.spo2, 1);
        _display.print(" %");

        _display.setCursor(6, 38);
        _display.print("Heart Rate : ");
        _display.print(r.heart_rate, 0);
        _display.print(" BPM");

        _display.display();
    }

    // Results Screen 4: AI Risk Assessment
    void showResultsAI(const SpirometryAnalysisReport &r) {
        _display.clearDisplay();
        drawHeader("AI DIAGNOSIS (4/4)");

        _display.setTextSize(1);
        _display.setCursor(4, 16);
        if (r.ml_diagnosis == DIAG_NORMAL) {
            _display.print("Status: NORMAL");
        } else if (r.ml_diagnosis == DIAG_MILD_OBSTRUCTION) {
            _display.print("Status: MILD OBSTR");
        } else {
            _display.print("Status: SIG. OBSTR");
        }

        _display.setCursor(4, 32);
        _display.print("Risk: ");
        if (r.ml_diagnosis == DIAG_NORMAL) {
            _display.print("Low Risk");
        } else if (r.ml_diagnosis == DIAG_MILD_OBSTRUCTION) {
            _display.print("Moderate (COPD?)");
        } else {
            _display.print("High (COPD/Asthma)");
        }

        _display.setCursor(4, 48);
        _display.print("Confidence: ");
        _display.print((int)(r.ml_confidence * 100));
        _display.print("%");

        _display.display();
    }
};

#endif // OLED_UI_H
