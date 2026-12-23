#!/usr/bin/env python3
"""Read the Nucleo's ST-LINK virtual COM port, timestamp each line, print it
and save it to logs/. Non-interactive: stops after --seconds (0 = until Ctrl-C).

  tools/serial_log.py                     # live, until Ctrl-C
  tools/serial_log.py --seconds 20        # capture 20 s, then exit
  tools/serial_log.py --reset --seconds 10  # reset the board first, capture boot
"""
import argparse, datetime, glob, os, subprocess, sys, time
import serial

def find_port():
    ports = sorted(glob.glob("/dev/serial/by-id/*STLINK*") + glob.glob("/dev/serial/by-id/*STM32*"))
    if ports:
        return ports[0]
    ports = sorted(glob.glob("/dev/ttyACM*"))
    return ports[0] if ports else None

def reset_board():
    """Reset the MCU via ST-LINK; exit with the tool's output if that fails."""
    try:
        r = subprocess.run(["STM32_Programmer_CLI", "-c", "port=SWD", "mode=UR", "-rst"],
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    except FileNotFoundError:
        sys.exit("ERROR: STM32_Programmer_CLI not found on PATH (see tools/setup.sh)")
    if r.returncode != 0:
        sys.stderr.write(r.stdout.decode("utf-8", "replace"))
        sys.exit(f"ERROR: board reset failed (exit code {r.returncode}); nothing captured")

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", default=None)
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--seconds", type=float, default=0)
    ap.add_argument("--reset", action="store_true", help="reset the MCU via ST-LINK before capturing")
    ap.add_argument("--logdir", default=os.path.join(os.path.dirname(__file__), "..", "logs"))
    a = ap.parse_args()

    port = a.port or find_port()
    if not port:
        sys.exit("ERROR: no serial port found (is the Nucleo plugged in?)")
    os.makedirs(a.logdir, exist_ok=True)
    stamp = datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
    path = os.path.join(a.logdir, f"serial-{stamp}.log")
    latest = os.path.join(a.logdir, "latest.log")

    ser = serial.Serial(port, a.baud, timeout=0.2)
    ser.reset_input_buffer()
    if a.reset:
        reset_board()
    print(f"# port={port} baud={a.baud} log={path}", flush=True)
    t0 = time.monotonic()
    buf = b""
    with open(path, "w") as f:
        try:
            while a.seconds <= 0 or time.monotonic() - t0 < a.seconds:
                buf += ser.read(256)
                while b"\n" in buf:
                    line, buf = buf.split(b"\n", 1)
                    text = line.decode("utf-8", "replace").rstrip("\r")
                    out = f"{time.monotonic() - t0:9.3f} {text}"
                    print(out, flush=True)
                    f.write(out + "\n"); f.flush()
        except KeyboardInterrupt:
            pass
    try:
        if os.path.islink(latest) or os.path.exists(latest):
            os.remove(latest)
        os.symlink(os.path.basename(path), latest)
    except OSError:
        pass
    print(f"# saved {path}", flush=True)

if __name__ == "__main__":
    main()
