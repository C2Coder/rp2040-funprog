// RVSWDIO / RVSWD bit-bang PHY for the RP2040.
//
// Ported from bitbang_rvswdio_esp32s2.h in
// https://github.com/cnlohr/esp32s2-cookbook/tree/master/ch32v003programmer
// Copyright (c) 2022 CNLohr, MIT License (see LICENSE).
// Changes: ESP32-S2 GPIO registers replaced by RP2040 SIO, delays given in ns.
#ifndef BITBANG_RVSWDIO_RP2040_H
#define BITBANG_RVSWDIO_RP2040_H

#include "hardware/structs/sio.h"

// PrecDelay() loop is 3 cycles per iteration (subs + taken bne) on Cortex-M0+.
#define NS_TO_LOOPS(ns) ( ((ns) * SYS_CLOCK_MHZ / 3000) > 0 ? ((ns) * SYS_CLOCK_MHZ / 3000) : 1 )

// SWIO: '1' is a short low pulse, '0' is a long one.
// Variables so they can be tuned at runtime with minichlink -X t<T1>:<T2>:<T3>:<T4> (ns).
static int SWDIO_T1 = NS_TO_LOOPS( 100 );
static int SWDIO_T2 = NS_TO_LOOPS( 200 );
static int SWDIO_T3 = NS_TO_LOOPS( 400 );
static int SWDIO_T4 = NS_TO_LOOPS( 800 );
// RVSWD half clock periods.
#define SWD_T1 NS_TO_LOOPS( 200 )
#define SWD_T2 NS_TO_LOOPS( 350 ) // Used for CH591/2 and CH571/3
#define SWD_T3 NS_TO_LOOPS( 730 ) // Used for init and for CH32V103
#define SWD_T4 NS_TO_LOOPS( 250 ) // Start and stop pulse

#define DisableISR() __asm volatile( "cpsid i" ::: "memory" )
#define EnableISR()  __asm volatile( "cpsie i" ::: "memory" )

#define OUT_SET(m) ( sio_hw->gpio_set = (m) )
#define OUT_CLR(m) ( sio_hw->gpio_clr = (m) )
#define OE_SET(m)  ( sio_hw->gpio_oe_set = (m) )
#define OE_CLR(m)  ( sio_hw->gpio_oe_clr = (m) )
#define GPIO_IN    ( sio_hw->gpio_in )

static inline void PrecDelay( int delay )
{
	__asm volatile(
		".syntax unified\n"
		"1: subs %[delay], %[delay], #1\n"
		"   bne 1b\n" : [delay]"+l"(delay) :: "cc" );
}

// All three bit functions assume the bus is driven high when they are called.
static inline void Send1BitSWIO( struct SWIOState * state )
{
	OUT_CLR( state->pinmaskD );
	PrecDelay( SWDIO_T2 );
	OUT_SET( state->pinmaskD );
	PrecDelay( SWDIO_T2 );
}

static inline void Send0BitSWIO( struct SWIOState * state )
{
	OUT_CLR( state->pinmaskD );
	PrecDelay( SWDIO_T4 );
	OUT_SET( state->pinmaskD );
	PrecDelay( SWDIO_T2 );
}

// returns 0 if 0, 1 if 1, 2 on timeout.
static inline int ReadBitSWIO( struct SWIOState * state )
{
	uint32_t pinmaskD = state->pinmaskD;
	int timeout = 0;
	uint32_t ret = 0;

	// Drive low briefly, release, see if the target holds it low.
	OUT_CLR( pinmaskD );
	PrecDelay( SWDIO_T2 );
	OE_CLR( pinmaskD );
	OUT_SET( pinmaskD );
#ifdef R_GLITCH_HIGH
	PrecDelay( SWDIO_T1 );
	OE_SET( pinmaskD );
	OE_CLR( pinmaskD );
	PrecDelay( SWDIO_T1 );
#else
	PrecDelay( SWDIO_T3 );
#endif
	ret = GPIO_IN;

#ifdef R_GLITCH_HIGH
	if( !(ret & pinmaskD) )
	{
		// Wait if still low.
		PrecDelay( SWDIO_T3 );
		OE_SET( pinmaskD );
		OE_CLR( pinmaskD );
	}
#endif
	for( timeout = 0; timeout < MAX_IN_TIMEOUT; timeout++ )
	{
		if( GPIO_IN & pinmaskD )
		{
			OE_SET( pinmaskD );
			PrecDelay( SWDIO_T1 );
			return !!(ret & pinmaskD);
		}
	}

	// Force high anyway so, though hazarded, we can still move along.
	OE_SET( pinmaskD );
	return 2;
}

