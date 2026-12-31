# Firmware bring-up

## ToF distance test

`tof_test/tof_test.ino` tests the Soldered 333064 VL53L1X breakout separately
from the display. It starts ranging automatically and polls for fresh readings
over I2C at a nominal 100 ms measurement interval. Application output uses
native USB CDC at 115200 baud and reports filtered states and completed times:

- Valid distance **greater than 600 mm**: `wheelie`.
- Before a wheelie, a valid distance **600 mm or less** prints `ground` once.
- During a wheelie, close objects lasting **at most 500 ms** do not end it.
  A valid reading above 600 mm cancels ground confirmation and keeps the original timer.
- Valid readings at or below 600 mm must persist for **more than 500 ms** to
  print `ground`, followed by `wheelie time: X.XXX s`. The completed duration
  is the elapsed time from wheelie start to confirmation, **minus 500 ms**.
- Print states only when they change. Each new wheelie starts a new timer.
- Invalid measurements produce no output and restart ground confirmation.
  I2C failures, restarts, and gaps longer than 250 ms also restart confirmation.
  They preserve the last ride state and cannot by themselves confirm a landing.

The 100 ms sample interval limits detection timing precision. Example output:

```text
ground
wheelie
ground
wheelie time: 2.100 s
```

The sketch silently retries initialization every two seconds after an I2C or
measurement timeout failure. Startup banners and numeric distance logs are removed.

Ranging starts on power-up without waiting for a USB connection or a serial
command. The temporary standby/resume diagnostic controls have been removed.
Connect USB and open the serial monitor at 115200 baud to see state changes.

| Breakout signal | ESP32 GPIO |
| --- | --- |
| SDA | 1 |
| SCL | 0 |
| SHTDN / XSHUT | 3 |
| GPIO1 / INT | Unconnected (polling) |

Use the board's regulated 3.3 V rail and common GND. GPIO1 on the ESP32 is
the SDA connection; GPIO1 printed on the sensor is its unused interrupt output.
The display stays deselected on GPIO10. The sketch uses a 50 ms measurement
budget in long distance mode and a conservative 100 kHz I2C clock.

Install **VL53L1X by Pololu, version 1.3.1** once, then run the existing helper:

```sh
arduino-cli lib install 'VL53L1X@1.3.1'
./flash.sh /dev/ttyACM0
```

The helper defaults to `tof_test`; it compiles, uploads, and opens the serial monitor. It can also use
`arduino-cli` from PATH or the path in `ARDUINO_CLI`. For the Arduino IDE,
open `tof_test/tof_test.ino`, select ESP32C3 Dev Module, enable USB CDC On Boot,
install the same library, upload, and open Serial Monitor at 115200 baud.
Move a flat target from about 300 mm to about 800 mm in front of the uncovered
sensor and back to verify `ground`, `wheelie`, then hold it close for more than
500 ms to see `ground` and the completed wheelie time. Flashing this test replaces the
display test on the MCU; it does not refresh the display.

