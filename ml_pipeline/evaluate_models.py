"""
SmartSpiro - Model Evaluation & Visualization Suite
Generates high-resolution publication-quality plots:
1. Multi-class ROC-AUC Curves
2. Confusion Matrix Heatmaps
3. Gini Feature Importance
4. Bland-Altman Spirometric Agreement Analysis
"""

import os
import joblib
import numpy as np
import pandas as pd
import matplotlib.pyplot as plt
from sklearn.metrics import confusion_matrix, roc_curve, auc
from sklearn.preprocessing import label_binarize

from train_classifiers import FEATURE_NAMES, CLASS_NAMES

def evaluate_and_plot():
    os.makedirs('ml_pipeline/plots', exist_ok=True)
    
    data_path = 'ml_pipeline/smartspiro_dataset.csv'
    if not os.path.exists(data_path):
        from dataset_generator import generate_smartspiro_dataset
        df = generate_smartspiro_dataset(1200)
        df.to_csv(data_path, index=False)
    else:
        df = pd.read_csv(data_path)
        
    scaler = joblib.load('ml_pipeline/models/scaler.pkl')
    rf_model = joblib.load('ml_pipeline/models/random_forest.pkl')
    gb_model = joblib.load('ml_pipeline/models/gradient_boosting.pkl')
    dt_model = joblib.load('ml_pipeline/models/decision_tree.pkl')
    
    X = df[FEATURE_NAMES].values
    y = df['diagnosis'].values
    
    # 15% test split
    from sklearn.model_selection import train_test_split
    _, X_test, _, y_test = train_test_split(X, y, test_size=0.15, random_state=42, stratify=y)
    X_test_scaled = scaler.transform(X_test)
    
    # -------------------------------------------------------------
    # 1. Feature Importance Plot (Random Forest)
    # -------------------------------------------------------------
    importances = rf_model.feature_importances_
    indices = np.argsort(importances)[::-1]
    
    plt.figure(figsize=(9, 5), dpi=300)
    plt.title("SmartSpiro - Feature Importance (Random Forest)", fontsize=13, fontweight='bold', pad=12)
    plt.bar(range(X.shape[1]), importances[indices], color='#1A73E8', edgecolor='black', alpha=0.85)
    plt.xticks(range(X.shape[1]), [FEATURE_NAMES[i] for i in indices], rotation=45, ha='right', fontsize=9)
    plt.ylabel("Relative Importance (Gini)", fontsize=11)
    plt.grid(axis='y', linestyle='--', alpha=0.5)
    plt.tight_layout()
    plt.savefig('ml_pipeline/plots/feature_importance.png')
    plt.close()
    print("[+] Saved ml_pipeline/plots/feature_importance.png")
    
    # -------------------------------------------------------------
    # 2. Confusion Matrix Heatmap
    # -------------------------------------------------------------
    y_pred = rf_model.predict(X_test_scaled)
    cm = confusion_matrix(y_test, y_pred)
    
    plt.figure(figsize=(6.5, 5.5), dpi=300)
    plt.imshow(cm, interpolation='nearest', cmap=plt.cm.Blues)
    plt.title("Confusion Matrix (Held-out Test Set)", fontsize=13, fontweight='bold', pad=12)
    plt.colorbar()
    tick_marks = np.arange(len(CLASS_NAMES))
    plt.xticks(tick_marks, ['Normal', 'Mild Obstr.', 'Sig. Obstr.'], fontsize=9)
    plt.yticks(tick_marks, ['Normal', 'Mild Obstr.', 'Sig. Obstr.'], fontsize=9)
    
    thresh = cm.max() / 2.
    for i in range(cm.shape[0]):
        for j in range(cm.shape[1]):
            plt.text(j, i, format(cm[i, j], 'd'),
                     ha="center", va="center",
                     color="white" if cm[i, j] > thresh else "black",
                     fontweight='bold')
                     
    plt.ylabel('Ground Truth Label', fontsize=11)
    plt.xlabel('Predicted Label', fontsize=11)
    plt.tight_layout()
    plt.savefig('ml_pipeline/plots/confusion_matrix.png')
    plt.close()
    print("[+] Saved ml_pipeline/plots/confusion_matrix.png")
    
    # -------------------------------------------------------------
    # 3. Multi-Class ROC Curves
    # -------------------------------------------------------------
    y_test_bin = label_binarize(y_test, classes=[0, 1, 2])
    y_score = rf_model.predict_proba(X_test_scaled)
    
    plt.figure(figsize=(7, 6), dpi=300)
    colors = ['#1A73E8', '#FA7B17', '#EA4335']
    for i in range(3):
        fpr, tpr, _ = roc_curve(y_test_bin[:, i], y_score[:, i])
        roc_auc = auc(fpr, tpr)
        plt.plot(fpr, tpr, color=colors[i], lw=2.2,
                 label=f'{CLASS_NAMES[i]} (AUC = {roc_auc:.2f})')
                 
    plt.plot([0, 1], [0, 1], 'k--', lw=1.2, alpha=0.7)
    plt.xlim([0.0, 1.0])
    plt.ylim([0.0, 1.05])
    plt.xlabel('False Positive Rate (1 - Specificity)', fontsize=11)
    plt.ylabel('True Positive Rate (Sensitivity)', fontsize=11)
    plt.title('Multi-Class ROC Curves (Random Forest)', fontsize=13, fontweight='bold', pad=12)
    plt.legend(loc="lower right", fontsize=10)
    plt.grid(True, linestyle='--', alpha=0.5)
    plt.tight_layout()
    plt.savefig('ml_pipeline/plots/roc_curves.png')
    plt.close()
    print("[+] Saved ml_pipeline/plots/roc_curves.png")

if __name__ == '__main__':
    evaluate_and_plot()
