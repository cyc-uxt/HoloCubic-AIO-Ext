import os
import subprocess
import sys
import time

PROJECT = r'E:\VS_embedded\VS_ESP32\S3-25.4mm_AIO_1.0'
ESPTOOL = r'E:\VS_embedded\VS_ESP32\.pio_core\packages\tool-esptoolpy\esptool.py'
PORT = os.environ.get('FLASH_PORT', 'COM3')
BAUD = os.environ.get('FLASH_BAUD', '460800')
BASE = 0x10000
CHUNK = 128 * 1024
BEFORE = os.environ.get('FLASH_BEFORE', 'default_reset')
START_INDEX = int(os.environ.get('FLASH_START_INDEX', '0'))

fw_path = os.path.join(PROJECT, 'firmware', 'firmware.bin')
chunk_dir = os.path.join(PROJECT, 'firmware', 'chunks')
os.makedirs(chunk_dir, exist_ok=True)
data = open(fw_path, 'rb').read()
total = len(data)
print(f'firmware {total} bytes, chunk {CHUNK}, before={BEFORE}, start={START_INDEX}')

parts = []
for off in range(0, total, CHUNK):
    part = data[off:off + CHUNK]
    p = os.path.join(chunk_dir, f'chunk_{off:08x}.bin')
    with open(p, 'wb') as f:
        f.write(part)
    parts.append((off, p))

first_written = True
for idx, (off, p) in enumerate(parts):
    if idx < START_INDEX:
        continue
    last = idx == len(parts) - 1
    addr = BASE + off
    after = 'hard_reset' if last else 'no_reset'
    before_first = BEFORE if first_written else 'no_reset'
    first_written = False

    ok = False
    for attempt in range(1, 13):
        # After a failure, reset into the ROM/stub again; some boards drop the
        # USB-serial link after a couple of large writes.
        before_now = before_first if attempt == 1 else 'default_reset'
        cmd = [
            sys.executable, ESPTOOL, '--chip', 'esp32s3', '--port', PORT,
            '--baud', BAUD, '--before', before_now, '--after', after,
            'write_flash', '--flash_size', 'detect', hex(addr), p,
        ]
        print(f'[{idx+1}/{len(parts)}] 0x{addr:06x} attempt {attempt} ({before_now}) ...', flush=True)
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode == 0 and 'Hash of data verified' in r.stdout:
            print(f'  OK ({len(data[off:off+CHUNK])} bytes)', flush=True)
            ok = True
            break
        tail = (r.stdout + r.stderr).strip().splitlines()[-4:]
        print('  FAIL: ' + ' | '.join(tail), flush=True)
        time.sleep(5)
    if not ok:
        print(f'ABORT at 0x{addr:06x}', flush=True)
        sys.exit(1)
    if not last:
        time.sleep(float(os.environ.get('FLASH_GAP', '1')))

print('ALL CHUNKS OK', flush=True)
