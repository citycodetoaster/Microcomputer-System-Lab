import sys
import json
import threading
import time
import Jetson.GPIO as GPIO


GPIO.setwarnings(False)
GPIO.setmode(GPIO.BCM)


SPICLK = 11
SPIMISO = 9
SPIMOSI = 10
SPICS = 8
PHOTO_CH = 0


PIN_LED1 = 4
PIN_LED2 = 17
PIN_LED3 = 27
PIN_LED4 = 22
LED_PINS = [PIN_LED1, PIN_LED2, PIN_LED3, PIN_LED4]


system_state = {
    "adc": 0,             
    "is_daytime": True,   # True=白天
    "current_hour": 6,    # 預設從早上 6 點開始
    "mode": "Day",        # 狀態文字
    "running": False,     # 預設暫停 (只影響 LED 和 感測器，不影響時間)
    "threshold": 300,     
    "blink_freq": 0.5,    
    "program_active": True
}
state_lock = threading.Lock()


def init_gpio():
    GPIO.setup(SPIMOSI, GPIO.OUT)
    GPIO.setup(SPIMISO, GPIO.IN)
    GPIO.setup(SPICLK, GPIO.OUT)
    GPIO.setup(SPICS, GPIO.OUT)
    GPIO.setup(LED_PINS, GPIO.OUT, initial=GPIO.LOW)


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


def sensor_thread():
    while system_state["program_active"]:
        if system_state["running"]:
            val = readadc(PHOTO_CH, SPICLK, SPIMOSI, SPIMISO, SPICS)
            with state_lock:
                system_state["adc"] = val
        else:
          
            time.sleep(0.1) 
        time.sleep(0.1)


def timer_thread():
    while system_state["program_active"]:
       
        with state_lock:
            h = system_state["current_hour"]
          
            if 6 <= h < 18:
                system_state["is_daytime"] = True
            else:
                system_state["is_daytime"] = False

        
        for _ in range(10): 
            if not system_state["program_active"]: break
            time.sleep(0.1) 

    
        if system_state["program_active"]:
            with state_lock:
                # 小時 +1，如果超過 23 就回到 0
                system_state["current_hour"] = (system_state["current_hour"] + 1) % 24


def led_thread():
    blink_toggle = False
    while system_state["program_active"]:
        
        if not system_state["running"]:
            GPIO.output(LED_PINS, GPIO.LOW)
            with state_lock: system_state["mode"] = "System Paused (Time keeps running)"
            time.sleep(0.2)
            continue

        
        with state_lock:
            adc = system_state["adc"]
            is_day = system_state["is_daytime"]
            th = system_state["threshold"]
            freq = system_state["blink_freq"]

        if is_day:
            # 白天：LED 全滅
            GPIO.output(LED_PINS, GPIO.LOW)
            with state_lock: system_state["mode"] = "Day (OFF)"
            time.sleep(0.1)
        else:
            # 晚上：判斷光照
            if adc < th:
                # 光照充足 -> 恆亮S
                with state_lock: system_state["mode"] = "Night (Stable) - ON"
                GPIO.output(LED_PINS, GPIO.HIGH)
                time.sleep(0.1)
            else:
		# 光照不足 -> 閃爍
                with state_lock: system_state["mode"] = "Night (Low Light) - Blinking"
                blink_toggle = not blink_toggle
                GPIO.output(LED_PINS, GPIO.HIGH if blink_toggle else GPIO.LOW)
                time.sleep(freq)

if __name__ == '__main__':
    try:
        init_gpio()
        t1 = threading.Thread(target=sensor_thread, daemon=True)
        t2 = threading.Thread(target=timer_thread, daemon=True)
        t3 = threading.Thread(target=led_thread, daemon=True)
        t1.start(); t2.start(); t3.start()

        for line in sys.stdin:
            if not line: break
            try:
                req = json.loads(line)
                cmd = req.get("command")
                val = req.get("value")

                with state_lock:
                    if cmd == "get_status":
                        pass 
                    elif cmd == "toggle_run":
                        system_state["running"] = not system_state["running"]
                    elif cmd == "set_threshold":
                        if val is not None: system_state["threshold"] = int(val)
                    elif cmd == "set_freq":
                        if val is not None: system_state["blink_freq"] = float(val)

                    print(json.dumps(system_state))
                    sys.stdout.flush()
            except:
                pass

    except KeyboardInterrupt:
        pass
    finally:
        system_state["program_active"] = False
        time.sleep(0.5)
        GPIO.cleanup()
