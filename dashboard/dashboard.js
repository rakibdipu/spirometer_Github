/**
 * SmartSpiro - Web Serial & Real-time Charting Dashboard
 * Reads streaming JSON reports from ESP32-S3 and visualizes
 * Flow-Volume loops, Volume-Time curves, vitals, GLI-2012, GOLD staging,
 * and allows interactive 3L Syringe calibration & Tare Zeroing.
 */

let port, reader, writer;
let flowVolumeChart, volumeTimeChart;
let isConnected = false;
let sessionData = []; // Stores each received report for CSV export

document.addEventListener('DOMContentLoaded', () => {
    initCharts();
    setupEventListeners();
    updatePredictedValues();
});

function initCharts() {
    const ctxFV = document.getElementById('flowVolumeChart').getContext('2d');
    flowVolumeChart = new Chart(ctxFV, {
        type: 'line',
        data: {
            datasets: [{
                label: 'Patient Maneuver Q(V)',
                data: [],
                borderColor: '#1f6feb',
                backgroundColor: 'rgba(31, 111, 235, 0.15)',
                borderWidth: 2.5,
                fill: true,
                tension: 0.2,
                pointRadius: 0
            }]
        },
        options: {
            responsive: true,
            maintainAspectRatio: false,
            scales: {
                x: {
                    type: 'linear',
                    title: { display: true, text: 'Exhaled Volume (Liters)', color: '#8b949e' },
                    grid: { color: '#30363d' },
                    ticks: { color: '#8b949e' }
                },
                y: {
                    title: { display: true, text: 'Airflow Rate (L/s)', color: '#8b949e' },
                    grid: { color: '#30363d' },
                    ticks: { color: '#8b949e' }
                }
            },
            plugins: {
                legend: { labels: { color: '#f0f6fc' } }
            }
        }
    });

    const ctxVT = document.getElementById('volumeTimeChart').getContext('2d');
    volumeTimeChart = new Chart(ctxVT, {
        type: 'line',
        data: {
            labels: [],
            datasets: [{
                label: 'Cumulative Volume V(t)',
                data: [],
                borderColor: '#238636',
                backgroundColor: 'rgba(35, 134, 54, 0.15)',
                borderWidth: 2.5,
                fill: true,
                tension: 0.2,
                pointRadius: 0
            }]
        },
        options: {
            responsive: true,
            maintainAspectRatio: false,
            scales: {
                x: {
                    title: { display: true, text: 'Time Elapsed (seconds)', color: '#8b949e' },
                    grid: { color: '#30363d' },
                    ticks: { color: '#8b949e' }
                },
                y: {
                    title: { display: true, text: 'Volume (Liters)', color: '#8b949e' },
                    grid: { color: '#30363d' },
                    ticks: { color: '#8b949e' }
                }
            },
            plugins: {
                legend: { labels: { color: '#f0f6fc' } }
            }
        }
    });
}

function setupEventListeners() {
    document.getElementById('connectSerialBtn').addEventListener('click', toggleSerialConnection);
    document.getElementById('simBtn').addEventListener('click', runSimulationManeuver);
    document.getElementById('exportCsvBtn').addEventListener('click', exportCsvData);

    ['patAge', 'patSex', 'patHeight', 'patWeight'].forEach(id => {
        document.getElementById(id).addEventListener('change', updatePredictedValues);
    });

    document.getElementById('syncPatientBtn').addEventListener('click', syncPatientToEsp32);
    document.getElementById('tareBtn').addEventListener('click', () => sendSerialCommand('CALIB_ZERO\n'));
    document.getElementById('calib3lBtn').addEventListener('click', trigger3LCalibration);
    document.getElementById('resetCalibBtn').addEventListener('click', () => sendSerialCommand('RESET_CALIB\n'));
}

