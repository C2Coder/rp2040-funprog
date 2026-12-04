// Platform glue for funprog on the RP2040.
// Based on ch32fun/minichlink/funprog/funprog_port_example.h and the ESP32-S2
// port in cnlohr/esp32s2-cookbook (both MIT, CNLohr et al.)
#ifndef FUNPROG_PORT_H
#define FUNPROG_PORT_H

#include <stdint.h>
#include <string.h>
#include "pico/stdlib.h"
#include "hardware/structs/sio.h"

#define FUN_PRINTF_DEBUG(format, args...)

#define STATUS_LED_ON
#define STATUS_LED_OFF

#if PIN_TARGET_POWER >= 0
#define TARGET_POWER(on) gpio_put( PIN_TARGET_POWER, on )
#else
#define TARGET_POWER(on)
#endif

// Set by POWER_OFF, so the idle probe does not drive a powered-down target.
extern bool target_power_off;

#define POWER_SETUP

// Power on: lines driven high.
#define POWER_ON do { target_power_off = false; TARGET_POWER( 1 ); \
                      sio_hw->gpio_set = state.pinmaskD | state.pinmaskC; \
                      sio_hw->gpio_oe_set = state.pinmaskD | state.pinmaskC; } while(0)

// Power off: with a power switch drive lines low so the target is not back
// powered, without one just release them.
#if PIN_TARGET_POWER >= 0
#define POWER_OFF do { target_power_off = true; sio_hw->gpio_clr = state.pinmaskD | state.pinmaskC; \
                       sio_hw->gpio_oe_set = state.pinmaskD | state.pinmaskC; \
                       TARGET_POWER( 0 ); } while(0)
#else
#define POWER_OFF do { target_power_off = true; sio_hw->gpio_oe_clr = state.pinmaskD | state.pinmaskC; \
                       sio_hw->gpio_set = state.pinmaskD | state.pinmaskC; } while(0)
#endif

#define DELAY_US(n) busy_wait_us_32(n)
#define DELAY_MS(n) busy_wait_us_32((n)*1000)

// Whole binary runs from RAM (copy_to_ram), nothing to do here.
#define IRAM

// VendorCommand() is in main.c, it needs the timing variables from the PHY.

#endif
