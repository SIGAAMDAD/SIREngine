/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#include <Core/Input/SIRInputControllerProfiles.h>
#include <string.h>

static void sirInputCookWrite16( uint8_t *pBytes, uint16_t nValue ) noexcept
{
	pBytes[0] = static_cast<uint8_t>( nValue );
	pBytes[1] = static_cast<uint8_t>( nValue >> 8 );
}

static void sirInputCookWrite32( uint8_t *pBytes, uint32_t nValue ) noexcept
{
	for ( uint32_t i = 0; i < 4; ++i ) {
		pBytes[i] = static_cast<uint8_t>( nValue >> ( i * 8 ) );
	}
}

static uint16_t sirInputCookRead16( const uint8_t *pBytes ) noexcept
{
	return static_cast<uint16_t>( pBytes[0] | ( static_cast<uint16_t>( pBytes[1] ) << 8 ) );
}

static uint32_t sirInputCookRead32( const uint8_t *pBytes ) noexcept
{
	uint32_t nValue = 0;
	for ( uint32_t i = 0; i < 4; ++i ) {
		nValue |= static_cast<uint32_t>( pBytes[i] ) << ( i * 8 );
	}
	return nValue;
}

static uint32_t sirInputCookHash( const uint8_t *pBytes, uint32_t nBytes ) noexcept
{
	uint32_t nHash = UINT32_C( 2166136261 );
	for ( uint32_t i = 0; i < nBytes; ++i ) {
		nHash = ( nHash ^ pBytes[i] ) * UINT32_C( 16777619 );
	}
	return nHash;
}

bool SIRInputControllerProfiles::add( const SIRInputControllerProfile& profile ) noexcept
{
	if ( m_nCount >= SIR_INPUT_CONTROLLER_PROFILE_CAPACITY || !profile.nVendor || !profile.nProduct ) {
		return false;
	}
	if ( profile.nButtonCount > SIR_INPUT_CONTROLLER_BUTTON_MAP_CAPACITY || profile.nAxisCount > SIR_INPUT_PROFILE_AXIS_COUNT ) {
		return false;
	}
	for ( uint32_t i = 0; i < m_nCount; ++i ) {
		const SIRInputControllerProfile& registered = m_Profiles[i];
		if ( registered.nBus == profile.nBus && registered.nVendor == profile.nVendor && registered.nProduct == profile.nProduct ) {
			return false;
		}
	}
	for ( uint32_t i = 0; i < profile.nButtonCount; ++i ) {
		if ( profile.buttons[i].nLogicalCode >= static_cast<uint32_t>( SIRInputControllerControl::Count ) ) {
			return false;
		}
		for ( uint32_t j = 0; j < i; ++j ) {
			if ( profile.buttons[i].nNativeCode == profile.buttons[j].nNativeCode || profile.buttons[i].nLogicalCode == profile.buttons[j].nLogicalCode ) {
				return false;
			}
		}
	}
	for ( uint32_t i = 0; i < profile.nAxisCount; ++i ) {
		if ( profile.axes[i].nLogicalCode >= SIR_INPUT_PROFILE_AXIS_COUNT ||
			 ( profile.axes[i].bInvert && profile.axes[i].nLogicalCode >= static_cast<uint32_t>( SIRInputAxisCode::LeftTrigger ) ) ) {
			return false;
		}
		for ( uint32_t j = 0; j < i; ++j ) {
			if ( profile.axes[i].nNativeCode == profile.axes[j].nNativeCode || profile.axes[i].nLogicalCode == profile.axes[j].nLogicalCode ) {
				return false;
			}
		}
	}
	m_Profiles[m_nCount++] = profile;
	return true;
}

const SIRInputControllerProfile *SIRInputControllerProfiles::find( uint16_t nBus, uint16_t nVendor, uint16_t nProduct ) const noexcept
{
	const SIRInputControllerProfile *pGeneric = nullptr;
	for ( uint32_t i = 0; i < m_nCount; ++i ) {
		const SIRInputControllerProfile& profile = m_Profiles[i];
		if ( profile.nVendor == nVendor && profile.nProduct == nProduct ) {
			if ( profile.nBus == nBus ) {
				return &profile;
			}
			if ( profile.nBus == 0 ) {
				pGeneric = &profile;
			}
		}
	}
	return pGeneric;
}