function updatePredictedValues() {
    const age = parseFloat(document.getElementById('patAge').value) || 45;
    const sex = parseInt(document.getElementById('patSex').value) || 1;
    const height = parseFloat(document.getElementById('patHeight').value) || 175;

    let predFvc, predFev1;
    if (sex === 1) { // Male
        predFvc = -0.1933 + 0.00064 * height * height - 0.0214 * age;
        predFev1 = 0.5536 + 0.00045 * height * height - 0.0268 * age;
    } else { // Female
        predFvc = -0.3560 + 0.00051 * height * height - 0.0178 * age;
        predFev1 = 0.4333 + 0.00036 * height * height - 0.0212 * age;
    }

    predFvc = Math.max(1.8, predFvc).toFixed(2);
    predFev1 = Math.max(1.4, predFev1).toFixed(2);

    document.getElementById('predFvc').innerText = `Pred: ${predFvc} L`;
    document.getElementById('predFev1').innerText = `Pred: ${predFev1} L`;
}

// -------------------------------------------------------------
// Web Serial API Connection & Commands
// -------------------------------------------------------------
async function toggleSerialConnection() {
    if (isConnected) {
        disconnectSerial();
        return;
    }

    if (!('serial' in navigator)) {
        alert('Web Serial API is not supported in this browser. Please use Google Chrome or Microsoft Edge.');
        return;
    }

    try {
        port = await navigator.serial.requestPort();
        await port.open({ baudRate: 115200 });

        const textEncoder = new TextEncoderStream();
        const writableStreamClosed = textEncoder.readable.pipeTo(port.writable);
        writer = textEncoder.writable.getWriter();

        isConnected = true;
        document.getElementById('connStatus').className = 'badge badge-online';
        document.getElementById('connStatus').innerText = 'Connected (115200)';
        document.getElementById('connectSerialBtn').innerText = 'Disconnect';

        readSerialLoop();
    } catch (err) {
        console.error('Serial connection error:', err);
        alert('Could not open serial port: ' + err.message);
    }
}

async function sendSerialCommand(cmd) {
    if (!writer) {
        alert('ESP32 not connected. Connect USB/Serial first.');
        return;
    }
    await writer.write(cmd);
    console.log('[+] Sent to ESP32:', cmd);
}

function syncPatientToEsp32() {
    const age = document.getElementById('patAge').value;
    const sex = document.getElementById('patSex').value;
    const height = document.getElementById('patHeight').value;
    const weight = document.getElementById('patWeight').value;

    const cmd = `SET_PATIENT ${age} ${sex} ${height} ${weight}\n`;
    sendSerialCommand(cmd);
    alert(`Patient Demographics synced to ESP32 NVS:\nAge: ${age}, Sex: ${sex==1?'Male':'Female'}, Height: ${height}cm, Weight: ${weight}kg`);
}

function trigger3LCalibration() {
    const measured = prompt("Enter Measured Volume from 3.00 L Syringe Stroke (or leave empty to start stroke now):", "2.94");
    if (measured !== null && measured.trim().length > 0) {
        sendSerialCommand(`CALIB_3L ${measured.trim()}\n`);
    } else {
        sendSerialCommand(`CALIB_3L\n`);
    }
}

async function readSerialLoop() {
    const textDecoder = new TextDecoderStream();
    const readableStreamClosed = port.readable.pipeTo(textDecoder.writable);
    reader = textDecoder.readable.getReader();

    let buffer = '';
    try {
        while (true) {
            const { value, done } = await reader.read();
            if (done) break;
            if (value) {
                buffer += value;
                const lines = buffer.split('\n');
                buffer = lines.pop();

                for (const line of lines) {
                    processIncomingLine(line.trim());
                }
            }
        }
    } catch (err) {
        console.error('Read error:', err);
    } finally {
        reader.releaseLock();
    }
}

function processIncomingLine(line) {
    if (line.startsWith('{"type":"SMARTSPIRO_REPORT"') && line.endsWith('}')) {
        try {
            const report = JSON.parse(line);
            renderReport(report);
        } catch (e) {
            console.error('JSON Parse error:', e);
        }
    } else if (line.includes('Calibration: Measured =')) {
        document.getElementById('calibStatus').innerHTML = `Calibration: <span class="badge badge-online">${line}</span>`;
    }
}

async function disconnectSerial() {
    if (writer) {
        await writer.close();
    }
    if (reader) {
        await reader.cancel();
    }
    if (port) {
        await port.close();
    }
    isConnected = false;
    document.getElementById('connStatus').className = 'badge badge-offline';
    document.getElementById('connStatus').innerText = 'Offline';
    document.getElementById('connectSerialBtn').innerText = '⚡ Connect USB / Serial';
}

