// RP2040 funprog - CH32 (WCH RISC-V) programmer for minichlink.
//
// Programmer logic and protocol are the platform independent funprog files
// from https://github.com/cnlohr/ch32fun/tree/master/minichlink/funprog (MIT).
// Structure follows the ESP32-S2 programmer from
// https://github.com/cnlohr/esp32s2-cookbook/tree/master/ch32v003programmer (MIT).
#include <string.h>
#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "tusb.h"

#include "funprog_config.h"
#include "funprog_port.h"
#include "funprog_rvswdio.h"
#include "bitbang_rvswdio_rp2040.h"
#if CH5xx_SUPPORT
#include "funprog_ch5xx.h"
#endif
#include "funprog_logic.h"

static uint8_t cmdbuf[CFG_TUD_HID_EP_BUFSIZE];
static uint8_t retbuff[264];
static volatile int cmdlen;
static volatile bool cmd_pending;
static volatile bool retisready;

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
	pin_setup( PIN_SWCLK );
#if PIN_TARGET_POWER >= 0
	gpio_init( PIN_TARGET_POWER );
	gpio_set_dir( PIN_TARGET_POWER, GPIO_OUT );
	gpio_put( PIN_TARGET_POWER, 1 );
#endif

	memset( &state, 0, sizeof( state ) );
	state.pinmaskD = 1u << PIN_SWIO;
	state.pinmaskC = 1u << PIN_SWCLK;
	state.t1coeff = SWD_T1;

	tusb_init();

	while( 1 )
	{
		tud_task();
		if( cmd_pending )
		{
			HandleCommandBuffer( cmdbuf, cmdlen, retbuff, sizeof( retbuff ) - 1 );
			cmd_pending = false;
			retisready = true;
		}
	}
}