int16_t SIRInputControllerProfiles::button( const SIRInputControllerProfile& profile, uint16_t nNativeCode ) noexcept
{
	for ( uint32_t i = 0; i < profile.nButtonCount; ++i ) {
		if ( profile.buttons[i].nNativeCode == nNativeCode ) {
			return static_cast<int16_t>( profile.buttons[i].nLogicalCode );
		}
	}
	return -1;
}

int16_t SIRInputControllerProfiles::axis( const SIRInputControllerProfile& profile, uint16_t nNativeCode, bool *pInvert ) noexcept
{
	for ( uint32_t i = 0; i < profile.nAxisCount; ++i ) {
		if ( profile.axes[i].nNativeCode == nNativeCode ) {
			if ( pInvert ) {
				*pInvert = profile.axes[i].bInvert;
			}
			return static_cast<int16_t>( profile.axes[i].nLogicalCode );
		}
	}
	return -1;
}

bool SIRInputControllerProfiles::saveCooked( uint8_t *pBytes, uint32_t nCapacity, uint32_t *pWritten ) const noexcept
{
	uint32_t nRequired = SIR_INPUT_COOKED_PROFILE_HEADER_BYTES;
	for ( uint32_t i = 0; i < m_nCount; ++i ) {
		const SIRInputControllerProfile& profile = m_Profiles[i];
		nRequired += SIR_INPUT_COOKED_PROFILE_RECORD_BYTES + static_cast<uint32_t>( profile.nButtonCount ) * 4 +
					 static_cast<uint32_t>( profile.nAxisCount ) * SIR_INPUT_COOKED_PROFILE_AXIS_BYTES;
	}
	if ( pWritten ) {
		*pWritten = nRequired;
	}
	if ( !pBytes || nRequired > nCapacity ) {
		return false;
	}
	memset( pBytes, 0, nRequired );
	sirInputCookWrite32( pBytes, UINT32_C( 0x50434953 ) );
	sirInputCookWrite16( pBytes + 4, 1 );
	sirInputCookWrite16( pBytes + 6, SIR_INPUT_COOKED_PROFILE_HEADER_BYTES );
	sirInputCookWrite32( pBytes + 8, m_nCount );
	sirInputCookWrite32( pBytes + 12, nRequired );
	uint32_t nOffset = SIR_INPUT_COOKED_PROFILE_HEADER_BYTES;
	for ( uint32_t i = 0; i < m_nCount; ++i ) {
		const SIRInputControllerProfile& profile = m_Profiles[i];
		sirInputCookWrite16( pBytes + nOffset, profile.nBus );
		sirInputCookWrite16( pBytes + nOffset + 2, profile.nVendor );
		sirInputCookWrite16( pBytes + nOffset + 4, profile.nProduct );
		sirInputCookWrite16( pBytes + nOffset + 6, static_cast<uint16_t>( ( profile.bReplaceButtons ? 1 : 0 ) | ( profile.bReplaceAxes ? 2 : 0 ) ) );
		pBytes[nOffset + 8] = profile.nButtonCount;
		pBytes[nOffset + 9] = profile.nAxisCount;
		nOffset += SIR_INPUT_COOKED_PROFILE_RECORD_BYTES;
		for ( uint32_t j = 0; j < profile.nButtonCount; ++j ) {
			sirInputCookWrite16( pBytes + nOffset, profile.buttons[j].nNativeCode );
			sirInputCookWrite16( pBytes + nOffset + 2, profile.buttons[j].nLogicalCode );
			nOffset += 4;
		}
		for ( uint32_t j = 0; j < profile.nAxisCount; ++j ) {
			sirInputCookWrite16( pBytes + nOffset, profile.axes[j].nNativeCode );
			sirInputCookWrite16( pBytes + nOffset + 2, profile.axes[j].nLogicalCode );
			pBytes[nOffset + 4] = profile.axes[j].bInvert ? 1 : 0;
			nOffset += SIR_INPUT_COOKED_PROFILE_AXIS_BYTES;
		}
	}
	sirInputCookWrite32( pBytes + 16, sirInputCookHash( pBytes + SIR_INPUT_COOKED_PROFILE_HEADER_BYTES, nRequired - SIR_INPUT_COOKED_PROFILE_HEADER_BYTES ) );
	return true;
}

