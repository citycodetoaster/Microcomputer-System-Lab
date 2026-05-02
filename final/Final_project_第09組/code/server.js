const express = require('express');
const { spawn } = require('child_process');
const bodyParser = require('body-parser');
const path = require('path');

const app = express();
const PORT = 3000;


const pythonProcess = spawn('python3', ['main.py']);


let latestStatus = {
    adc: 0,
    is_daytime: true,
    current_hour: 6,
    mode: "Waiting...",
    running: false,
    threshold: 300,
    blink_freq: 0.5
};


pythonProcess.stdout.on('data', (data) => {
    try {
     
        const lines = data.toString().split('\n');
        lines.forEach(line => {
            if (line.trim() !== '') {
                latestStatus = JSON.parse(line);
    
            }
        });
    } catch (e) {
        console.error('JSON Parse Error:', e);
    }
});

pythonProcess.stderr.on('data', (data) => {
    console.error(`Python Error: ${data}`);
});


app.use(bodyParser.json());
app.use(express.static('public')); 


app.get('/api/status', (req, res) => {
  
    sendToPython('get_status'); 
    res.json(latestStatus);
});


app.post('/api/control', (req, res) => {
    const { command, value } = req.body;
    sendToPython(command, value);
    res.json({ status: 'sent', command });
});


function sendToPython(cmd, val = null) {
    const payload = JSON.stringify({ command: cmd, value: val });
    pythonProcess.stdin.write(payload + '\n');
}


app.listen(PORT, () => {
    console.log(`Web Controller running at http://localhost:${PORT}`);
});


process.on('SIGINT', () => {
    pythonProcess.kill();
    process.exit();
});
