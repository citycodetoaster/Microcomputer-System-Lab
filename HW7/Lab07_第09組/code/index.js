// 檔案位置: Lab7/index.js
const express = require("express");
const app = express();
const child_process = require("child_process");
const path = require("path");

app.use(express.json());
app.use(express.static('./public')); // 設定靜態檔案目錄
app.use(express.urlencoded({ extended: true }));

// 定義 Python 腳本路徑 (在同一層目錄)
const PYTHON_SCRIPT = './gpio_control.py';

// --- 封裝執行 Python 的 Promise 函式 ---
// Start a single persistent Python child process and communicate via stdin/stdout.
// This keeps the Python process running until the Node server (or terminal) is stopped.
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
            } else {
                // No id match: ignore or log
                console.warn('Unmatched python response:', obj);
            }
        } catch (e) {
            console.error('Failed to parse python stdout line:', line);
        }
    }
});

python.stderr.on('data', (data) => {
    console.error('PYTHON STDERR:', data.toString());
});

python.on('close', (code) => {
    console.log('Python process exited with', code);
    // Reject any pending requests
    for (const [id, cb] of pending) {
        cb(new Error('Python process exited'));
    }
    pending.clear();
});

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

        // timeout
        const to = setTimeout(() => {
            if (pending.has(id)) {
                pending.delete(id);
                reject(new Error('timeout'));
            }
        }, timeout);

        // wrap resolve to clear timeout
        const original = pending.get(id);
        pending.set(id, (err, resp) => {
            clearTimeout(to);
            original(err, resp);
        });
    });
}

// --- API路由 ---

// 1. 取得光敏電阻數值 (對應 Lab 項目一) [cite: 94]
app.get("/api/get_adc", async (req, res) => {
    try {
        const result = await runPython({ command: 'read_adc' });
        // result is an object returned from python, with { id, adc }
        res.json({ adc: result.adc });
    } catch (err) {
        res.status(500).json({ error: "Failed to read sensor" });
    }
});

// 2. 控制 LED 開關 (對應 Lab 項目二) [cite: 99]
app.post("/api/control_led", async (req, res) => {
    const { led, state } = req.body; 
    // led: "1" or "2", state: "on" or "off"
    
    console.log(`收到指令: LED ${led} -> ${state}`);

    try {
        const result = await runPython({ command: 'write_led', led: String(led), state: String(state) });
        res.json({ success: true, message: result.msg || result.status || 'ok' });
    } catch (err) {
        res.status(500).json({ success: false, message: "Control failed" });
    }
});


// 3. 設定模式 (AUTO / MANUAL)
app.post('/api/set_mode', async (req, res) => {
    const { mode } = req.body; // expected 'DETECT' or 'NO_DETECT'
    try {
        const mapped = (mode === 'DETECT') ? 'AUTO' : 'MANUAL';
        const result = await runPython({ command: 'set_mode', mode: mapped });
        res.json({ success: true, message: result.msg || 'ok' });
    } catch (err) {
        res.status(500).json({ success: false, message: 'Failed to set mode' });
    }
});

// 啟動伺服器
const PORT = 8080;
app.listen(PORT, () => {
    console.log(`Server is running at http://localhost:${PORT}`);
});

// 當 Node.js 要退出時，關閉 Python 子程序
function shutdown() {
    try {
        python.stdin.end();
        python.kill();
    } catch (e) {}
}

process.on('exit', shutdown);
process.on('SIGINT', () => { shutdown(); process.exit(0); });
process.on('SIGTERM', () => { shutdown(); process.exit(0); });