bool SIRInputControllerProfiles::loadCooked( const uint8_t *pBytes, uint32_t nBytes ) noexcept
{
	if ( !pBytes || nBytes < SIR_INPUT_COOKED_PROFILE_HEADER_BYTES || nBytes > SIR_INPUT_COOKED_PROFILE_MAX_BYTES ) {
		return false;
	}
	if ( sirInputCookRead32( pBytes ) != UINT32_C( 0x50434953 ) || sirInputCookRead16( pBytes + 4 ) != 1 ||
		 sirInputCookRead16( pBytes + 6 ) != SIR_INPUT_COOKED_PROFILE_HEADER_BYTES ) {
		return false;
	}
	const uint32_t nCount = sirInputCookRead32( pBytes + 8 );
	if ( nCount > SIR_INPUT_CONTROLLER_PROFILE_CAPACITY || sirInputCookRead32( pBytes + 12 ) != nBytes ||
		 sirInputCookRead32( pBytes + 16 ) !=
			 sirInputCookHash( pBytes + SIR_INPUT_COOKED_PROFILE_HEADER_BYTES, nBytes - SIR_INPUT_COOKED_PROFILE_HEADER_BYTES ) ) {
		return false;
	}
	SIRInputControllerProfiles decoded;
	uint32_t nOffset = SIR_INPUT_COOKED_PROFILE_HEADER_BYTES;
	for ( uint32_t i = 0; i < nCount; ++i ) {
		if ( nBytes - nOffset < SIR_INPUT_COOKED_PROFILE_RECORD_BYTES ) {
			return false;
		}
		SIRInputControllerProfile profile{};
		profile.nBus = sirInputCookRead16( pBytes + nOffset );
		profile.nVendor = sirInputCookRead16( pBytes + nOffset + 2 );
		profile.nProduct = sirInputCookRead16( pBytes + nOffset + 4 );
		const uint16_t nFlags = sirInputCookRead16( pBytes + nOffset + 6 );
		profile.nButtonCount = pBytes[nOffset + 8];
		profile.nAxisCount = pBytes[nOffset + 9];
		if ( ( nFlags & ~3U ) != 0 || pBytes[nOffset + 10] != 0 || pBytes[nOffset + 11] != 0 ) {
			return false;
		}
		if ( profile.nButtonCount > SIR_INPUT_CONTROLLER_BUTTON_MAP_CAPACITY || profile.nAxisCount > SIR_INPUT_PROFILE_AXIS_COUNT ) {
			return false;
		}
		profile.bReplaceButtons = ( nFlags & 1 ) != 0;
		profile.bReplaceAxes = ( nFlags & 2 ) != 0;
		nOffset += SIR_INPUT_COOKED_PROFILE_RECORD_BYTES;
		const uint32_t nRecordBytes =
			static_cast<uint32_t>( profile.nButtonCount ) * 4 + static_cast<uint32_t>( profile.nAxisCount ) * SIR_INPUT_COOKED_PROFILE_AXIS_BYTES;
		if ( nRecordBytes > nBytes - nOffset ) {
			return false;
		}
		for ( uint32_t j = 0; j < profile.nButtonCount; ++j ) {
			profile.buttons[j].nNativeCode = sirInputCookRead16( pBytes + nOffset );
			profile.buttons[j].nLogicalCode = sirInputCookRead16( pBytes + nOffset + 2 );
			nOffset += 4;
		}
		for ( uint32_t j = 0; j < profile.nAxisCount; ++j ) {
			profile.axes[j].nNativeCode = sirInputCookRead16( pBytes + nOffset );
			profile.axes[j].nLogicalCode = sirInputCookRead16( pBytes + nOffset + 2 );
			const uint8_t nInvert = pBytes[nOffset + 4];
			if ( nInvert > 1 || pBytes[nOffset + 5] != 0 ) {
				return false;
			}
			profile.axes[j].bInvert = nInvert != 0;
			nOffset += SIR_INPUT_COOKED_PROFILE_AXIS_BYTES;
		}
		if ( !decoded.add( profile ) ) {
			return false;
		}
	}
	if ( nOffset != nBytes ) {
		return false;
	}
	*this = decoded;
	return true;
}
