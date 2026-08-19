# SmartSpiro Hardware Specifications & Wiring Guide

## 1. System Overview
SmartSpiro is a portable, low-cost (< $50 USD) pulmonary screening device powered by the ESP32-S3 microcontroller. It combines differential pressure-based spirometry with photoplethysmography (PPG) optical pulse oximetry.

---

## 2. Bill of Materials (BOM)

| Component | Part Number / Description | Interface | Voltage | Approx. Cost (USD) |
| :--- | :--- | :--- | :--- | :--- |
| **Microcontroller** | ESP32-S3 DevKit-C (Dual-core LX7 @ 240MHz, 8MB Flash) | GPIO / I2C / UART | 3.3V | $5.50 |
| **Differential Pressure ADC** | HX710B 24-bit Differential ADC Module | Bit-bang Serial (SCK/DOUT) | 3.3V - 5V | $1.80 |
| **Pressure Transducer** | MPS20N0040D Piezoresistive Transducer (0 - 40 kPa) | Bridge to HX710B | 3.3V | $2.20 |
| **Pulse Oximeter & HR** | MAX30102 Optical PPG Sensor Module | I2C (0x57) | 3.3V | $2.90 |
| **Graphic OLED Display** | 0.96" SSD1306 128x64 OLED Display | I2C (0x3C) | 3.3V | $2.10 |
| **Power Management** | TP4056 Micro-USB / Type-C Li-Ion Charger + Protection | Analog / Battery | 5V In / 4.2V Out | $0.60 |
| **Rechargeable Battery** | 3.7V 2000 mAh 18650 / Li-Po Cell | Battery Leads | 3.7V - 4.2V | $4.00 |
| **Mouthpiece & Orifice** | 3D-Printed Biocompatible PLA/PETG Breathing Tube (8 mm orifice) | Pneumatic Tubing | N/A | $3.00 |
| **Total Hardware Cost** | | | | **~$22.10 USD** |

---

## 3. ESP32-S3 Pin Mapping

```
                 +--------------------------+
                 |       ESP32-S3 DevKit    |
                 |                          |
   3.3V Rail <---| 3V3                  GND |---> Common Ground
                 |                          |
  HX710B DOUT ---> GPIO 46          GPIO 5  |---> HX710B SCK
                 |                          |
     OLED SDA <---| GPIO 8           GPIO 9  |---> OLED SCL
 MAX30102 SDA <---| (I2C Bus)       (I2C Bus)|---> MAX30102 SCL
                 +--------------------------+
```

### Complete Pin Connection Matrix

| Module | Pin Name | ESP32-S3 GPIO | Note |
| :--- | :--- | :--- | :--- |
| **HX710B ADC** | VCC | 3.3V | Regulated 3.3V supply |
| | GND | GND | Common system ground |
| | DOUT | GPIO 46 | Data Output from 24-bit ADC |
| | SCK | GPIO 5 | Clock Input to ADC |
| **SSD1306 OLED** | VCC | 3.3V | 3.3V Power |
| | GND | GND | Common Ground |
| | SDA | GPIO 8 | Shared I2C Data Line (400 kHz) |
| | SCL | GPIO 9 | Shared I2C Clock Line (400 kHz) |
| **MAX30102 PPG**| VCC | 3.3V | 3.3V Power |
| | GND | GND | Common Ground |
| | SDA | GPIO 8 | Shared I2C Data Line (Address 0x57) |
| | SCL | GPIO 9 | Shared I2C Clock Line (Address 0x57) |
| | INT | NC / GPIO 4 | Optional interrupt pin |

---

## 4. Pneumatic & Orifice Design
- **Breathing Tube Diameter**: 22 mm inner diameter (standard ISO 5356-1 medical connection).
- **Orifice Restriction**: Concentric orifice plate with internal throat diameter $d = 8.0 \text{ mm}$.
- **Pressure Taps**: Positioned $1D$ upstream and $0.5D$ downstream of the restriction.
- **Transducer Connection**: Dual flexible medical-grade silicone tubing (inner diameter 2.0 mm) connecting pressure taps directly to positive and reference ports of the MPS20N0040D sensor.
