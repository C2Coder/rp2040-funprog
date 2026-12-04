# rp2040-funprog

Firmware that turns a [Waveshare RP2040-Zero](https://www.waveshare.com/wiki/RP2040-Zero)
(or any RP2040 board) into a programmer for WCH CH32 RISC-V chips, used with
[minichlink](https://github.com/cnlohr/ch32fun/tree/master/minichlink) from ch32fun.

It is a port of the funprog programmer family to the RP2040:

- protocol and programmer logic: [ch32fun/minichlink/funprog](https://github.com/cnlohr/ch32fun/tree/master/minichlink/funprog)
  (`funprog_rvswdio.h`, `funprog_logic.h`), used unchanged as a git submodule
- bit-bang PHY ported from the ESP32-S2 programmer:
  [esp32s2-cookbook/ch32v003programmer](https://github.com/cnlohr/esp32s2-cookbook/tree/master/ch32v003programmer)
- HID report layout as in [rv003usb/rvswdio_programmer](https://github.com/cnlohr/rv003usb/tree/master/rvswdio_programmer)

## Wiring

| RP2040 | Target | Notes |
|---|---|---|
| GPIO0 | SWIO (PD1 on CH32V003) | single-wire targets (CH32V003, V00x, X035, ...) |
| GPIO1 | SWCLK | only for 2-wire RVSWD targets (CH32V10x/V20x/V30x), off by default - set `PIN_SWCLK` |
| 3V3 | VDD | |
| GND | GND | |

Single-wire only by default. No external pull-up is needed. A 10k pull-up from SWIO to 3V3 does not hurt.
Pins (SWCLK is off by default) and an optional target power switch pin are set in `src/funprog_config.h`.

## Status LED

While minichlink is idle the programmer checks for a target on SWIO every 0.5 s.

| Color | Meaning |
|---|---|
| red | no target answering |
| green | target found |
| blue | minichlink is talking to it |

## Flashing the firmware

Hold BOOT while plugging in the board, then copy `rp2040_funprog.uf2` to the
`RPI-RP2` drive. Prebuilt files are on the Releases page.

## Usage

The programmer shows up as a USB HID device (`1206:5d10`, the same IDs as the
rv003usb funprog), so minichlink finds it without arguments and no driver is needed:

```
minichlink -w firmware.bin flash -b
```

On Linux install `99-minichlink.rules` from ch32fun into `/etc/udev/rules.d/` to use it without root.

## Building

Needs the [Pico SDK](https://github.com/raspberrypi/pico-sdk) (tested with 2.2.0) and `arm-none-eabi-gcc`.

```
git clone --recursive https://github.com/c2coder/rp2040-funprog
cd rp2040-funprog
cmake -B build -DPICO_SDK_PATH=/path/to/pico-sdk
cmake --build build
```

For a board other than the RP2040-Zero add `-DPICO_BOARD=<board>`.

## Limitations

- CH5xx specific commands are disabled: minichlink uses 79 byte reports for this
  VID/PID and those commands need 264 bytes. minichlink falls back to its generic code.
- No UPDI, no clock output, no USB-UART bridge.

## License

MIT, see [LICENSE](LICENSE). Includes work by CNLohr (MIT).
ch32fun is a submodule under its own MIT license.
`pico_sdk_import.cmake` is from the Pico SDK, BSD-3-Clause, see
[LICENSES/BSD-3-Clause-pico-sdk.txt](LICENSES/BSD-3-Clause-pico-sdk.txt).

## Vendor commands

- `minichlink -X boot` - reboot into the USB bootloader (flash a new uf2 without pressing BOOT)
- `minichlink -X t100:200:400:800` - set SWIO timings T1..T4 in ns