static inline void SendBitRVSWD( struct SWIOState * state, int val )
{
	int t1coeff = state->t1coeff;
	uint32_t pinmaskC = state->pinmaskC;
	uint32_t pinmaskD = state->pinmaskD;
	// Assume SWD is in indeterminate state, SWC is HIGH.
	OUT_CLR( pinmaskC );
	if( val )
		OUT_SET( pinmaskD );
	else
		OUT_CLR( pinmaskD );
	OE_SET( pinmaskD );
	PrecDelay( t1coeff );
	OUT_SET( pinmaskC );
	PrecDelay( t1coeff );
}

static inline int ReadBitRVSWD( struct SWIOState * state )
{
	int t1coeff = state->t1coeff;
	uint32_t pinmaskC = state->pinmaskC;
	uint32_t pinmaskD = state->pinmaskD;

	OE_CLR( pinmaskD );
	OUT_CLR( pinmaskC );
	OUT_SET( pinmaskD );
	PrecDelay( t1coeff );
	int r = !!(GPIO_IN & pinmaskD);
	OUT_SET( pinmaskC );
	PrecDelay( t1coeff );
	return r;
}

static void SWDStop( struct SWIOState * state )
{
	uint32_t pinmaskC = state->pinmaskC;
	uint32_t pinmaskD = state->pinmaskD;

	OUT_CLR( pinmaskC );
	PrecDelay( SWD_T4 );
	OUT_CLR( pinmaskD );
	OE_SET( pinmaskD );
	PrecDelay( SWD_T4 );
	OUT_SET( pinmaskC );
	PrecDelay( SWD_T4 );
	OUT_SET( pinmaskD );

	busy_wait_us_32( 2 ); // Sometimes 2 is too short.
	EnableISR();
}

static void RVFinishRegop( struct SWIOState * state )
{
	ReadBitRVSWD( state );
	ReadBitRVSWD( state );
	ReadBitRVSWD( state );
	SendBitRVSWD( state, 1 ); // 0 for register, 1 for value
	SendBitRVSWD( state, 0 );

	SWDStop( state );
}

#if defined(OLD_SWD_SUPPORT) && OLD_SWD_SUPPORT
static void SWDWakeUP( struct SWIOState * state )
{
	int t1coeff = state->t1coeff;
	uint32_t pinmaskC = state->pinmaskC;

	DisableISR();
	PrecDelay( SWD_T4 );
	for( int i = 0; i < 100; i++ )
	{
		OUT_CLR( pinmaskC );
		PrecDelay( t1coeff );
		OUT_SET( pinmaskC );
		PrecDelay( t1coeff );
	}

	SWDStop( state );
}

static void SWDLongOP( struct SWIOState * state, uint8_t reg, uint32_t * value, uint8_t op )
{
	uint32_t mask;
	// Start
	OUT_CLR( state->pinmaskD );
	PrecDelay( SWD_T4 );

	for( mask = 1<<6; mask; mask >>= 1 )
		SendBitRVSWD( state, !!(reg & mask) );
	for( mask = 1u<<31; mask; mask >>= 1 )
		SendBitRVSWD( state, !!(*value & mask) );

	SendBitRVSWD( state, op&2 );
	SendBitRVSWD( state, op&1 );
	ReadBitRVSWD( state ); // Parity is always 0

	for( int i = 0; i < 7; i++ )
		ReadBitRVSWD( state );

	uint32_t rval = 0;
	for( int i = 0; i < 32; i++ )
	{
		rval <<= 1;
		if( ReadBitRVSWD( state ) == 1 ) rval |= 1;
	}

	ReadBitRVSWD( state );
	ReadBitRVSWD( state );

	if( op == 2 ) ReadBitRVSWD( state );
	else SendBitRVSWD( state, 1 );

	SWDStop( state );

	if( op == 1 ) memcpy( value, &rval, 4 );
}
#endif

