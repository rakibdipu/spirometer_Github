# SmartSpiro Mathematical Modelling & Digital Signal Processing

## 1. Volumetric Airflow Estimation ($Q$)

SmartSpiro calculates instantaneous airflow $Q(t)$ across an orifice restriction using the Bernoulli and orifice-meter equations:

$$Q(t) = C_d \cdot A \cdot \sqrt{\frac{2 \cdot \Delta P(t)}{\rho}}$$

Where:
- $C_d = 0.87$: Calibrated discharge coefficient.
- $A = \pi \cdot \left(\frac{d}{2}\right)^2 = \pi \cdot (0.004 \text{ m})^2 \approx 5.0265 \times 10^{-5} \text{ m}^2$: Orifice cross-sectional area.
- $\Delta P(t)$: Differential pressure across orifice in Pascals ($\text{Pa}$).
- $\rho \approx 1.20 \text{ kg/m}^3$: Ambient air density under BTPS / standard room conditions.

---

## 2. Digital Filtering: 2nd-Order Butterworth Low-Pass Filter

To eliminate muscle tremor and turbulent pressure ripple while preserving respiratory dynamics ($< 15 \text{ Hz}$), a 2nd-order Butterworth IIR Low-Pass Filter ($f_c = 25 \text{ Hz}$, $f_s = 500 \text{ Hz}$) is applied:

$$H(z) = \frac{b_0 + b_1 z^{-1} + b_2 z^{-2}}{1 + a_1 z^{-1} + a_2 z^{-2}}$$

### Filter Coefficients ($f_s = 500 \text{ Hz}, f_c = 25 \text{ Hz}$):
- $b_0 = 0.02008337$
- $b_1 = 0.04016673$
- $b_2 = 0.02008337$
- $a_1 = -1.56101808$
- $a_2 = 0.64135154$

Implemented via Direct Form II Transposed difference equations for optimal numerical stability and negligible RAM footprint on the ESP32-S3.

---

## 3. Numerical Integration for Cumulative Volume ($V(t)$)

Cumulative exhaled lung volume $V(t)$ is derived by trapezoidal numerical integration of volumetric flow $Q(t)$:

$$V(t_N) = \sum_{k=1}^{N} \frac{Q(t_k) + Q(t_{k-1})}{2} \cdot \Delta t$$

where $\Delta t = \frac{1}{f_s} = 2 \text{ ms}$ ($0.002 \text{ s}$).

---

## 4. ATS/ERS 2019 Standardization & Quality Criteria

1. **Back-Extrapolation Correction ($V_\text{extrap}$)**:
   Per ATS/ERS 2019 guidelines, a back-extrapolation tangent line is drawn through the steepest slope of the flow-time curve at peak flow (PEFR). The time zero ($t_0$) is determined by back-extrapolating to zero flow. Volume exhaled prior to $t_0$ is subtracted from FEV1.
   - **Acceptability criterion**: $V_\text{extrap} \le 0.100 \text{ L}$ or $\le 5\% \text{ of FVC}$.

2. **Maneuver Termination Criteria**:
   - Sustained plateau defined as airflow $Q < 0.025 \text{ L/s}$ ($25 \text{ mL/s}$) for $> 500 \text{ ms}$, OR
   - Maneuver duration reaches $6.0 \text{ s}$.

3. **Extracted Clinical Parameters**:
   - $\text{FEV}_1$: Forced Expiratory Volume in 1 second ($\text{L}$).
   - $\text{FVC}$: Forced Vital Capacity ($\text{L}$).
   - $\text{FEV}_1/\text{FVC}$: Tiffeneau-Pinelli Ratio ($< 0.70$ diagnostic threshold for obstruction).
   - $\text{PEFR}$: Peak Expiratory Flow Rate ($\text{L/min}$ and $\text{L/s}$).
   - $\text{FEF}_{25-75}$: Forced Expiratory Flow between $25\%$ and $75\%$ of FVC ($\text{L/s}$).
   - $A_{FV}$: Total Area under the Flow-Volume loop ($\text{L}^2/\text{s}$).
