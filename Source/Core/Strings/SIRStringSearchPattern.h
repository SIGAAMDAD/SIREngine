/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/
#ifndef __SIR_STRINGSEARCHPATTERN_H__
#define __SIR_STRINGSEARCHPATTERN_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Algorithms/SIRStringOps.h>
#include <Core/Base/SIRHashOps.h>

// Borrowed immutable pattern. Its bytes must outlive the descriptor and must
// not change until reset. No allocations; small and very long patterns use find.
class SIRStringSearchPattern
{
public:
	SIRStringSearchPattern( const SIRStringSearchPattern& ) noexcept = default;
	SIRStringSearchPattern( SIRStringSearchPattern&& ) noexcept = default;
	SIRStringSearchPattern& operator=( const SIRStringSearchPattern& ) noexcept = default;
	SIRStringSearchPattern& operator=( SIRStringSearchPattern&& ) noexcept = default;
	~SIRStringSearchPattern( void ) noexcept = default;

	explicit SIRStringSearchPattern( SIRStringView pattern )
	{
		reset( pattern );
	}

	void reset( SIRStringView pattern )
	{
		SIR_CHECK( try_reset( pattern ) && "SIRStringSearchPattern: invalid pattern" );
	}

	[[nodiscard]] bool try_reset( SIRStringView pattern ) noexcept
	{
		if ( !SIRStringOps::isValid( pattern ) ) {
			return false;
		}
		m_pattern = pattern;
		const uint32_t nLength = pattern.getSize();
		if ( nLength < 65 || nLength > 256 ) {
			memset( m_nShifts, 0, sizeof( m_nShifts ) );
			m_nRecoveryShift = 0;
			return true;
		}
		const uint32_t nDefault = nLength - 1;
		for ( uint32_t iSlot = 0; iSlot < 256; ++iSlot ) {
			m_nShifts[iSlot] = static_cast<uint16_t>( nDefault );
		}
		for ( uint32_t iByte = 1; iByte + 1 < nLength; ++iByte ) {
			const uint32_t nHash = SIRHashOps::bytePair( static_cast<uint8_t>( pattern.data()[iByte - 1] ), static_cast<uint8_t>( pattern.data()[iByte] ) );
			m_nShifts[nHash] = static_cast<uint16_t>( nDefault - iByte );
		}
		const uint32_t nLastHash = SIRHashOps::bytePair( static_cast<uint8_t>( pattern.data()[nLength - 2] ), static_cast<uint8_t>( pattern.data()[nLength - 1] ) );
		m_nRecoveryShift = m_nShifts[nLastHash];
		m_nShifts[nLastHash] = 0;
		return true;
	}

	uint32_t find( SIRStringView input ) const noexcept
	{
		if ( !SIRStringOps::isValid( input ) ) {
			return UINT32_MAX;
		}
		const uint32_t nLength = m_pattern.getSize();
		if ( nLength < 65 || nLength > 256 || input.getSize() < nLength ) {
			return SIRStringOps::find( input, m_pattern );
		}
		if ( input.getData()[0] == m_pattern.getData()[0] && input.getData()[nLength - 1] == m_pattern.getData()[nLength - 1] &&
			 memcmp( input.getData(), m_pattern.getData(), nLength ) == 0 ) {
			return 0;
		}
		uint32_t iFallbackStart = 0;
		const uint32_t iFound = scan( input, iFallbackStart );
		if ( iFallbackStart == 0 ) {
			return iFound;
		}
		const uint32_t iFallback = SIRStringOps::find( input.substr( iFallbackStart ), m_pattern );
		return iFallback == UINT32_MAX ? UINT32_MAX : iFallbackStart + iFallback;
	}

private:
	friend class SIRStringOps;

	// A bounded verification budget hands the unexamined suffix to Two-Way.
	uint32_t scan( SIRStringView input, uint32_t& rFallbackStart ) const noexcept
	{
		const uint32_t nLength = m_pattern.getSize();
		const uint32_t nLast = input.getSize() - nLength;
		uint32_t iStart = 0;
		uint32_t nMismatches = 0;
		while ( iStart <= nLast ) {
			const uint32_t iPair = iStart + nLength - 2;
			const uint32_t nHash = SIRHashOps::bytePair( static_cast<uint8_t>( input.data()[iPair] ), static_cast<uint8_t>( input.data()[iPair + 1] ) );
			const uint32_t nSkip = m_nShifts[nHash];
			if ( nSkip != 0 ) {
				if ( nSkip > nLast - iStart ) {
					return UINT32_MAX;
				}
				iStart += nSkip;
				continue;
			}
			if ( memcmp( input.getData() + iStart, m_pattern.getData(), nLength ) == 0 ) {
				return iStart;
			}
			if ( m_nRecoveryShift > nLast - iStart ) {
				return UINT32_MAX;
			}
			iStart += m_nRecoveryShift;
			if ( ++nMismatches == 16 ) {
				rFallbackStart = iStart;
				return UINT32_MAX;
			}
		}
		return UINT32_MAX;
	}

	SIRStringView m_pattern;
	uint16_t m_nShifts[256];
	uint16_t m_nRecoveryShift;
};

#endif // __SIR_STRINGSEARCHPATTERN_H__
