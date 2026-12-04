// RP2040 funprog - CH32 (WCH RISC-V) programmer for minichlink.
//
// Programmer logic and protocol are the platform independent funprog files
// from https://github.com/cnlohr/ch32fun/tree/master/minichlink/funprog (MIT).
// Structure follows the ESP32-S2 programmer from
// https://github.com/cnlohr/esp32s2-cookbook/tree/master/ch32v003programmer (MIT).
#include <string.h>
#include <stdlib.h>
#include "pico/bootrom.h"
#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "tusb.h"
#include "pico/status_led.h"

#include "funprog_config.h"
#include "funprog_port.h"
#include "funprog_rvswdio.h"
#include "bitbang_rvswdio_rp2040.h"

// minichlink -X boot             - reboot into the USB bootloader
// minichlink -X t100:200:400:800  - set SWIO timings T1..T4 in ns
static void VendorCommand( const char * buffer, unsigned short len )
{
	char cmd[64];
	if( len >= sizeof(cmd) ) return;
	memcpy( cmd, buffer, len );
	cmd[len] = 0;

	if( strcmp( cmd, "boot" ) == 0 )
	{
		reset_usb_boot( 0, 0 );
	}
	else if( cmd[0] == 't' )
	{
		int t[4];
		char * p = cmd + 1;
		int n = 0;
		while( n < 4 && *p )
		{
			t[n++] = strtol( p, &p, 10 );
			if( *p == ':' ) p++;
		}
		if( n == 4 )
		{
			SWDIO_T1 = NS_TO_LOOPS( t[0] );
			SWDIO_T2 = NS_TO_LOOPS( t[1] );
			SWDIO_T3 = NS_TO_LOOPS( t[2] );
			SWDIO_T4 = NS_TO_LOOPS( t[3] );
		}
	}
}

#if CH5xx_SUPPORT
#include "funprog_ch5xx.h"
#endif
#include "funprog_logic.h"

static uint8_t cmdbuf[CFG_TUD_HID_EP_BUFSIZE];
static uint8_t retbuff[264];
static volatile int cmdlen;
static volatile bool cmd_pending;
static volatile bool retisready;
bool target_power_off;

// Status LED (WS2812 on the RP2040-Zero)
#define LED_LEVEL 0x18
#define COLOR_NO_TARGET PICO_COLORED_STATUS_LED_COLOR_FROM_RGB( LED_LEVEL, 0, 0 )
#define COLOR_TARGET    PICO_COLORED_STATUS_LED_COLOR_FROM_RGB( 0, LED_LEVEL, 0 )
#define COLOR_BUSY      PICO_COLORED_STATUS_LED_COLOR_FROM_RGB( 0, 0, LED_LEVEL )

#define PROBE_INTERVAL_US 500000
#define HOST_IDLE_US      1000000
#define BUSY_SHOW_US      200000

static void led_set( uint32_t color )
{
	static uint32_t current = 0xffffffff;
	if( color == current ) return;
	current = color;
	colored_status_led_set_state( false );
	colored_status_led_set_on_with_color( color );
}

// Checks if a target answers on SWIO, same as the first step of InitializeSWDSWIO().
// Uses its own state so a minichlink session is not disturbed.
static bool probe_target( void )
{
	struct SWIOState p;
	memset( &p, 0, sizeof( p ) );
	p.pinmaskD = state.pinmaskD;
	p.t1coeff = SWD_T1;
	p.opmode = 1;
	MCFWriteReg32( &p, DMSHDWCFGR, 0x5aa50000 | (1<<10) );
	MCFWriteReg32( &p, DMCFGR, 0x5aa50000 | (1<<10) );
	uint32_t value = 0;
	return MCFReadReg32( &p, DMCFGR, &value ) == 0 && ( value & 0xffff0000 ) == 0x5aa50000;
}

static bool is_funprog_report( uint8_t id )
{
	return id >= 0xaa && id <= 0xae;
}

// Host reads the reply. The first byte (where the report ID would be) holds the
// reply length, or 0xff if the reply is not ready yet, same as the other funprogs.
uint16_t tud_hid_get_report_cb( uint8_t instance, uint8_t report_id, hid_report_type_t report_type, uint8_t * buffer, uint16_t reqlen )
{
	if( !is_funprog_report( report_id ) ) return 0;
	uint8_t * out = buffer - 1;
	if( !retisready || cmd_pending )
	{
		out[0] = 0xff;
		return reqlen;
	}
	retisready = false;
	int len = retbuff[0];
	if( len > reqlen ) len = reqlen;
	memcpy( out, retbuff, len + 1 );
	return reqlen;
}

// Host sends a command buffer. It is processed in the main loop.
void tud_hid_set_report_cb( uint8_t instance, uint8_t report_id, hid_report_type_t report_type, uint8_t const * buffer, uint16_t bufsize )
{
	if( !is_funprog_report( report_id ) ) return;
	if( bufsize > sizeof(cmdbuf) - 1 ) bufsize = sizeof(cmdbuf) - 1;
	cmdbuf[0] = report_id;
	memcpy( cmdbuf + 1, buffer, bufsize );
	cmdlen = bufsize + 1;
	retisready = false;
	cmd_pending = true;
}

static void pin_setup( uint pin )
{
	gpio_init( pin );
	gpio_pull_up( pin );
	gpio_put( pin, 1 );
	gpio_set_dir( pin, GPIO_OUT );
}

int main( void )
{
	set_sys_clock_khz( SYS_CLOCK_MHZ * 1000, true );

	pin_setup( PIN_SWIO );
#if PIN_SWCLK >= 0
	pin_setup( PIN_SWCLK );
#endif
#if PIN_TARGET_POWER >= 0
	gpio_init( PIN_TARGET_POWER );
	gpio_set_dir( PIN_TARGET_POWER, GPIO_OUT );
	gpio_put( PIN_TARGET_POWER, 1 );
#endif

	memset( &state, 0, sizeof( state ) );
	state.pinmaskD = 1u << PIN_SWIO;
#if PIN_SWCLK >= 0
	state.pinmaskC = 1u << PIN_SWCLK;
#endif
	state.t1coeff = SWD_T1;

	status_led_init();
	tusb_init();

	uint32_t last_cmd = time_us_32() - HOST_IDLE_US;
	uint32_t last_probe = time_us_32() - PROBE_INTERVAL_US;
	bool target_found = false;

	while( 1 )
	{
		tud_task();
		uint32_t now = time_us_32();
		if( cmd_pending )
		{
			led_set( COLOR_BUSY );
			HandleCommandBuffer( cmdbuf, cmdlen, retbuff, sizeof( retbuff ) - 1 );
			cmd_pending = false;
			retisready = true;
			last_cmd = now;
		}

		if( now - last_cmd < BUSY_SHOW_US ) continue;

		if( now - last_cmd > HOST_IDLE_US && now - last_probe > PROBE_INTERVAL_US && !target_power_off )
		{
			target_found = probe_target();
			last_probe = now;
		}
		led_set( target_found ? COLOR_TARGET : COLOR_NO_TARGET );
	}
}
