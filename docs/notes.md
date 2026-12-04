# Implementation notes

- Platform files the funprog core expects: `src/funprog_config.h`,
  `src/funprog_port.h`, `src/bitbang_rvswdio_rp2040.h`. Included in the order
  given in `ch32fun/minichlink/funprog/README.md`.
- The binary is linked `copy_to_ram`, so bit-bang timing does not depend on XIP cache.
- `PrecDelay()` is a 3 cycle loop. Delays are given in ns and converted with
  `SYS_CLOCK_MHZ` (125 MHz). Values match the ESP32-S2 port: SWIO '1' ~200 ns low,
  '0' ~800 ns low.
- `R_GLITCH_HIGH` is on: after releasing SWIO in a read the line is driven high for
  one cycle, so the weak internal pull-up is enough.
- USB: feature reports 0xaa (8), 0xab (64), 0xac (128), 0xad (79), 0xae (264 bytes).
  SET_REPORT stores the command, the main loop runs `HandleCommandBuffer()`,
  GET_REPORT returns 0xff in the first byte until the reply is ready, then the
  reply length followed by the data (the first byte replaces the report ID).
- `PROGRAMMER_TYPE` is 0 (unknown) as minichlink has no RP2040 type yet, so it
  prints "Found Unknown programmer". That is fine.
