# 檔案位置: Lab7/gpio_control.py
import Jetson.GPIO as GPIO
import time
import sys
import json
import threading

# --- 腳位設定 ---
GPIO.setwarnings(False)
GPIO.setmode(GPIO.BCM)

SPICLK = 11
SPIMISO = 9
SPIMOSI = 10
SPICS = 8
PIN_LED1 = 4   
PIN_LED2 = 17
PHOTO_CH = 0

# --- 全域變數 (用於執行緒間溝通) ---
current_mode = ""   # "AUTO" 或 "MANUAL"
last_adc_val = 0        # 儲存最新的 ADC 值供閃爍邏輯使用
running = True          # 控制程式結束
auto_mode = None        # threading.Event 用來控制 blink_worker 是否執行

def init_gpio():
    GPIO.setup(SPIMOSI, GPIO.OUT)
    GPIO.setup(SPIMISO, GPIO.IN)
    GPIO.setup(SPICLK, GPIO.OUT)
    GPIO.setup(SPICS, GPIO.OUT)
    GPIO.setup(PIN_LED1, GPIO.OUT, initial=GPIO.LOW)
    GPIO.setup(PIN_LED2, GPIO.OUT, initial=GPIO.LOW)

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

# --- 背景執行緒：專門負責「自動閃爍」 ---
# 這個執行緒不會讀寫 stdin/stdout，只負責控制硬體行為
def blink_worker():
    global current_mode, last_adc_val
    # 使用 Event 來控制是否啟用自動閃爍，這樣切到 MANUAL 時會完全不改變 LED
    global auto_mode
    while running:
        # 等待 auto_mode 被 set；如果被 clear，則在這裡阻塞不變更 LED
        if auto_mode is None:
            time.sleep(0.1)
            continue

        # wait 返回 True 表示目前是 AUTO 模式，可以執行閃爍；timeout 用來讓 loop 可以回應 running
        if auto_mode.wait(timeout=0.1):
            # 根據主執行緒讀到的 ADC 值來決定閃爍速度
            delay = 0.5
            if last_adc_val < 300:
                delay = 0.1
            elif last_adc_val < 600:
                delay = 0.5
            else:
                delay = 1.0

            # 執行閃爍步驟，但在長時間 sleep 前短時間分段，讓模式切換能盡快生效
            GPIO.output(PIN_LED1, GPIO.HIGH)
            GPIO.output(PIN_LED2, GPIO.LOW)
            # 分段 sleep，每 0.1s 檢查一次 auto_mode/running
            slept = 0.0
            while slept < delay and running and auto_mode.is_set():
                time.sleep(0.1)
                slept += 0.1

            # 如果在等待期間模式被切走，就跳過下一步，避免覆寫手動狀態
            if not running or not auto_mode.is_set():
                continue

            GPIO.output(PIN_LED1, GPIO.LOW)
            GPIO.output(PIN_LED2, GPIO.HIGH)
            slept = 0.0
            while slept < delay and running and auto_mode.is_set():
                time.sleep(0.1)
                slept += 0.1
        else:
            # timeout 過後繼續 loop（仍為 MANUAL / event 未 set）
            continue

# --- 主程式：專門處理 Node.js 的請求 ---
if __name__ == '__main__':
    try:
        init_gpio()

        # 如果有由 command-line 傳入的指令，就視為「一次性呼叫」，執行後立即結束
        # 這樣可以配合 Node.js 每次 spawn 一個 python process 的做法
        if len(sys.argv) > 1:
            arg_cmd = sys.argv[1]
            if arg_cmd == 'read_adc':
                val = readadc(PHOTO_CH, SPICLK, SPIMOSI, SPIMISO, SPICS)
                # 直接輸出純數字，讓 Node.js 端方便解析
                print(val)
                GPIO.cleanup()
                sys.exit(0)
            elif arg_cmd == 'write_led':
                # 參數格式: write_led <led> <state>
                if len(sys.argv) >= 4:
                    led = sys.argv[2]
                    state = sys.argv[3]
                    target_pin = PIN_LED1 if str(led) == "1" else PIN_LED2
                    output_val = GPIO.HIGH if state.lower() == "on" else GPIO.LOW
                    GPIO.output(target_pin, output_val)
                    print('ok')
                    GPIO.cleanup()
                    sys.exit(0)
                else:
                    print('error')
                    GPIO.cleanup()
                    sys.exit(1)

        # 初始化用來控制背景閃爍的 Event
        auto_mode = threading.Event()

        # 啟動背景閃爍執行緒
        t = threading.Thread(target=blink_worker)
        t.daemon = True # 設定為 Daemon，主程式結束它也會跟著結束
        t.start()

        # 主迴圈：阻塞式等待 Node.js 的指令
        for line in sys.stdin:
            try:
                # 1. 讀取指令
                req = json.loads(line)
                cmd = req.get("command")
                response = {}

                # 2. 處理 read_adc
                if cmd == "read_adc":
                    # 讀取硬體
                    val = readadc(PHOTO_CH, SPICLK, SPIMOSI, SPIMISO, SPICS)
                    last_adc_val = val # 更新給背景執行緒用

                    # 準備回傳
                    response = {"adc": val}

                # 3. 處理 write_led
                elif cmd == "write_led":
                    # 切換到 MANUAL 模式，背景閃爍暫停，不會覆寫手動控制
                    current_mode = "MANUAL"
                    if auto_mode is not None:
                        auto_mode.clear()

                    led = req.get("led")
                    state = req.get("state")
                    target_pin = PIN_LED1 if str(led) == "1" else PIN_LED2
                    output_val = GPIO.HIGH if state.lower() == "on" else GPIO.LOW

                    # 執行硬體操作
                    GPIO.output(target_pin, output_val)

                    response = {"status": "ok", "msg": f"LED{led} {state}"}

                # 3b. 處理 set_mode：直接設定 AUTO 或 MANUAL，不改變 LED 本身
                elif cmd == "set_mode":
                    mode = req.get("mode")
                    # 關閉所有 LED（要求：呼叫 set_mode 時關閉所有 LED）
                    try:
                        GPIO.output(PIN_LED1, GPIO.LOW)
                        GPIO.output(PIN_LED2, GPIO.LOW)
                    except Exception:
                        pass

                    if mode == "AUTO":
                        current_mode = "AUTO"
                        if auto_mode is not None:
                            auto_mode.set()
                        response = {"status": "ok", "msg": "mode set to AUTO"}
                    else:
                        current_mode = "MANUAL"
                        if auto_mode is not None:
                            auto_mode.clear()
                        response = {"status": "ok", "msg": "mode set to MANUAL"}

                # 4. 回傳結果給 Node.js (這是這次 Request 的回應)
                # 如果 request 含有 id，則回傳時也帶上 id，方便呼叫端配對
                if isinstance(req, dict) and 'id' in req:
                    try:
                        response['id'] = req.get('id')
                    except Exception:
                        pass
                # flush=True 確保 Node.js 馬上收到
                print(json.dumps(response), flush=True)

            except json.JSONDecodeError:
                pass

    except KeyboardInterrupt:
        running = False
        # 若背景執行緒在 wait()，先 set 讓它可以退出
        try:
            if auto_mode is not None:
                auto_mode.set()
        except Exception:
            pass
        # 等待背景執行緒結束 (非必須，但較乾淨)
        try:
            t.join(timeout=1.0)
        except Exception:
            pass
        GPIO.cleanup()
