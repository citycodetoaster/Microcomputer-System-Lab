import sys
import json
import threading
import time
import Jetson.GPIO as GPIO

# --- GPIO 設定 ---
GPIO.setwarnings(False)
GPIO.setmode(GPIO.BCM)

# 腳位定義
SPICLK = 11
SPIMISO = 9
SPIMOSI = 10
SPICS = 8
PHOTO_CH = 0
PIN_LED1 = 4    
PIN_LED2 = 17

# 目標：從 1 加到 50,000,000
TARGET_NUM = 50000000
MAX_SCORE = int(TARGET_NUM * (TARGET_NUM + 1) / 2) 

# 全域變數
system_state = {
    "adc": 0,
    "sys": "Idle",  # Idle, Run, Wait, Done
    "led": "OFF",
    "result": 0,
    "i": 1,
    "is_running": False
}

state_lock = threading.Lock()

# --- 初始化 GPIO ---
def init_gpio():
    GPIO.setup(SPIMOSI, GPIO.OUT)
    GPIO.setup(SPIMISO, GPIO.IN)
    GPIO.setup(SPICLK, GPIO.OUT)
    GPIO.setup(SPICS, GPIO.OUT)
    GPIO.setup(PIN_LED1, GPIO.OUT, initial=GPIO.LOW)
    GPIO.setup(PIN_LED2, GPIO.OUT, initial=GPIO.LOW)

# --- SPI 讀取函數 ---
def readadc(adcnum, clockpin, mosipin, misopin, cspin):
    if ((adcnum > 7) or (adcnum < 0)): return -1
    GPIO.output(cspin, True)
    GPIO.output(clockpin, False)
    GPIO.output(cspin, False)
    commandout = adcnum
    commandout |= 0x18
    commandout <<= 3
    for i in range(5):
        if (commandout & 0x80): GPIO.output(mosipin, True)
        else: GPIO.output(mosipin, False)
        commandout <<= 1
        GPIO.output(clockpin, True)
        GPIO.output(clockpin, False)
    adcout = 0
    for i in range(12):
        GPIO.output(clockpin, True)
        GPIO.output(clockpin, False)
        adcout <<= 1
        if (GPIO.input(misopin)): adcout |= 0x1
    GPIO.output(cspin, True)
    adcout >>= 1
    return adcout

# --- Thread 1: 感測 (Sensor) ---
def sensor_thread():
    while True:
        val = readadc(PHOTO_CH, SPICLK, SPIMOSI, SPIMISO, SPICS)
        with state_lock:
            system_state["adc"] = val
        time.sleep(0.05)

# --- Thread 2: 運算 (Calculation) ---
# 這個執行緒只負責算數學和判斷邏輯，不負責閃燈，所以不會被卡住
def calculation_thread():
    BATCH_SIZE = 100000 
    
    while True:
        # 1. 讀取數據
        running = False
        current_adc = 0
        current_result = 0
        
        with state_lock:
            current_adc = system_state["adc"]
            running = system_state["is_running"]
            current_result = system_state["result"]
        
        # 2. 如果沒在跑，就休息
        if not running:
            # 判斷是否已完成
            with state_lock:
                if current_result >= MAX_SCORE:
                    system_state["sys"] = "Done"
                else:
                    system_state["sys"] = "Idle"
            time.sleep(0.1)
            continue

        # 3. 邏輯判斷
        threshold = 300
        
        if current_adc < threshold:
            # [Run 模式] 光線充足 -> 全速運算
            with state_lock:
                system_state["sys"] = "Run" # 告訴 LED thread 現在是 Run
                
                start_i = system_state["i"]
                if start_i > TARGET_NUM:
                    system_state["is_running"] = False
                    system_state["sys"] = "Done"
                    continue

                end_i = min(start_i + BATCH_SIZE, TARGET_NUM + 1)
                count = end_i - start_i
                batch_sum = (start_i + (end_i - 1)) * count // 2
                
                system_state["result"] += batch_sum
                system_state["i"] = end_i
                
                if system_state["result"] >= MAX_SCORE:
                    system_state["is_running"] = False
                    system_state["sys"] = "Done"
            
            # 實際上幾乎是全速運行，不會被 LED 的 0.01s 影響
            time.sleep(0.01) 
            
        else:
            # [Wait 模式] 光線不足 -> 暫停運算
            with state_lock:
                system_state["sys"] = "Wait"
            time.sleep(0.1) # 暫停時可以睡久一點

# --- Thread 3: LED 控制 (Indicator) ---
# 這個執行緒專門負責「睡覺和閃爍」，不會拖累運算
def led_thread():
    led_toggle = False
    
    while True:
        current_sys = "Idle"
        with state_lock:
            current_sys = system_state["sys"]
        
        delay = 0.1
        
        if current_sys == "Run":
            delay = 0.5  # 快閃
            led_toggle = not led_toggle
        elif current_sys == "Wait":
            delay = 2.0  # 慢閃
            led_toggle = not led_toggle
        else:
            # Idle 或 Done，LED 全關
            delay = 0.1
            led_toggle = False
            
        # 硬體控制
        GPIO.output(PIN_LED1, GPIO.HIGH if led_toggle else GPIO.LOW)
        
        # 更新狀態讓網頁知道 LED 是亮還是暗
        with state_lock:
            system_state["led"] = "ON" if led_toggle else "OFF"
            
        time.sleep(delay)

# --- 主程式 ---
if __name__ == '__main__':
    init_gpio()

    # 啟動三個執行緒
    t1 = threading.Thread(target=sensor_thread)
    t2 = threading.Thread(target=calculation_thread) # 負責算
    t3 = threading.Thread(target=led_thread)         # 負責閃
    
    t1.daemon = True
    t2.daemon = True
    t3.daemon = True
    
    t1.start()
    t2.start()
    t3.start()

    # 主迴圈處理 Node.js 指令
    for line in sys.stdin:
        try:
            req = json.loads(line)
            cmd = req.get("command")
            response = {}

            if cmd == "get_status":
                with state_lock:
                    response = system_state.copy()
            
            elif cmd == "start_cal":
                with state_lock:
                    system_state["is_running"] = True
                    system_state["result"] = 0
                    system_state["i"] = 1
                response = {"status": "ok", "msg": "Started"}
            
            elif cmd == "stop_cal":
                with state_lock:
                    system_state["is_running"] = False
                response = {"status": "ok", "msg": "Stopped"}

            if 'id' in req:
                response['id'] = req.get('id')
            
            print(json.dumps(response), flush=True)

        except Exception as e:
            sys.stderr.write(f"Error: {e}\n")

    GPIO.cleanup()