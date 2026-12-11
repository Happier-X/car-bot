"""Raspberry Pi Pico / MicroPython main.py for the CHF bench variant."""
from machine import Pin, UART, WDT
from math import sqrt
from time import ticks_us, ticks_add, ticks_diff, sleep_us

step = Pin(2, Pin.OUT, value=0)
direction = Pin(3, Pin.OUT, value=0)
enable_n = Pin(4, Pin.OUT, value=1)
zero_n = Pin(5, Pin.IN, Pin.PULL_UP)
fault_n = Pin(6, Pin.IN, Pin.PULL_UP)
sleep_n = Pin(7, Pin.OUT, value=0)
uart = UART(0, 115200, tx=Pin(0), rx=Pin(1), timeout=0, timeout_char=0)
watchdog = WDT(timeout=1000)

LEASE_US = 1500000
MAX_SPEED = 1200
ACCEL = 1800
MIN_SPEED = 120
MAX_MOVE_US = 7000000
DIR_POSITIVE = 1  # Check at low speed with the pulley disconnected first.

state = "UNHOMED"
position = target = start = 0
lease_at = move_at = pulse_at = ticks_us()
buffer = bytearray()
discard = False
saw_zero_open = False


def disable(next_state):
    global state, saw_zero_open
    step.off()
    enable_n.on()
    sleep_n.off()
    saw_zero_open = False
    state = next_state


def reply(value):
    uart.write((value + "\n").encode())


def command(line, now, zero_stable):
    global position, target, start, state, lease_at, move_at, pulse_at
    if line == b"STOP":
        disable("UNHOMED")
        reply("OK")
    elif line == b"STATUS":
        lease_at = now
        reply("OK %s %d" % (state, position))
    elif line == b"HOME":
        if state == "MOVING" or not (saw_zero_open and zero_stable):
            reply("ERR zero_required")
            return
        disable("UNHOMED")
        sleep_n.on()
        sleep_us(1500)
        if not fault_n.value():
            disable("FAULT")
            reply("ERR driver_fault")
            return
        position = target = 0
        lease_at = ticks_us()
        enable_n.off()
        state = "READY"
        reply("OK")
    elif line.startswith(b"PAN "):
        try:
            millidegrees = int(line[4:])
        except ValueError:
            reply("ERR angle")
            return
        if abs(millidegrees) > 60000:
            reply("ERR range")
            return
        if state != "READY":
            reply("ERR busy" if state == "MOVING" else "ERR unhomed")
            return
        steps = (abs(millidegrees) * 112 + 1500) // 3000
        target = steps if millidegrees >= 0 else -steps
        lease_at = now
        if target != position:
            start = position
            direction.value(DIR_POSITIVE if target > position else 1 - DIR_POSITIVE)
            move_at, pulse_at = now, ticks_add(now, 100)
            state = "MOVING"
        reply("OK")
    else:
        reply("ERR command")


zero_since = ticks_us()
while True:
    watchdog.feed()
    now = ticks_us()
    if zero_n.value():
        saw_zero_open = True
        zero_since = now
    zero_stable = ticks_diff(now, zero_since) >= 30000

    if state in ("READY", "MOVING"):
        if (not fault_n.value() or ticks_diff(now, lease_at) >= LEASE_US or
                (zero_stable and abs(position) > 112)):
            disable("FAULT")
        elif state == "MOVING":
            if ticks_diff(now, move_at) >= MAX_MOVE_US:
                disable("FAULT")
            elif ticks_diff(now, pulse_at) >= 0:
                step.on()
                sleep_us(4)
                step.off()
                position += 1 if target > position else -1
                if position == target:
                    if target == 0 and zero_n.value():
                        disable("FAULT")
                    else:
                        state = "READY"
                else:
                    distance = min(abs(position - start), abs(target - position))
                    speed = min(MAX_SPEED, sqrt(MIN_SPEED**2 + 2 * ACCEL * distance))
                    pulse_at = ticks_add(now, int(1000000 / speed))

    for byte in uart.read(16) or b"":
        if byte == 10:
            if not discard:
                command(bytes(buffer).strip(), ticks_us(), zero_stable)
            del buffer[:]
            discard = False
        elif not discard:
            if len(buffer) < 32:
                buffer.append(byte)
            else:
                discard = True