// -------------------------------------------------------------
// Report Rendering & UI Updates
// -------------------------------------------------------------
function renderReport(report) {
    document.getElementById('valFev1').innerHTML = `${report.fev1.toFixed(2)} <span class="metric-unit">L</span>`;
    document.getElementById('valFvc').innerHTML = `${report.fvc.toFixed(2)} <span class="metric-unit">L</span>`;
    document.getElementById('valRatio').innerHTML = `${report.fev1_fvc.toFixed(1)} <span class="metric-unit">%</span>`;
    document.getElementById('valPefr').innerHTML = `${report.pefr_lpm.toFixed(1)} <span class="metric-unit">L/m</span>`;
    document.getElementById('valPefrLps').innerText = `${report.pefr_lps.toFixed(2)} L/s`;
    document.getElementById('valFef').innerHTML = `${report.fef2575.toFixed(2)} <span class="metric-unit">L/s</span>`;
    document.getElementById('valSpo2').innerHTML = `${report.spo2.toFixed(1)} <span class="metric-unit">%</span>`;
    document.getElementById('valHr').innerHTML = `${Math.round(report.heart_rate)} <span class="metric-unit">BPM</span>`;

    // AI Classification
    const aiStatus = document.getElementById('aiStatus');
    const aiBadge = document.getElementById('aiBadge');
    const aiConf = document.getElementById('aiConfidence');

    aiStatus.innerText = report.diagnosis_text;
    aiConf.innerText = `Confidence: ${(report.confidence * 100).toFixed(1)}% | Area: ${report.fv_area.toFixed(2)} L²/s`;

    if (report.diagnosis_code === 0) {
        aiBadge.className = 'ai-badge badge-normal';
        aiBadge.innerText = 'NORMAL';
    } else if (report.diagnosis_code === 1) {
        aiBadge.className = 'ai-badge badge-mild';
        aiBadge.innerText = 'MILD OBSTRUCTION';
    } else {
        aiBadge.className = 'ai-badge badge-severe';
        aiBadge.innerText = 'SIGNIFICANT OBSTRUCTION';
    }

    // GOLD Staging
    const goldBadge = document.getElementById('goldBadge');
    if (report.fev1_fvc >= 70.0) {
        goldBadge.className = 'badge badge-online';
        goldBadge.innerText = 'Normal (Ratio >= 70%)';
    } else {
        const predFev1 = parseFloat(document.getElementById('predFev1').innerText.replace('Pred: ', '').replace(' L', '')) || 3.0;
        const fevPct = (report.fev1 / predFev1) * 100;
        if (fevPct >= 80) {
            goldBadge.className = 'badge badge-mild';
            goldBadge.innerText = 'GOLD 1 (Mild)';
        } else if (fevPct >= 50) {
            goldBadge.className = 'badge badge-mild';
            goldBadge.innerText = 'GOLD 2 (Moderate)';
        } else if (fevPct >= 30) {
            goldBadge.className = 'badge badge-severe';
            goldBadge.innerText = 'GOLD 3 (Severe)';
        } else {
            goldBadge.className = 'badge badge-severe';
            goldBadge.innerText = 'GOLD 4 (Very Severe)';
        }
    }

    // ATS Quality
    const atsBadge = document.getElementById('atsBadge');
    if (report.ats_pass) {
        atsBadge.className = 'badge badge-online';
        atsBadge.innerText = 'GRADE A (ATS/ERS 2019 Pass)';
    } else {
        atsBadge.className = 'badge badge-offline';
        atsBadge.innerText = 'RECHECK (Maneuver Borderline)';
    }

    // Update Charts
    if (report.flow_samples && report.volume_samples) {
        const fvPoints = report.volume_samples.map((v, i) => ({ x: v, y: report.flow_samples[i] }));
        flowVolumeChart.data.datasets[0].data = fvPoints;
        flowVolumeChart.update();

        const dt = (report.duration / report.volume_samples.length);
        const timeLabels = report.volume_samples.map((_, i) => (i * dt).toFixed(2));
        volumeTimeChart.data.labels = timeLabels;
        volumeTimeChart.data.datasets[0].data = report.volume_samples;
        volumeTimeChart.update();
    }

    // Buffer this report for CSV export
    sessionData.push({
        timestamp: new Date().toISOString(),
        fev1: report.fev1,
        fvc: report.fvc,
        fev1_fvc: report.fev1_fvc,
        pefr_lpm: report.pefr_lpm,
        pefr_lps: report.pefr_lps,
        fef2575: report.fef2575,
        spo2: report.spo2,
        heart_rate: report.heart_rate,
        diagnosis: report.diagnosis_text,
        confidence: report.confidence,
        ats_pass: report.ats_pass
    });
}

