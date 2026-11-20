import datetime
import re
import sys
import time

import serial

port = "COM6"
path = sys.argv[1]
duration = float(sys.argv[2]) if len(sys.argv) > 2 else 180.0
key = re.compile(
    r"rst:0x|MODEL_LOADER|Set WakeNet|AfeAudioEngine|StateMachine|"
    r"[Ww]ake|AudioCodec: Set output|>>|<<|Brownout|brownout|"
    r"Backtrace|Guru Meditation|ESP_ERROR|Activation|"
    r"Application: Network|WifiManager|WifiStation|"
    r"speaking|listening|connecting"
)

start = datetime.datetime.now()
end = time.time() + duration
captured = bytearray()
sessions = 0

with open(path, "ab", buffering=0) as f:
    f.write(f"\n=== WAKE WORD CAPTURE START {start.isoformat()} port={port} duration={duration} ===\n".encode())
    while time.time() < end:
        try:
            ser = serial.Serial()
            ser.port = port
            ser.baudrate = 115200
            ser.timeout = 0.2
            ser.dtr = False
            ser.rts = False
            ser.open()
            ser.dtr = False
            ser.rts = True
            time.sleep(0.15)
            ser.dtr = False
            ser.rts = False
            time.sleep(0.05)
            sessions += 1
            f.write(f"\n=== SESSION {sessions} RESET+OPEN {datetime.datetime.now().isoformat()} ===\n".encode())
            while time.time() < end:
                chunk = ser.read(4096)
                if chunk:
                    captured.extend(chunk)
                    f.write(chunk)
            ser.close()
        except Exception as exc:
            f.write(f"\n=== SESSION {sessions} CLOSED {datetime.datetime.now().isoformat()} {type(exc).__name__}: {exc} ===\n".encode())
            time.sleep(0.25)
    f.write(f"\n=== WAKE WORD CAPTURE END {datetime.datetime.now().isoformat()} sessions={sessions} bytes={len(captured)} ===\n".encode())

text = captured.decode("utf-8", errors="replace")
ansi = re.compile(r"\x1b\[[0-9;]*[A-Za-z]")
lines = [line.rstrip() for line in ansi.sub("", text).splitlines() if line.strip()]
print(f"SESSIONS={sessions} BYTES={len(captured)} LINES={len(lines)}")
for line in lines:
    if key.search(line):
        print(line[:320])
