# Contributing to SmartSpiro

We welcome contributions to SmartSpiro! Whether you are enhancing the embedded firmware, improving the digital signal processing algorithms, training more accurate ML models, or expanding the web dashboard, your help is appreciated.

## How to Contribute

1. **Fork the Repository**
2. **Create a Feature Branch**:
   ```bash
   git checkout -b feature/awesome-feature
   ```
3. **Commit your changes**:
   ```bash
   git commit -m "feat: Add high-resolution SpO2 PPG filter"
   ```
4. **Push to the branch**:
   ```bash
   git push origin feature/awesome-feature
   ```
5. **Open a Pull Request**

## Code Standards
- **Firmware (C++)**: Follow Arduino / ESP-IDF C++ best practices. Avoid dynamic memory allocation (`malloc`, `new`) in high-frequency sampling loops.
- **Python**: Ensure PEP 8 compliance and proper type annotations.
- **Medical / Signal Processing**: Align mathematical models and tolerances with ATS/ERS 2019 standards.