// -------------------------------------------------------------
// Simulation Maneuver
// -------------------------------------------------------------
function runSimulationManeuver() {
    const isObstructive = Math.random() > 0.5;
    const fvc = isObstructive ? 3.10 : 3.85;
    const fev1 = isObstructive ? 1.85 : 3.15;
    const ratio = (fev1 / fvc) * 100;
    const pefrLps = isObstructive ? 4.6 : 7.6;

    const N = 100;
    const flowSamples = [];
    const volumeSamples = [];
    let curVol = 0;

    for (let i = 0; i < N; i++) {
        const t = (i / N) * 6.0;
        let flow = 0;
        if (t < 0.15) {
            flow = (t / 0.15) * pefrLps;
        } else {
            const decay = isObstructive ? 0.85 : 1.35;
            flow = pefrLps * Math.exp(-decay * (t - 0.15));
        }
        flowSamples.push(parseFloat(flow.toFixed(2)));
        curVol += flow * (6.0 / N);
        if (curVol > fvc) curVol = fvc;
        volumeSamples.push(parseFloat(curVol.toFixed(2)));
    }

    const simReport = {
        type: "SMARTSPIRO_REPORT",
        fev1: fev1,
        fvc: fvc,
        fev1_fvc: ratio,
        pefr_lpm: pefrLps * 60,
        pefr_lps: pefrLps,
        fef2575: isObstructive ? 1.35 : 3.65,
        duration: 6.0,
        time_to_pefr: 0.15,
        fv_area: 0.5 * pefrLps * fvc,
        ats_pass: true,
        spo2: isObstructive ? 93.8 : 98.4,
        heart_rate: isObstructive ? 86 : 72,
        diagnosis_code: isObstructive ? 1 : 0,
        diagnosis_text: isObstructive ? "Mild Airflow Obstruction" : "Normal Lung Function",
        confidence: 0.978,
        flow_samples: flowSamples,
        volume_samples: volumeSamples
    };

    renderReport(simReport);
}

function exportCsvData() {
    if (sessionData.length === 0) {
        alert('No data to export yet. Run a simulation or connect to ESP32 first.');
        return;
    }
    const headers = ['Timestamp','FEV1 (L)','FVC (L)','FEV1/FVC (%)','PEFR (L/min)','PEFR (L/s)','FEF25-75 (L/s)','SpO2 (%)','Heart Rate (BPM)','Diagnosis','Confidence','ATS Pass'];
    const rows = sessionData.map(r => [
        r.timestamp,
        r.fev1.toFixed(2),
        r.fvc.toFixed(2),
        r.fev1_fvc.toFixed(1),
        r.pefr_lpm.toFixed(1),
        r.pefr_lps.toFixed(2),
        r.fef2575.toFixed(2),
        r.spo2.toFixed(1),
        Math.round(r.heart_rate),
        `"${r.diagnosis}"`,
        (r.confidence * 100).toFixed(1) + '%',
        r.ats_pass ? 'PASS' : 'FAIL'
    ]);
    const csvContent = [headers.join(','), ...rows.map(r => r.join(','))].join('\n');
    const blob = new Blob([csvContent], { type: 'text/csv;charset=utf-8;' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = `SmartSpiro_Session_${new Date().toISOString().replace(/[:.]/g,'-')}.csv`;
    document.body.appendChild(a);
    a.click();
    document.body.removeChild(a);
    URL.revokeObjectURL(url);
}