Reference: [Pololu VL53L1X Arduino library](https://github.com/pololu/vl53l1x-arduino).

Build validation (December 11, 2026): the wheelie/ground detection sketch
compiled successfully with ESP32 core 3.3.12, native USB CDC enabled, and
Pololu VL53L1X 1.3.1. Upload and live ranging have not been verified in this
execution environment.

Run timing/filter regression checks without hardware:

```sh
g++ -std=c++11 -Wall -Wextra -Werror firmware/tests/wheelie_tracker_test.cpp -o /tmp/ese323-wheelie-test
/tmp/ese323-wheelie-test
```

### Upload disconnects while starting the stub

If pySerial reports readiness but returns no data, close all Arduino serial
monitors and other terminal sessions using the port. Re-enter download mode
(hold SW3/BOOT, press and release SW2/reset, release BOOT), then check the
current port using `arduino-cli board list`. The helper checks for a missing
port or an existing owner before starting the upload; it never kills a process.

If it still fails at `Running stub flasher`, try the ROM loader:

```sh
FLASH_NO_STUB=1 ./flash.sh /dev/ttyACM0 tof_test
```

This skips the RAM stub and requests 115200 baud. For native USB, changing
baud does not change the physical USB link speed. Recovery mode is a
diagnostic alternative, not a confirmed fix for a physical disconnect.
If the failure started after attaching the sensor, power off, disconnect the
sensor, and retry uploading to isolate its wiring or supply load. Also check
the USB cable and stable 3.3 V power. Reset with BOOT released after upload.

Reference: [Espressif upload troubleshooting](https://docs.espressif.com/projects/esptool/en/latest/esp32c3/troubleshooting.html).

## Display bring-up

Target: custom ESP32-C3 board, Orient Display AES128296A00-2.9ENRS,
128 x 296 monochrome e-paper, SSD1680 controller, four-wire SPI.

## Arduino CLI

With the core and libraries already installed, run the simple helper from the
project root:

```sh
./flash.sh /dev/ttyACM0 display_test
```

It compiles `display_test`, pauses for the BOOT/reset sequence, uploads, pauses
for reset, and opens the serial monitor. Replace the port with the one shown by
`arduino-cli board list`. To run the USB-only test instead:

```sh
./flash.sh /dev/ttyACM0 usb_test
```

Keep the existing power checks above in place. The helper does not install
dependencies or send the display test command automatically.

```sh
arduino-cli core update-index --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core install esp32:esp32 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
```

Install libraries and compile with native USB CDC enabled:

```sh
arduino-cli lib install "GxEPD2" "Adafruit GFX Library"
arduino-cli compile --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc firmware/display_test
```

After verifying the power path described above, connect USB. Hold SW3/BOOT,
press and release SW2/reset, then release BOOT. Find the port:

```sh
arduino-cli board list
```

Replace `/dev/ttyACM0` below with the actual listed port:

```sh
arduino-cli upload --port /dev/ttyACM0 --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc firmware/display_test
arduino-cli monitor --port /dev/ttyACM0 --config baudrate=115200
```

After upload, release BOOT and press/release SW2/reset. The port may change;
run `board list` again if necessary. Send `p` to check communication first.
Only send `t` after powering off to connect the display and restoring verified
power. Close the serial monitor before another upload.

### Silent USB monitor

First try opening the actual port with explicit line states:

```sh
arduino-cli monitor --port /dev/ttyACM0 --config baudrate=115200,dtr=on,rts=off
```

If no response, the separate `firmware/usb_test` sketch isolates MCU boot and
native USB without display dependencies. Compile and upload it using the same
FQBN and actual port, then reset with BOOT released. It prints uptime every
second and responds to `p` with `pong`. It replaces the display sketch in flash;
upload the display sketch again after USB communication works. Check VCC with
reset released and supply current limiting if no heartbeat appears. This sketch
has not been compiled or hardware-tested in this workspace either.

## Arduino IDE

1. Install **esp32 by Espressif Systems** through Boards Manager.
2. Select **ESP32C3 Dev Module** and a 4 MB flash size for the WROOM-02-N4.
3. Enable **USB CDC On Boot**. Where a USB Mode option exists, select the
   hardware CDC/JTAG mode. Menu availability depends on the core version.
4. Install **GxEPD2** and **Adafruit GFX Library** through Library Manager,
   including their offered dependencies.
5. Open `display_test/display_test.ino`.
6. After verifying the power path above, connect a USB data cable and select
   the board's serial port.
7. For initial download mode: hold **SW3 / BOOT** (GPIO9), press and release
   **SW2 / ESP32 reset**, then release BOOT and upload. Use the schematic labels
   to identify buttons; **SW1 is regulator shutdown**, not ESP32 reset.
8. After upload, press and release ESP32 reset with BOOT released. Re-select
   the serial port if it changes. Open Serial Monitor at 115200 baud and send
   `p`. The sketch responds with uptime and BUSY state without initializing
   the display. It also prints `Display sketch running` with increasing uptime
   every two seconds while idle, so no input is required to check execution.
9. Power off before inserting the display ribbon. Verify connector contact
   orientation and pin 1, restore verified power, then send `t` for one test.
   Expect a border, text, and alternating black/outlined blocks in landscape.
   Watch supply current and VCC during refresh. The display then enters sleep;
   the ESP32 remains running to accept serial commands.

If it fails, record the serial log, supply voltage/current, VCC during refresh,
and BUSY state. Avoid repeated refreshes or trying arbitrary panel profiles.

### Reset diagnostic

Send `r` to pulse display RES# and sample BUSY for one second, then send SSD1680
software reset (`0x12`) and sample BUSY again. If BUSY stays high after hardware
reset, software reset is skipped. This does not initialize a refresh waveform or
request an image update. The report gives high/low sample counts and transitions;
it can miss short pulses and does not confirm SPI acknowledgment or panel health.
All-low results require checking BS1, ribbon contact, BUSY continuity, and actual
SPI/reset waveforms. A scope or logic analyzer is needed to verify pulse timing.

### Signal voltage check

The `l` and `h` commands hold SCL (connector pin 13 / GPIO4), SDA (pin 14 /
GPIO5), and D/C# (pin 11 / GPIO21) LOW or HIGH for multimeter measurements.
CS# (pin 12 / GPIO10) and RES# (pin 10 / GPIO7) remain HIGH. These commands
stop SPI and do not request an image update. Send `r` or `t` to reinitialize
SPI before communicating with the display again. HIGH should be approximately
3.3 V and LOW approximately 0 V, measured relative to confirmed GND at
accessible pads. Check both states at the display connector to establish that
MCU output changes reach the panel; continuity alone does not establish this.

## References

- [Orient product page](https://orientdisplay.com/products/2-9-e-paper-128x296-all-viewing-angle-spi-interface/)
- [Panel datasheet, revision 3.1](https://datasheet.lcsc.com/datasheet/pdf/66f1b26ea7ebe7987dcfb218ad90d509.pdf?productCode=C20468461)
- [Candidate GxEPD2 driver](https://github.com/ZinggJM/GxEPD2/blob/master/src/epd/GxEPD2_290_T94.h)
- [ESP32-C3 module datasheet](https://documentation.espressif.com/esp32-c3-wroom-02_datasheet_en.pdf)
