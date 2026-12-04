// funprog options for the RP2040 port.
// Based on ch32fun/minichlink/funprog/funprog_config_example.h (MIT, CNLohr et al.)
#ifndef FUNPROG_CONFIG_H
#define FUNPROG_CONFIG_H

// Pins (GPIO numbers)
#define PIN_SWIO                 0   // SWIO / SWDIO - connect to the target's SWIO (PD1 on CH32V003)
#define PIN_SWCLK                -1  // SWCLK for 2-wire RVSWD targets (CH32V10x/V20x/V30x, CH5xx), -1 = single-wire only
#define PIN_TARGET_POWER         -1  // Optional GPIO that switches target power (high = on), -1 = none

#define SYS_CLOCK_MHZ            125

#define DEBUG_PRINT              0
#define OLD_SWD_SUPPORT          1 // Support for old chips: CH32V103, CH571/3, CH582/3

// CH5xx flashing commands need 264 byte reports, minichlink only uses 79 byte
// reports for this VID/PID, so leave the generic code path to minichlink.
#define CH5xx_SUPPORT            0
#define CH5xx_EEPROM             0
#define CH5xx_OPTIONS            0
#define CH5xx_UNLOCK             0

#define UPDI_SUPPORT             0
#define USB_HID_INTERFACE        1
#define USB_VENDOR_INTERFACE     0
#define WEBSOCKET_INTERFACE      0
#define WEB_INTERFACE            0
#define BLE_INTERFACE            0
#define SERIAL_INTERFACE         0
#define MCO_SUPPORT              0
#define MCO_FUNCTION             0

#define PROGRAMMER_TYPE_UNKNOWN  0
#define PROGRAMMER_TYPE_ESP32S2  1
#define PROGRAMMER_TYPE_CH32V003 2
#define PROGRAMMER_TYPE_CH570    3
#define PROGRAMMER_TYPE_ESP32    4
#define PROGRAMMER_TYPE_SWADGE   5

// No type is assigned to the RP2040 in minichlink yet.
#define PROGRAMMER_TYPE          PROGRAMMER_TYPE_UNKNOWN

#define HAS_SERIAL               (SERIAL_INTERFACE << 13)
#define HAS_MCO                  (MCO_SUPPORT << 12)
#define HAS_BLE                  (BLE_INTERFACE << 11)
#define HAS_WEB_UI               (WEB_INTERFACE << 10)
#define HAS_WEBSOCKET            (WEBSOCKET_INTERFACE << 9)
#define HAS_USB_VENDOR           (USB_VENDOR_INTERFACE << 8)
#define HAS_USB_HID              (USB_HID_INTERFACE << 7)
#define HAS_UPDI_SUPPORT         (UPDI_SUPPORT << 5)
#define HAS_CH5xx_UNLOCK         (CH5xx_UNLOCK << 3)
#define HAS_CH5xx_OPTIONS        (CH5xx_OPTIONS << 2)
#define HAS_CH5xx_EEPROM         (CH5xx_EEPROM << 1)
#define HAS_CH5xx_SUPPORT        (CH5xx_SUPPORT << 0)

#define CAPABILITIES (HAS_CH5xx_SUPPORT | \
                      HAS_CH5xx_EEPROM  | \
                      HAS_CH5xx_OPTIONS | \
                      HAS_CH5xx_UNLOCK  | \
                      HAS_UPDI_SUPPORT  | \
                      HAS_USB_HID)

#define MAX_IN_TIMEOUT           1000

// No external pull-up needed: after releasing SWIO the line is driven high for
// one CPU cycle so it does not have to rise through the weak internal pull-up.
#define R_GLITCH_HIGH

#endif