static void MCFWriteReg32( struct SWIOState * state, uint8_t command, uint32_t value )
{
	uint32_t pinmaskD = state->pinmaskD;
	uint32_t pinmaskC = state->pinmaskC;

	OUT_SET( pinmaskC );
	OE_SET( pinmaskC );
	OUT_SET( pinmaskD );
	OE_SET( pinmaskD );

	if( state->opmode == 1 )
	{
		DisableISR();
		Send1BitSWIO( state );
		uint32_t mask;
		for( mask = 1<<6; mask; mask >>= 1 )
		{
			if( command & mask ) Send1BitSWIO( state );
			else Send0BitSWIO( state );
		}
		Send1BitSWIO( state );
		for( mask = 1u<<31; mask; mask >>= 1 )
		{
			if( value & mask ) Send1BitSWIO( state );
			else Send0BitSWIO( state );
		}
		EnableISR();
		busy_wait_us_32( 8 ); // Sometimes 2 is too short.
	}
	else if( state->opmode == 2 )
	{
		DisableISR();
		uint32_t mask;
		OUT_CLR( pinmaskD );
		PrecDelay( SWD_T4 );
		int parity = 1;
		for( mask = 1<<6; mask; mask >>= 1 )
		{
			int v = !!(command & mask);
			parity ^= v;
			SendBitRVSWD( state, v );
		}
		SendBitRVSWD( state, 1 ); // Write = Set high
		SendBitRVSWD( state, parity );
		ReadBitRVSWD( state );
		ReadBitRVSWD( state );
		ReadBitRVSWD( state );
		SendBitRVSWD( state, 0 ); // 0 for register, 1 for value.
		SendBitRVSWD( state, 0 );

		parity = 0;
		for( mask = 1u<<31; mask; mask >>= 1 )
		{
			int v = !!(value & mask);
			parity ^= v;
			SendBitRVSWD( state, v );
		}
		SendBitRVSWD( state, parity );

		RVFinishRegop( state );
	}
#if defined(OLD_SWD_SUPPORT) && OLD_SWD_SUPPORT
	else if( state->opmode == 3 )
	{
		uint32_t data = value;
		SWDLongOP( state, command, &data, 2 );
	}
#endif
}

// returns 0 if no error, otherwise error.
static int MCFReadReg32( struct SWIOState * state, uint8_t command, uint32_t * value )
{
	uint32_t pinmaskD = state->pinmaskD;
	uint32_t pinmaskC = state->pinmaskC;

	OUT_SET( pinmaskC );
	OE_SET( pinmaskC );
	OUT_SET( pinmaskD );
	OE_SET( pinmaskD );

	if( state->opmode == 1 )
	{
		DisableISR();
		Send1BitSWIO( state );
		uint32_t mask;
		for( mask = 1<<6; mask; mask >>= 1 )
		{
			if( command & mask ) Send1BitSWIO( state );
			else Send0BitSWIO( state );
		}
		Send0BitSWIO( state );
		uint32_t rval = 0;
		for( int i = 0; i < 32; i++ )
		{
			rval <<= 1;
			int r = ReadBitSWIO( state );
			if( r == 1 )
				rval |= 1;
			if( r == 2 )
			{
				EnableISR();
				return -21;
			}
		}
		*value = rval;
		EnableISR();
		busy_wait_us_32( 8 ); // Sometimes 2 is too short.
	}
	else if( state->opmode == 2 )
	{
		DisableISR();
		uint32_t mask;
		OUT_CLR( pinmaskD );
		PrecDelay( SWD_T4 );
		int parity = 0;
		for( mask = 1<<6; mask; mask >>= 1 )
		{
			int v = !!(command & mask);
			parity ^= v;
			SendBitRVSWD( state, v );
		}
		SendBitRVSWD( state, 0 ); // Read = Set low
		SendBitRVSWD( state, parity );
		ReadBitRVSWD( state );
		ReadBitRVSWD( state );
		ReadBitRVSWD( state );
		SendBitRVSWD( state, 0 ); // 0 for register, 1 for value
		SendBitRVSWD( state, 0 );

		uint32_t rval = 0;
		parity = 0;
		for( int i = 0; i < 32; i++ )
		{
			rval <<= 1;
			if( ReadBitRVSWD( state ) == 1 )
			{
				rval |= 1;
				parity ^= 1;
			}
		}
		*value = rval;

		if( ReadBitRVSWD( state ) != parity )
		{
			RVFinishRegop( state );
			return -23;
		}

		RVFinishRegop( state );
	}
#if defined(OLD_SWD_SUPPORT) && OLD_SWD_SUPPORT
	else if( state->opmode == 3 )
	{
		uint32_t reply = 0;
		SWDLongOP( state, command, &reply, 1 );
		*value = reply;
	}
#endif
	else
	{
		return -2;
	}
	return 0;
}

static inline void ConfigureIOForRVSWIO( struct SWIOState * state )
{
}

static inline void ConfigureIOForRVSWD( struct SWIOState * state )
{
	OUT_SET( state->pinmaskC );
	OE_SET( state->pinmaskC );
}

static void SetProtocolSpeed( struct SWIOState * state, enum ProtocolSpeed speed )
{
	switch( speed )
	{
	case PROTOCOL_SPEED_DEFAULT: state->t1coeff = SWD_T1; break;
	case PROTOCOL_SPEED_MEDIUM:  state->t1coeff = SWD_T2; break;
	case PROTOCOL_SPEED_LOW:     state->t1coeff = SWD_T3; break;
	}
	state->protocol_speed = speed;
}

#endif
