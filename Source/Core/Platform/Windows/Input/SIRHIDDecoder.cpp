/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til
This Source Code Form is subject to the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/
#include <Core/Platform/Windows/Input/SIRHIDDecoder.h>

int32_t SIRHIDDecoder::decodeSigned( uint32_t nValue, uint8_t nBits ) noexcept
{
	if ( nBits == 0 || nBits > 32 ) {
		return 0;
	}
	if ( nBits == 32 ) {
		return static_cast<int32_t>( nValue );
	}
	const uint32_t nMask = ( 1U << nBits ) - 1U;
	const uint32_t nSign = 1U << ( nBits - 1U );
	const uint32_t nMasked = nValue & nMask;
	const int64_t nSigned =
		( nMasked & nSign ) != 0 ? static_cast<int64_t>( nMasked ) - ( static_cast<int64_t>( 1 ) << nBits ) : static_cast<int64_t>( nMasked );
	return static_cast<int32_t>( nSigned );
}

int16_t SIRHIDDecoder::normalizeAxis( uint32_t nRaw, int32_t nMinimum, int32_t nMaximum, uint8_t nBits ) noexcept
{
	if ( nMaximum <= nMinimum ) {
		return 0;
	}
	int64_t nValue = ( nMinimum < 0 ? decodeSigned( nRaw, nBits ) : static_cast<int64_t>( nRaw ) ) < nMinimum ? nMinimum
					 : nValue > nMaximum																	  ? nMaximum
																											  : nValue;
	/*
	if ( nValue < nMinimum ) {
		nValue = nMinimum;
	}
	if ( nValue > nMaximum ) {
		nValue = nMaximum;
	}
	*/
	const int64_t nCenter = static_cast<int64_t>( nMinimum ) + ( static_cast<int64_t>( nMaximum ) - nMinimum ) / 2;
	const int64_t nExtent = nValue < nCenter ? nCenter - nMinimum : static_cast<int64_t>( nMaximum ) - nCenter;
	return nExtent == 0 ? 0 : static_cast<int16_t>( ( nValue - nCenter ) * 32767 / nExtent );
}

SIRJoystickHat SIRHIDDecoder::decodeHat( uint32_t nValue, int32_t nMinimum, int32_t nMaximum ) noexcept
{
	if ( nMaximum < nMinimum || nValue < static_cast<uint32_t>( nMinimum ) || nValue > static_cast<uint32_t>( nMaximum ) ) {
		return SIRJoystickHat::Centered;
	}
	const uint32_t nPositions = static_cast<uint32_t>( nMaximum - nMinimum + 1 );
	const uint32_t nPosition = nValue - static_cast<uint32_t>( nMinimum );
	const uint32_t nDirectionalPositions = ( nPositions == 5 || nPositions == 9 ) ? nPositions - 1U : nPositions;
	if ( nPosition >= nDirectionalPositions || ( nDirectionalPositions != 4 && nDirectionalPositions != 8 ) ) {
		return SIRJoystickHat::Centered;
	}
	const uint32_t nOctant = nDirectionalPositions == 4 ? nPosition * 2 : nPosition;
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

int32_t SIRHIDDecoder::axisIndex( uint16_t nUsage ) noexcept
{
	switch ( nUsage ) {
	case 0x30:
		return 0; // X
	case 0x31:
		return 1; // Y
	case 0x32:
		return 2; // Z
	case 0x33:
		return 3; // Rx
	case 0x34:
		return 4; // Ry
	case 0x35:
		return 5; // Rz
	case 0x36:
		return 6; // Slider
	case 0x37:
		return 7; // Dial
	default:
		return -1;
	}
}
