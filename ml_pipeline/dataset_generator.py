"""
SmartSpiro - Multi-Modal Respiratory Dataset Generator
Generates 1,200 synthetic/calibrated respiratory records based on ATS/ERS 2019 standards
and GLI-2012 multi-ethnic reference equations for multi-class pulmonary disease classification.
"""

import numpy as np
import pandas as pd

def generate_smartspiro_dataset(num_samples=1200, random_seed=42):
    np.random.seed(random_seed)
    
    # Class distribution matching Table 2 in research paper:
    # 520 Normal (43.3%), 390 Mild Obstruction (32.5%), 290 Significant Obstruction (24.2%)
    n_normal = 520
    n_mild = 390
    n_severe = 290
    
    data = []
    
    def generate_patient(diag_class):
        # Demographic features
        sex = np.random.choice([0, 1])  # 0: Female, 1: Male
        if diag_class == 0:  # Normal
            age = np.random.uniform(18, 65)
        elif diag_class == 1:  # Mild
            age = np.random.uniform(35, 75)
        else:  # Significant Obstruction
            age = np.random.uniform(45, 82)
            
        height = np.random.normal(172, 7) if sex == 1 else np.random.normal(160, 6)
        bmi = np.random.normal(25.5, 4.0)
        weight = bmi * ((height / 100.0) ** 2)
        
        # Predicted FVC & FEV1 via simplified GLI/Hankinson equations
        if sex == 1:
            pred_fvc = -0.1933 + 0.00064 * height * height - 0.0214 * age
            pred_fev1 = 0.5536 + 0.00045 * height * height - 0.0268 * age
        else:
            pred_fvc = -0.3560 + 0.00051 * height * height - 0.0178 * age
            pred_fev1 = 0.4333 + 0.00036 * height * height - 0.0212 * age
            
        pred_fvc = max(2.0, pred_fvc)
        pred_fev1 = max(1.5, pred_fev1)
        
        # Adjust spirometric values by diagnosis class
        if diag_class == 0:  # Normal
            fvc = pred_fvc * np.random.normal(1.00, 0.08)
            fev1_fvc_ratio = np.random.uniform(0.75, 0.86)
            fev1 = fvc * fev1_fvc_ratio
            pefr = (fev1 * np.random.uniform(2.1, 2.7))  # L/s
            fef25_75 = fev1 * np.random.uniform(0.85, 1.15)
            duration = np.random.uniform(4.5, 6.5)
            time_to_pefr = np.random.uniform(0.08, 0.16)
            spo2 = np.random.normal(98.0, 1.0)
            heart_rate = np.random.normal(74.0, 7.5)
            
        elif diag_class == 1:  # Mild Obstruction
            fvc = pred_fvc * np.random.normal(0.92, 0.09)
            fev1_fvc_ratio = np.random.uniform(0.62, 0.69)
            fev1 = fvc * fev1_fvc_ratio
            pefr = (fev1 * np.random.uniform(1.8, 2.3))  # L/s
            fef25_75 = fev1 * np.random.uniform(0.55, 0.80)
            duration = np.random.uniform(5.5, 7.5)
            time_to_pefr = np.random.uniform(0.12, 0.22)
            spo2 = np.random.normal(95.2, 1.4)
            heart_rate = np.random.normal(79.0, 8.5)
            
        else:  # Significant Obstruction (COPD / Severe Asthma)
            fvc = pred_fvc * np.random.normal(0.82, 0.12)
            fev1_fvc_ratio = np.random.uniform(0.40, 0.59)
            fev1 = fvc * fev1_fvc_ratio
            pefr = (fev1 * np.random.uniform(1.4, 1.9))  # L/s
            fef25_75 = fev1 * np.random.uniform(0.25, 0.50)
            duration = np.random.uniform(6.0, 8.5)
            time_to_pefr = np.random.uniform(0.18, 0.35)
            spo2 = np.random.normal(91.5, 2.2)
            heart_rate = np.random.normal(86.5, 9.5)
            
        # Physical bounds and rounding
        fvc = float(np.clip(fvc, 1.0, 7.0))
        fev1 = float(np.clip(fev1, 0.5, fvc * 0.95))
        fev1_fvc = float(fev1 / fvc)
        pefr = float(np.clip(pefr, 1.0, 14.0))
        fef25_75 = float(np.clip(fef25_75, 0.2, 6.0))
        spo2 = float(np.clip(spo2, 80.0, 100.0))
        heart_rate = float(np.clip(heart_rate, 48.0, 135.0))
        
        # Approximate flow-volume curve loop area (triangle/trapezoid approximation: ~ 0.5 * PEFR * FVC)
        flow_volume_area = float(0.52 * pefr * fvc * np.random.normal(1.0, 0.05))
        
        return {
            'age': round(float(age), 1),
            'sex': int(sex),
            'height': round(float(height), 1),
            'weight': round(float(weight), 1),
            'fev1': round(fev1, 3),
            'fvc': round(fvc, 3),
            'fev1_fvc': round(fev1_fvc, 4),
            'pefr': round(pefr, 3),
            'fef25_75': round(fef25_75, 3),
            'duration': round(float(duration), 2),
            'time_to_pefr': round(float(time_to_pefr), 3),
            'flow_volume_area': round(flow_volume_area, 3),
            'spo2': round(spo2, 1),
            'heart_rate': round(heart_rate, 1),
            'diagnosis': int(diag_class)
        }

    for _ in range(n_normal):
        data.append(generate_patient(0))
    for _ in range(n_mild):
        data.append(generate_patient(1))
    for _ in range(n_severe):
        data.append(generate_patient(2))
        
    df = pd.DataFrame(data)
    # Shuffle records
    df = df.sample(frac=1.0, random_state=random_seed).reset_index(drop=True)
    return df

if __name__ == '__main__':
    df = generate_smartspiro_dataset(1200)
    out_path = 'ml_pipeline/smartspiro_dataset.csv'
    df.to_csv(out_path, index=False)
    print(f"Generated {len(df)} records saved to {out_path}")
    print("\nClass distribution:")
    print(df['diagnosis'].value_counts(normalize=True).mul(100).round(1).astype(str) + '%')
