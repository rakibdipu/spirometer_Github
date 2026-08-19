# SmartSpiro Machine Learning Methodology & Multi-Modal Architecture

## 1. Feature Representation (14-Dimensional Vector)

The SmartSpiro diagnostic classification engine processes a 14-dimensional feature vector combining spirometric dynamics, physiological vitals, and demographic factors:

| Index | Feature | Dimension / Unit | Source | Description |
| :--- | :--- | :--- | :--- | :--- |
| **0** | `fev1` | Liters (L) | Pressure DSP | Forced Expiratory Volume in 1 second |
| **1** | `fvc` | Liters (L) | Pressure DSP | Total Forced Vital Capacity |
| **2** | `fev1_fvc` | Ratio (0.0 - 1.0) | Derived | Tiffeneau Index ($FEV_1 / FVC$) |
| **3** | `pefr` | Liters/sec (L/s) | Pressure DSP | Peak Expiratory Flow Rate |
| **4** | `fef25_75` | Liters/sec (L/s) | Pressure DSP | Forced Expiratory Flow at 25–75% of FVC |
| **5** | `duration` | Seconds (s) | Maneuver Timer | Expiratory effort duration |
| **6** | `time_to_pefr`| Seconds (s) | Flow Peak | Rise time from onset to peak flow |
| **7** | `fv_area` | $L^2 / s$ | Numerical Area | Area under the flow-volume loop |
| **8** | `spo2` | Percentage (%) | MAX30102 PPG | Peripheral capillary oxygen saturation |
| **9** | `heart_rate` | Beats/min (BPM) | MAX30102 PPG | Photoplethysmographic pulse rate |
| **10**| `age` | Years | User Profile | Patient chronological age |
| **11**| `sex` | Binary (0: F, 1: M)| User Profile | Biological sex |
| **12**| `height` | Centimeters (cm) | User Profile | Standing body height |
| **13**| `weight` | Kilograms (kg) | User Profile | Total body mass |

---

## 2. Diagnostic Target Classes

- **Class 0 (Normal Lung Function)**: FEV1/FVC $\ge 0.70$, FEV1 $\ge 80\%$ predicted, SpO2 $\ge 96\%$.
- **Class 1 (Mild Airflow Obstruction)**: FEV1/FVC $< 0.70$, FEV1 $60-79\%$ predicted (Mild COPD / Early Asthma).
- **Class 2 (Significant Obstruction)**: FEV1/FVC $< 0.60$, FEV1 $< 60\%$ predicted, hypoxemia indicators (SpO2 $< 93\%$) (Moderate/Severe COPD, Persistent Asthma).

---

## 3. Supervised Model Benchmarks (Held-out Test Split)

| Model | Cross-Val Accuracy | Test Accuracy | Precision (Macro) | Recall (Macro) | F1-Score (Macro) | Macro ROC-AUC |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **Logistic Regression** | 97.8% | 97.2% | 0.980 | 0.972 | 0.975 | 0.998 |
| **Support Vector Machine (RBF)** | 97.6% | 96.7% | 0.976 | 0.966 | 0.970 | 0.998 |
| **Decision Tree (Embedded)** | 98.0% | 97.2% | 0.978 | 0.970 | 0.973 | 0.980 |
| **Random Forest (150 trees)** | 98.7% | 97.2% | 0.978 | 0.970 | 0.973 | 0.997 |
| **Gradient Boosting** | **98.3%** | **97.8%** | **0.982** | **0.979** | **0.980** | **0.999** |

---

## 4. On-Device Edge Deployment
The Decision Tree classifier is compiled into native C++ arithmetic conditionals via `ml_pipeline/export_c_model.py`. This executes on the ESP32-S3 core in less than **15 microseconds** with **0 bytes dynamic heap allocation**, enabling 100% offline, privacy-preserving edge inference.
