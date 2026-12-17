# USB-C telemetry

Flash encoder-voltage-control, then connect the board's USB-C socket to a
computer using a data-capable cable. Windows should expose the STM32 CDC
device as a COM port. Use the board USB connector for this stream.

From the repository root on Windows, run:

```powershell
py -m pip install -r tools/requirements.txt
py tools/telemetry_monitor.py --list
py tools/telemetry_monitor.py --port COM5 --csv run.csv
```

Replace COM5 with the listed port. With exactly one ST CDC device, --port
can be omitted. On Linux or macOS use python3 and the appropriate serial
device path. The logger refuses to overwrite an existing CSV.

The viewer prints SET, Vin, Vout, Iout and state. CSV also contains the
ramped command voltage, ADC reference supply and timestamps. Iout requires
the IMONOUT wire and correct calibration. A disconnected current input
does not provide a meaningful reading.

Firmware attempts a frame every 100 ms independently of OLED refresh.
If the host is disconnected or USB is busy, the frame is dropped without
waiting. A sequence gap can indicate dropped data. The stream is newline
delimited JSON, version 1. Times are milliseconds since MCU boot, wrapping
at 32 bits. sample_ms is the last successful measurement time. Invalid
measurements are null and appear blank in CSV. Voltages are millivolts,
current is milliamps. enabled reports the firmware's EN request.

A standard serial terminal at 115200, 8N1, no flow control can view the
raw JSON. The baud setting is accepted for compatibility. Native USB CDC
does not use a UART bit rate.

The viewer automatically retries the same port after disconnection.
If Windows assigns a different port, rerun with that port. Closing the
viewer or unplugging USB does not issue a converter shutdown command.
Use the encoder button to disable the output. This stream only reports
telemetry and does not accept voltage or enable commands from the PC.

For the first USB test, power the control board alone. Use a stable USB
connection, since the previously observed connector fault can interrupt
both power and data. USB enumeration and streaming still need verification
on the physical board.
