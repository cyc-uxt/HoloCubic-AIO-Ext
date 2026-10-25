import os
import time
from pathlib import Path

import serial

PORT = "COM3"
OUT = str(Path(__file__).resolve().parents[1] / "logs" / "serial_deepseek.log")
DURATION = 180

os.makedirs(os.path.dirname(OUT), exist_ok=True)
end = time.time() + DURATION
with open(OUT, "a", encoding="utf-8", errors="replace") as f:
    f.write(f"\n===== capture start {time.strftime('%Y-%m-%d %H:%M:%S')} =====\n")
    f.flush()
    while time.time() < end:
        try:
            s = serial.Serial(PORT, 115200, timeout=0.3, dsrdtr=False, rtscts=False)
            s.setDTR(False)
            s.setRTS(False)
            f.write(f"----- opened {time.strftime('%H:%M:%S')} -----\n")
            f.flush()
            while time.time() < end:
                data = s.read(2048)
                if data:
                    f.write(data.decode("utf-8", "replace"))
                    f.flush()
            s.close()
        except Exception as exc:
            f.write(f"\n----- port error {time.strftime('%H:%M:%S')}: {exc} -----\n")
            f.flush()
            time.sleep(1)
    f.write(f"\n===== capture end {time.strftime('%Y-%m-%d %H:%M:%S')} =====\n")
