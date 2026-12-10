/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#include <Core/Input/SIRInputFrameState.h>
#include <Core/Input/SIRInputDeviceRegistry.h>
#include <Core/Platform/Shared/Diagnostics/SIRPlatformTime.h>
#include <stdio.h>

static bool sirFrameNegativeParameters( void ) noexcept
{
	SIRInputFrameState state;
	SIRInputDeviceRegistry registry;
	const SIRInputDeviceId hDevice = { 0, 1 };
	const SIRInputDeviceId hBadDevice = { SIR_INPUT_DEVICE_CAPACITY, 1 };
	const SIRInputTimestamp time = { 100, 120, InputClockGameinput, 1 };
	const SIRInputControlChange press = { InputButton, 7, 1 };
	if ( state.postDevice( hDevice, InputKeyboard, InputConnected, time ) || state.begin( 0 ) || !state.begin( 1 ) ||
	     state.begin( 2 ) || state.postDevice( hDevice, InputKeyboard, InputButton, time ) ||
	     state.postDevice( hBadDevice, InputKeyboard, InputConnected, time ) ) {
		return false;
	}
	if ( state.postPointer( hBadDevice, InputPointer, InputMotion, 0, 1, 2, time ) ||
	     state.postPointer( hDevice, InputKeyboard, InputMotion, 0, 1, 2, time ) ||
	     state.postPointer( hDevice, InputPointer, InputButton, 0, 1, 2, time ) ||
	     state.postChanges( hBadDevice, InputKeyboard, &press, 1, time ) ||
	     state.postChanges( hDevice, InputKeyboard, nullptr, 1, time ) ||
	     state.postChanges( hDevice, InputKeyboard, &press, SIR_INPUT_EVENT_CAPACITY + 1, time ) ) {
		return false;
	}
	const SIRInputControlChange invalidSingle[] = { { InputButton, SIR_INPUT_BUTTON_CAPACITY, 1 },
	                                                  { InputButton, 7, 2 },
	                                                  { InputAxis, SIR_INPUT_AXIS_CAPACITY, 0 },
	                                                  { InputAxis, SIR_INPUT_AXIS_LX, -32768 },
	                                                  { InputAxis, SIR_INPUT_AXIS_LX, 32768 },
	                                                  { InputAxis, SIR_INPUT_AXIS_LT, -1 },
	                                                  { InputMotion, 0, 1 } };
	for ( uint32_t i = 0; i < sizeof( invalidSingle ) / sizeof( invalidSingle[0] ); ++i ) {
		if ( state.postChanges( hDevice, InputKeyboard, &invalidSingle[i], 1, time ) ) {
			return false;
		}
	}
	const SIRInputControlChange invalidBatches[][2] = { { press, { InputButton, SIR_INPUT_BUTTON_CAPACITY, 1 } },
	                                                      { press, { InputButton, 8, 2 } },
	                                                      { press, { InputAxis, SIR_INPUT_AXIS_LT, -1 } },
	                                                      { press, { InputAxis, SIR_INPUT_AXIS_CAPACITY, 1 } },
	                                                      { press, { InputWheel, 0, 1 } } };
	for ( uint32_t i = 0; i < sizeof( invalidBatches ) / sizeof( invalidBatches[0] ); ++i ) {
		if ( state.postChanges( hDevice, InputKeyboard, invalidBatches[i], 2, time ) ) {
			return false;
		}
	}
	const SIRInputControlChange changes[] = {
	    { InputButton, 7, 1 }, { InputButton, 7, 0 }, { InputAxis, SIR_INPUT_AXIS_LX, 100 } };
	if ( !state.postDevice( hDevice, InputKeyboard, InputResync, time ) ||
	     !state.postChanges( hDevice, InputKeyboard, changes, 3, time ) ||
	     !state.postPointer( hDevice, InputPointer, InputMotion, 0, 2, -3, time ) || !state.publish( registry ) ) {
		return false;
	}
	const SIRInputFrame *pFrame = state.frame();
	if ( pFrame == nullptr || pFrame->nCount != 5 || pFrame->nResyncCount != 1 ||
	     pFrame->events[0].nTimestampFlags != SIR_INPUT_TIMESTAMP_NATIVE || pFrame->events[0].nTimestampNs != 100 ||
	     pFrame->state[hDevice.nSlot].nMotionX != 2 || pFrame->state[hDevice.nSlot].nMotionY != -3 ||
	     pFrame->state[hDevice.nSlot].nHeld[0] != 0 || pFrame->state[hDevice.nSlot].nAxes[SIR_INPUT_AXIS_LX] != 100 ) {
		return false;
	}
	if ( !state.begin( 2 ) || state.recover( registry ) || !state.publish( registry ) || state.frame()->nCount != 0 ||
	     state.frame()->state[hDevice.nSlot].nMotionX != 0 ) {
		return false;
	}
	return pFrame->nCount == 5 && pFrame->nTick == 1 && state.lastPublishedTick() == 2;
}

