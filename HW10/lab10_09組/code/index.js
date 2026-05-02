const express = require("express");
const app = express();
const child_process = require("child_process");
const path = require("path");

app.use(express.json());
app.use(express.static(__dirname)); // 修改：直接提供當前目錄，方便讀取 index.html
app.use(express.urlencoded({ extended: true }));

// --- 修改 1: 指向新的 Lab 10 Python 控制器 ---
const PYTHON_SCRIPT = './lab10_controller.py';

// 啟動 Python 子程序 (這部分保持原本架構)
const python = child_process.spawn('python3', [PYTHON_SCRIPT], { stdio: ['pipe', 'pipe', 'pipe'] });

let stdoutBuf = '';
const pending = new Map();
let nextReqId = 1;

python.stdout.on('data', (data) => {
    stdoutBuf += data.toString();
    const lines = stdoutBuf.split(/\r?\n/);
    stdoutBuf = lines.pop();
    for (const line of lines) {
        if (!line) continue;
        try {
            const obj = JSON.parse(line);
            if (obj && obj.id && pending.has(String(obj.id))) {
                pending.get(String(obj.id))(null, obj);
                pending.delete(String(obj.id));
            }
        } catch (e) {
            console.error('Failed to parse python stdout line:', line);
        }
    }
});

python.stderr.on('data', (data) => {
    console.error('PYTHON STDERR:', data.toString());
});

// 通用函數：發送指令給 Python 並等待回應
function runPython(cmdObj, timeout = 3000) {
    return new Promise((resolve, reject) => {
        const id = String(nextReqId++);
        const payload = Object.assign({ id: id }, cmdObj);
        pending.set(id, (err, resp) => {
            if (err) return reject(err);
            resolve(resp);
        });
        try {
            python.stdin.write(JSON.stringify(payload) + '\n');
        } catch (e) {
            pending.delete(id);
            return reject(e);
        }
    });
}

// --- API 路由 (針對 Lab 10 修改) ---

// 1. 取得完整系統狀態 (整合 ADC, LED, System Status)
app.get("/api/status", async (req, res) => {
    try {
        const result = await runPython({ command: 'get_status' });
        res.json(result);
    } catch (err) {
        res.status(500).json({ error: "Failed to get status" });
    }
});

// 2. 開始計算 (觸發 Lab 9 運算)
app.post("/api/start", async (req, res) => {
    try {
        const result = await runPython({ command: 'start_cal' });
        res.json(result);
    } catch (err) {
        res.status(500).json({ error: "Control failed" });
    }
});

// 3. 停止計算 (Lab 10 新增功能)
app.post("/api/stop", async (req, res) => {
    try {
        const result = await runPython({ command: 'stop_cal' });
        res.json(result);
    } catch (err) {
        res.status(500).json({ error: "Control failed" });
    }
});

// 啟動伺服器
const PORT = 8080;
app.listen(PORT, () => {
    console.log(`Server is running at http://localhost:${PORT}`);
});

function shutdown() {
    try { python.stdin.end(); python.kill(); } catch (e) {}
}
process.on('exit', shutdown);
process.on('SIGINT', () => { shutdown(); process.exit(0); });
