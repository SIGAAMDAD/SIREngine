/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/
#include <Core/Platform/Windows/Input/SIRRawInputDecoder.h>
#include <stddef.h>
#include <string.h>

bool SIRRawInputDecoder::decodeRecord( const void *pBytes, uint32_t nBytes, SIRRawInputReportView *pReport ) noexcept
{
	if ( pBytes == nullptr || pReport == nullptr || nBytes < sizeof( RAWINPUTHEADER ) ) {
		return false;
	}
	RAWINPUTHEADER header{};
	memcpy( &header, pBytes, sizeof( header ) );
	if ( header.dwSize > nBytes || header.dwSize < sizeof( RAWINPUTHEADER ) ) {
		return false;
	}

	if ( header.dwSize < offsetof( RAWINPUT, data ) ) {
		return false;
	}

	SIRRawInputReportView report{};
	report.hDevice = header.hDevice;
	report.nType = header.dwType;
	const uint8_t *pData = static_cast<const uint8_t *>( pBytes ) + offsetof( RAWINPUT, data );
	const uint32_t nDataBytes = header.dwSize >= offsetof( RAWINPUT, data ) ? header.dwSize - static_cast<uint32_t>( offsetof( RAWINPUT, data ) ) : 0;

	switch ( header.dwType ) {
	case RIM_TYPEKEYBOARD:
		if ( nDataBytes < sizeof( RAWKEYBOARD ) ) {
			return false;
		}
		memcpy( &report.key, pData, sizeof( RAWKEYBOARD ) );
		break;
	case RIM_TYPEMOUSE:
		if ( nDataBytes < sizeof( RAWMOUSE ) ) {
			return false;
		}
		memcpy( &report.mouse, pData, sizeof( RAWMOUSE ) );
		break;
	case RIM_TYPEHID: {
		if ( nDataBytes < offsetof( RAWHID, bRawData ) ) {
			return false;
		}
		RAWHID hidHeader{};
		memcpy( &hidHeader, pData, offsetof( RAWHID, bRawData ) );
		if ( hidHeader.dwSizeHid == 0 || hidHeader.dwCount == 0 ) {
			return false;
		}
		const uint64_t nPayload = static_cast<uint64_t>( hidHeader.dwSizeHid ) * hidHeader.dwCount;
		if ( nPayload > nDataBytes - offsetof( RAWHID, bRawData ) ) {
			return false;
		}
		report.pHidBytes = pData + offsetof( RAWHID, bRawData );
		report.nHidCount = hidHeader.dwCount;
		report.nHidReportSize = hidHeader.dwSizeHid;
		break;
	}
	default:
		return false;
	}
	*pReport = report;
	return true;
}

bool SIRRawInputDecoder::validateBatch( const void *pBytes, uint32_t nBytes, uint32_t nCount ) noexcept
{
	if ( pBytes == nullptr || nCount == 0 ) {
		return false;
	}
	const uint8_t *pCursor = static_cast<const uint8_t *>( pBytes );
	uint32_t nRemaining = nBytes;
	for ( uint32_t iRecord = 0; iRecord < nCount; ++iRecord ) {
		if ( nRemaining < sizeof( RAWINPUTHEADER ) ) {
			return false;
		}
		RAWINPUTHEADER header{};
		memcpy( &header, pCursor, sizeof( header ) );
		if ( header.dwSize > nRemaining || header.dwSize < sizeof( RAWINPUTHEADER ) ) {
			return false;
		}
		SIRRawInputReportView report{};
		if ( !decodeRecord( pCursor, header.dwSize, &report ) ) {
			return false;
		}
		const uint64_t nStride = ( static_cast<uint64_t>( header.dwSize ) + sizeof( void * ) - 1 ) & ~( static_cast<uint64_t>( sizeof( void * ) ) - 1 );
		if ( iRecord + 1 < nCount ) {
			if ( nStride > nRemaining ) {
				return false;
			}
			pCursor += nStride;
			nRemaining -= static_cast<uint32_t>( nStride );
		}
	}
	return true;
}
