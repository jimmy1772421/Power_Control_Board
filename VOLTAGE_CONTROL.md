# LM5177 bench voltage control

This build assumes a **40 V standalone feedback setting** and a working
Vout sense lead. The knob on the control PCB is an encoder. Leave the
converter's mechanical trimmer fixed after calibration. Turning the encoder
changes SET by 1 V per detent from 5 through 40 V. The existing Vout field
shows the measured voltage. Iout requires a connected and calibrated IMONOUT.

* Boot starts at 5 V, OFF. Turning while off only changes the preset.
* Release the knob first, then hold for one second to enable. The converter
  starts with a 5 V command for 100 ms and ramps its command at 10 V/s.
* On a downward adjustment, FALL allows the measured output to discharge.
  Actual Vout can remain above SET until the output capacitors discharge.
  The previous command plus 1.5 V is the initial upper limit, which tightens
  as measured Vout falls. A rise beyond that limit still trips OUT ERR.
  Falling within 0.5 V of the command ends this interval. Failure to settle
  within 60 seconds trips DRAIN ERR. The firmware does not actively discharge
  the capacitors or change the LM5177 operating mode.
* Press once to disable. After a fault, press to acknowledge, release, and
  hold again to restart. OFF requests shutdown. Measure Vout before touching
  wiring because the output capacitors can retain charge.

## Before connecting a load

1. Fix the intermittent power connection. With the power stage disconnected,
   verify the knob direction, OLED and OFF state. PB13 should be low and
   PA5 should be near 0.275 V. A grounded encoder common is assumed.
2. Verify the **hardware** feedback setting independently with an appropriate
   meter, current-limited supply and no sensitive load. Do not use 40 V unless
   the complete output circuit and test equipment are rated for it.
   A missing ATRK lead can allow the full hardware voltage immediately.
3. With both boards unpowered and discharged, verify the connections by
   signal name end to end. P1 uses 8 PGND, 7 VIN, 1 VOUT sense, 3 EN and
   2 SS/ATRK. Fit SB_ATRK only. Leave SB_DTRK open. No firmware interlock
   depends on nFLT or IMONOUT. PB13 drives EN through Q3/Q2, never directly.
4. With no sensitive load, check that EN stays low during reset and OFF.
   Start with SET 5 V. Verify Vout independently, including startup transients
   on a scope, before testing 6 V and returning to 5 V. Use a suitably rated
   discharge load if the output holds its charge. Check EN goes low on stop.
   Disconnect power if the voltage jumps, the display resets or EN fails.

## Assumptions and limits

DAC1 channel 2 on PA5 drives 10 kΩ into two parallel 10 kΩ resistors.
With the LM5177 nominal 10 µA soft-start source, ATRK is approximately
(PA5 + 0.100 V)/3. At a 40 V hardware setting, each volt requested adds
75 mV on PA5. Verify near 0.350 V at 6 V and 1.400 V at 20 V.
Actual tracking depends on the pot, resistor tolerances, DAC and SS current.
This is feedforward with supervision. It does not replace hardware protection.
See TI LM5177 datasheet sections 7.3.9 and 7.3.11. Driving SS during startup
changes soft start. Verify the MODE configuration and startup behavior on the
actual board before use under load.

The bench input window is 11–31 V. Starting requires Vout at or below 1 V.
VIN ERR indicates an arm/supply check failed. ADC ERR indicates invalid or
stale readings during operation. OUT ERR includes residual output at start,
overshoot above the applicable voltage ceiling, missing feedback after startup,
or persistent undershoot. OLED ERR indicates lost display communication.
The checks depend on MCU power, SysTick, intact wiring and ADC accuracy.
They cannot prevent a fast overvoltage, a disconnected EN wire, or a reset
caused by a loose supply. There is no firmware current limit.

Run the host test from the repository root using the command in
tests/control_test.c. Use the existing STM32 CMake toolchain for firmware.
