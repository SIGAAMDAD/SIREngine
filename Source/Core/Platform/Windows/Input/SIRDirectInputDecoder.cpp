/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/
#include <Core/Platform/Windows/Input/SIRDirectInputDecoder.h>

int32_t SIRDirectInputDecoder::axisFromOffset( DWORD nOffset ) noexcept
{
	switch ( nOffset ) {
	case DIJOFS_X:
		return 0;
	case DIJOFS_Y:
		return 1;
	case DIJOFS_Z:
		return 2;
	case DIJOFS_RX:
		return 3;
	case DIJOFS_RY:
		return 4;
	case DIJOFS_RZ:
		return 5;
	case DIJOFS_SLIDER( 0 ):
		return 6;
	case DIJOFS_SLIDER( 1 ):
		return 7;
	default:
		return -1;
	}
}

int32_t SIRDirectInputDecoder::getNativeAxis( const DIJOYSTATE2& rState, uint32_t iAxis ) noexcept
{
	switch ( iAxis ) {
	case 0:
		return rState.lX;
	case 1:
		return rState.lY;
	case 2:
		return rState.lZ;
	case 3:
		return rState.lRx;
	case 4:
		return rState.lRy;
	case 5:
		return rState.lRz;
	case 6:
		return rState.rglSlider[0];
	case 7:
		return rState.rglSlider[1];
	default:
		return 0;
	}
}

int16_t SIRDirectInputDecoder::normalizeAxis( int32_t nValue, const SIRDirectInputAxisRange& rRange ) noexcept
{
	const int64_t nMin = rRange.nMinimum;
	const int64_t nMax = rRange.nMaximum;
	if ( nMax <= nMin ) {
		return 0;
	}

	const int64_t nCenter = nMin + ( nMax - nMin ) / 2;
	int64_t nClamped = nValue;
	if ( nClamped < nMin ) {
		nClamped = nMin;
	}
	if ( nClamped > nMax ) {
		nClamped = nMax;
	}

	const int64_t nRange = nClamped >= nCenter ? nMax - nCenter : nCenter - nMin;
	if ( nRange == 0 ) {
		return 0;
	}
	const int64_t nSigned = ( nClamped - nCenter ) * 32767 / nRange;
	return static_cast<int16_t>( nSigned );
}

SIRJoystickHat SIRDirectInputDecoder::decodeHat( DWORD nHundredths ) noexcept
{
	if ( nHundredths == 0xFFFFFFFFU || nHundredths > 35999 ) {
		return SIRJoystickHat::Centered;
	}
	const DWORD nOctant = ( ( nHundredths + 2250U ) % 36000U ) / 4500U;
	switch ( nOctant ) {
	case 0:
		return SIRJoystickHat::Up;
	case 1:
		return SIRJoystickHat::RightUp;
	case 2:
		return SIRJoystickHat::Right;
	case 3:
		return SIRJoystickHat::RightDown;
	case 4:
		return SIRJoystickHat::Down;
	case 5:
		return SIRJoystickHat::LeftDown;
	case 6:
		return SIRJoystickHat::Left;
	default:
		return SIRJoystickHat::LeftUp;
	}
}

SIRDirectInputDecodedState SIRDirectInputDecoder::decode( const DIJOYSTATE2& rState, const SIRDirectInputAxisRange *pRanges ) noexcept
{
	SIRDirectInputDecodedState result{};
	for ( uint32_t iAxis = 0; iAxis < AXIS_COUNT; ++iAxis ) {
		result.nAxes[iAxis] = normalizeAxis( getNativeAxis( rState, iAxis ), pRanges[iAxis] );
	}
	for ( uint32_t iHat = 0; iHat < HAT_COUNT; ++iHat ) {
		result.eHats[iHat] = decodeHat( rState.rgdwPOV[iHat] );
	}
	for ( uint32_t iButton = 0; iButton < BUTTON_COUNT; ++iButton ) {
		result.nButtons[iButton] = ( rState.rgbButtons[iButton] & 0x80U ) != 0 ? 1U : 0U;
	}
	return result;
}

SIRWin32JoystickState SIRDirectInputDecoder::toCanonical( const SIRDirectInputDecodedState& rDecoded ) noexcept
{
	SIRWin32JoystickState state{};
	for ( uint32_t iButton = 0; iButton < BUTTON_COUNT; ++iButton ) {
		state.szButtons[iButton] = rDecoded.nButtons[iButton] != 0 ? 1 : 0;
	}
	for ( uint32_t iAxis = 0; iAxis < AXIS_COUNT; ++iAxis ) {
		state.szAxes[iAxis] = rDecoded.nAxes[iAxis];
	}
	for ( uint32_t iHat = 0; iHat < HAT_COUNT; ++iHat ) {
		state.eHats[iHat] = rDecoded.eHats[iHat];
	}
	return state;
}