static bool sirFrameNegativeOverflow( void ) noexcept
{
	SIRInputFrameState state;
	SIRInputDeviceRegistry registry;
	const SIRInputDeviceId hDevice = { 0, 1 };
	const SIRInputTimestamp time = { 1234, 1234, InputClockEngineMonotonic, 0 };
	if ( !state.begin( 1 ) ) {
		return false;
	}
	for ( uint32_t i = 0; i < SIR_INPUT_EVENT_CAPACITY; ++i ) {
		const SIRInputControlChange change = { InputButton, 42, ( i & 1 ) == 0 ? 1 : 0 };
		if ( !state.postChanges( hDevice, InputController, &change, 1, time ) ) {
			return false;
		}
	}
	if ( state.canPost( 1 ) || !state.canPost( 0 ) || state.postDevice( hDevice, InputController, InputConnected, time ) ||
	     !state.overflowed() || state.publish( registry ) ||
	     state.postPointer( hDevice, InputPointer, InputWheel, 0, 120, 0, time ) ||
	     state.postChanges( hDevice, InputController, nullptr, 0, time ) || !state.recover( registry ) || state.overflowed() ||
	     !state.publish( registry ) ) {
		return false;
	}
	return state.frame()->nCount == 0 && state.frame()->nResyncCount == 0;
}

static bool sirFrameNegativeFullAxisAndPointer( void ) noexcept
{
	SIRInputFrameState state;
	SIRInputDeviceRegistry registry;
	const SIRInputDeviceId hDevice = { 0, 1 };
	const SIRInputTimestamp time = { 100, 101, InputClockEngineMonotonic, 0 };
	for ( uint32_t nTick = 1; nTick <= 2; ++nTick ) {
		if ( !state.begin( nTick ) ) {
			return false;
		}
		for ( uint32_t i = 0; i < SIR_INPUT_EVENT_CAPACITY; ++i ) {
			const SIRInputControlChange change = { InputButton, 4, ( i & 1 ) == 0 ? 1 : 0 };
			if ( !state.postChanges( hDevice, InputController, &change, 1, time ) ) {
				return false;
			}
		}
		if ( nTick == 1 ) {
			const SIRInputControlChange axis = { InputAxis, SIR_INPUT_AXIS_LX, 1200 };
			if ( state.postChanges( hDevice, InputController, &axis, 1, time ) || !state.overflowed() ) {
				return false;
			}
		} else if ( state.postPointer( hDevice, InputPointer, InputWheel, 0, 120, 0, time ) || !state.overflowed() ) {
			return false;
		}
		if ( !state.recover( registry ) || !state.publish( registry ) || state.frame()->nCount != 0 ) {
			return false;
		}
	}
	return state.lastPublishedTick() == 2;
}

