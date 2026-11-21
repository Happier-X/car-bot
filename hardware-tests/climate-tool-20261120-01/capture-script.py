import re
import sys
import time
from pathlib import Path

import serial

port = "COM6"
seconds = int(sys.argv[2]) if len(sys.argv) > 2 else 240
out = Path(sys.argv[1])
ansi = re.compile(r"\x1b\[[0-9;?]*[A-Za-z]")

deadline = time.time() + seconds
with serial.Serial(port, 115200, timeout=0.1) as ser, out.open("w", encoding="utf-8", errors="replace") as f:
    f.write(f"# capture {port} for {seconds}s, started {time.strftime('%Y-%m-%d %H:%M:%S')}\n")
    f.flush()
    while time.time() < deadline:
        try:
            data = ser.read(4096)
        except serial.SerialException as exc:
            f.write(f"\n# serial exception: {exc}\n")
            f.flush()
            break
        if data:
            text = ansi.sub("", data.decode("utf-8", errors="replace")).replace("\r", "")
            f.write(text)
            f.flush()
print("CAPTURE_DONE")
