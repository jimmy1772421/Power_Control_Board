"""View USB CDC telemetry and optionally save CSV. Requires pyserial."""
import argparse
import csv
import json
import sys
import time
from datetime import datetime, timezone

FIELDS = ("pc_time", "seq", "ms", "sample_ms", "state", "enabled",
          "set_mv", "command_mv", "vin_mv", "vout_mv", "iout_ma", "vdda_mv")

def parse_frame(line):
    obj = json.loads(line)
    if not isinstance(obj, dict) or obj.get("v") != 1:
        raise ValueError("Unsupported telemetry format")
    for key in ("seq", "ms", "sample_ms", "set_mv", "command_mv"):
        if type(obj.get(key)) is not int or not 0 <= obj[key] <= 0xFFFFFFFF:
            raise ValueError("Invalid field " + key)
    if type(obj.get("enabled")) is not bool or not isinstance(obj.get("state"), str):
        raise ValueError("Invalid status")
    m = obj.get("measurements")
    if m is not None:
        if not isinstance(m, dict):
            raise ValueError("Invalid measurements")
        for key in ("vin_mv", "vout_mv", "iout_ma", "vdda_mv"):
            if type(m.get(key)) is not int or not 0 <= m[key] <= 0xFFFFFFFF:
                raise ValueError("Invalid measurement " + key)
    row = {k: obj[k] for k in FIELDS if k in obj}
    row["pc_time"] = datetime.now(timezone.utc).isoformat()
    row.update({k: m[k] if m is not None else "" for k in FIELDS[-4:]})
    return row

def display(row):
    def value(key):
        return "---" if row[key] == "" else f"{row[key]/1000:.3f}"
    return (f"{row['ms']/1000:9.2f}s  {row['state']:9s} "
            f"SET {row['set_mv']/1000:5.1f} V  "
            f"Vin {value('vin_mv'):>7s} V  Vout {value('vout_mv'):>7s} V  "
            f"Iout {value('iout_ma'):>7s} A")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", help="COM port, e.g. COM5 or /dev/ttyACM0")
    parser.add_argument("--list", action="store_true", help="List serial ports")
    parser.add_argument("--csv", help="Create a CSV log (existing files are preserved)")
    args = parser.parse_args()
    try:
        import serial
        from serial.tools import list_ports
    except ImportError:
        parser.exit(1, "Install dependencies using python -m pip install -r tools/requirements.txt\n")
    ports = list(list_ports.comports())
    if args.list:
        for p in ports:
            print(f"{p.device}: {p.description} [{p.hwid}]")
        return
    port = args.port
    if not port:
        candidates = [p.device for p in ports if (p.vid, p.pid) == (0x0483, 0x5740)]
        if len(candidates) != 1:
            parser.error("Use --list, then specify --port COMx.")
        port = candidates[0]
    log = None
    try:
        if args.csv:
            log = open(args.csv, "x", newline="", encoding="utf-8")
        writer = csv.DictWriter(log, fieldnames=FIELDS) if log else None
        if writer:
            writer.writeheader()
        print(f"Monitoring {port}. Ctrl+C stops the viewer; it does not disable the converter.")
        while True:
            try:
                with serial.Serial(port, 115200, timeout=1) as device:
                    # Consume a partial line if attached in the middle of a frame.
                    device.reset_input_buffer()
                    last_frame = time.monotonic()
                    while True:
                        line = device.read_until(b"\n", size=1024)
                        if not line:
                            if time.monotonic() - last_frame > 5:
                                print("No telemetry for 5 seconds. Check firmware, cable and power.",
                                      file=sys.stderr)
                                last_frame = time.monotonic()
                            continue
                        try:
                            row = parse_frame(line)
                        except (ValueError, UnicodeError, TypeError, KeyError):
                            continue
                        last_frame = time.monotonic()
                        print(display(row), flush=True)
                        if writer:
                            writer.writerow(row)
                            log.flush()
            except (serial.SerialException, OSError) as error:
                print(f"Serial connection lost: {error}. Retrying {port}...", file=sys.stderr)
                time.sleep(1)
    except KeyboardInterrupt:
        print("\nViewer stopped.")
    except OSError as error:
        parser.exit(1, str(error) + "\n")
    finally:
        if log:
            log.close()

if __name__ == "__main__":
    main()