static bool sirFrameReceiptAgeOrdering( void ) noexcept
{
	SIRInputFrameState state;
	SIRInputDeviceRegistry registry;
	const uint64_t nNow = SIRPlatformTime::getMonotonicNanoseconds();
	if ( nNow < UINT64_C( 4000000 ) || !state.begin( 1 ) ) {
		return false;
	}
	state.setTimingMetricsEnabled( true );
	const SIRInputTimestamp szTimes[] = {
	    { nNow - UINT64_C( 1000000 ), nNow - UINT64_C( 1000000 ), InputClockEngineMonotonic, 0 },
	    { nNow - UINT64_C( 4000000 ), nNow - UINT64_C( 4000000 ), InputClockEngineMonotonic, 0 },
	    { nNow - UINT64_C( 2000000 ), nNow - UINT64_C( 2000000 ), InputClockEngineMonotonic, 0 } };
	const SIRInputDeviceId hDevice = { 0, 1 };
	for ( uint32_t i = 0; i < 3; ++i ) {
		if ( !state.postPointer( hDevice, InputPointer, InputMotion, 0, 1, 0, szTimes[i] ) ) {
			return false;
		}
	}
	if ( !state.publish( registry ) ) {
		return false;
	}
	const SIRInputFrame *pFrame = state.frame();
	if ( pFrame == nullptr || pFrame->nCount != 3 || pFrame->nCutoffNs < nNow ) {
		return false;
	}
	if ( pFrame->nOldestReceiptAgeNs != pFrame->nCutoffNs - szTimes[1].nReceivedNs ||
	     pFrame->nNewestReceiptAgeNs != pFrame->nCutoffNs - szTimes[0].nReceivedNs ) {
		return false;
	}
	if ( !state.begin( 2 ) ) {
		return false;
	}
	state.setTimingMetricsEnabled( false );
	if ( !state.publish( registry ) ) {
		return false;
	}
	pFrame = state.frame();
	if ( pFrame == nullptr || pFrame->nCutoffNs != 0 ) {
		return false;
	}
	return pFrame->nOldestReceiptAgeNs == 0 && pFrame->nNewestReceiptAgeNs == 0;
}

static bool sirFrameResyncReservation( void ) noexcept
{
	SIRInputFrameState state;
	SIRInputDeviceRegistry registry;
	const SIRInputDeviceId hDevice = { 0, 1 };
	const SIRInputTimestamp time = { 1234, 1234, InputClockEngineMonotonic, 0 };
	const SIRInputControlChange restore[] = { { InputButton, 42, 1 }, { InputAxis, SIR_INPUT_AXIS_LX, 100 } };
	if ( !state.begin( 1 ) || state.postResyncChanges( hDevice, InputController, restore, SIR_INPUT_EVENT_CAPACITY ) ||
	     state.postResyncChanges( hDevice, InputController, nullptr, 1 ) ) {
		return false;
	}
	for ( uint32_t i = 0; i < SIR_INPUT_EVENT_CAPACITY - 1; ++i ) {
		const SIRInputControlChange change = { InputButton, 42, ( i & 1 ) == 0 ? 1 : 0 };
		if ( !state.postChanges( hDevice, InputController, &change, 1, time ) ) {
			return false;
		}
	}
	if ( state.postResyncChanges( hDevice, InputController, restore, 2 ) || !state.publish( registry ) ) {
		return false;
	}
	const SIRInputFrame *pFrame = state.frame();
	if ( pFrame == nullptr || pFrame->nCount != SIR_INPUT_EVENT_CAPACITY - 1 || pFrame->nResyncCount != 0 ||
	     ( pFrame->state[hDevice.nSlot].nHeld[1] & ( UINT32_C( 1 ) << ( 42 - 32 ) ) ) == 0 ) {
		return false;
	}
	if ( !state.begin( 2 ) || !state.postResyncChanges( hDevice, InputController, restore, 2 ) || !state.publish( registry ) ) {
		return false;
	}
	pFrame = state.frame();
	return pFrame != nullptr && pFrame->nCount == 3 && pFrame->nResyncCount == 1 && pFrame->events[0].eSignal == InputResync &&
	       pFrame->events[1].eSignal == InputButton && pFrame->events[2].eSignal == InputAxis &&
	       pFrame->state[hDevice.nSlot].nAxes[SIR_INPUT_AXIS_LX] == 100;
}

int main( void )
{
	if ( !sirFrameNegativeParameters() ) {
		fputs( "input frame negative: parameters Failed\n", stderr );
		return 1;
	}
	if ( !sirFrameNegativeOverflow() ) {
		fputs( "input frame negative: overflow Failed\n", stderr );
		return 1;
	}
	if ( !sirFrameNegativeFullAxisAndPointer() ) {
		fputs( "input frame negative: full axis/pointer Failed\n", stderr );
		return 1;
	}
	if ( !sirFrameReceiptAgeOrdering() ) {
		fputs( "input frame negative: receipt ordering Failed\n", stderr );
		return 1;
	}
	if ( !sirFrameResyncReservation() ) {
		fputs( "input frame negative: resync reservation Failed\n", stderr );
		return 1;
	}
	puts( "SIRInputFrameNegativeTests PASS" );
	return 0;
}
