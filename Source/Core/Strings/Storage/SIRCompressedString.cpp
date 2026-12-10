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

#include <Core/Strings/Storage/SIRCompressedString.h>
#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/Strings/SIRStringOps.h>

bool SIRStringDictionary::tryInitialize( const SIRStringView *pSymbols, uint32_t nCount ) noexcept
{
	if ( nCount > MAX_SYMBOLS || ( pSymbols == nullptr && nCount != 0 ) ) {
		return false;
	}
	// Preflight the entire table, including self-aliasing from an earlier dictionary.
	const SIRStringView storage{ reinterpret_cast<const char *>( this ), static_cast<uint32_t>( sizeof( *this ) ) };
	for ( uint32_t iSymbol = 0; iSymbol < nCount; ++iSymbol ) {
		const SIRStringView symbol = pSymbols[iSymbol];
		if ( !SIRStringOps::isValid( symbol ) || symbol.getSize() == 0 || symbol.getSize() > 8 ) {
			return false;
		}
		if ( SIRStringOps::overlaps( storage, symbol ) ) {
			return false;
		}
	}
	memset( m_iHeads, 0, sizeof( m_iHeads ) );
	memset( m_nLengths, 0, sizeof( m_nLengths ) );
	m_nCount = nCount;
	for ( uint32_t iSymbol = 0; iSymbol < nCount; ++iSymbol ) {
		const SIRStringView symbol = pSymbols[iSymbol];
		memset( m_szSymbols[iSymbol], 0, 8 );
		memcpy( m_szSymbols[iSymbol], symbol.getData(), symbol.getSize() );
		m_nLengths[iSymbol] = static_cast<uint8_t>( symbol.getSize() );
		const uint8_t nFirst = static_cast<uint8_t>( symbol.getData()[0] );
		m_iNext[iSymbol] = m_iHeads[nFirst];
		m_iHeads[nFirst] = static_cast<uint16_t>( iSymbol + 1 );
	}
	return true;
}

uint32_t SIRStringDictionary::getMatch( SIRStringView input ) const noexcept
{
	if ( input.getData() == nullptr || input.getSize() == 0 ) {
		return 255;
	}
	uint32_t iBest = 255;
	uint32_t nBestLength = 0;
	uint16_t iLink = m_iHeads[static_cast<uint8_t>( input.getData()[0] )];
	while ( iLink != 0 ) {
		const uint32_t iSymbol = iLink - 1;
		const uint32_t nLength = m_nLengths[iSymbol];
		if ( nLength > nBestLength && nLength <= input.getSize() ) {
			if ( SIRMemoryOps::equalBytes( input.getData(), m_szSymbols[iSymbol], nLength ) ) {
				iBest = iSymbol;
				nBestLength = nLength;
			}
		}
		iLink = m_iNext[iSymbol];
	}
	return iBest;
}

SIRStringView SIRStringDictionary::getSymbol( uint32_t iCode ) const noexcept
{
	if ( iCode >= m_nCount ) {
		return { nullptr, 0 };
	}
	return { m_szSymbols[iCode], m_nLengths[iCode] };
}

uint32_t SIRCompressedString::getDecodedBytes( void ) const noexcept
{
	return m_nDecodedBytes;
}

SIRStringView SIRCompressedString::getEncodedView( void ) const noexcept
{
	return m_Encoded;
}

bool SIRCompressedString::measureEncoded( const SIRStringDictionary& dictionary, SIRStringView input, uint32_t& nBytes ) noexcept
{
	if ( !SIRStringOps::isValid( input ) ) {
		return false;
	}
	uint64_t nTotal = 0;
	uint32_t iInput = 0;
	while ( iInput < input.getSize() ) {
		const uint32_t iCode = dictionary.getMatch( { input.getData() + iInput, input.getSize() - iInput } );
		if ( iCode == 255 ) {
			++iInput;
			nTotal += 2;
		} else {
			iInput += dictionary.getSymbol( iCode ).getSize();
			++nTotal;
		}
	}
	if ( nTotal > UINT32_MAX ) {
		return false;
	}
	nBytes = static_cast<uint32_t>( nTotal );
	return true;
}

bool SIRCompressedString::measureDecoded( const SIRStringDictionary& dictionary, SIRStringView encoded, uint32_t& nBytes ) noexcept
{
	if ( !SIRStringOps::isValid( encoded ) ) {
		return false;
	}
	uint64_t nTotal = 0;
	uint32_t iInput = 0;
	while ( iInput < encoded.getSize() ) {
		const uint8_t nCode = static_cast<uint8_t>( encoded.getData()[iInput++] );
		if ( nCode == 255 ) {
			if ( iInput == encoded.getSize() ) {
				return false;
			}
			++iInput;
			++nTotal;
		} else {
			const SIRStringView symbol = dictionary.getSymbol( nCode );
			if ( symbol.getSize() == 0 ) {
				return false;
			}
			nTotal += symbol.getSize();
		}
	}
	if ( nTotal > UINT32_MAX ) {
		return false;
	}
	nBytes = static_cast<uint32_t>( nTotal );
	return true;
}

bool SIRCompressedString::tryEncode( const SIRStringDictionary& dictionary, SIRStringView input, char *pOutput, uint32_t nCapacity ) noexcept
{
	uint32_t nEncoded = 0;
	const bool eResult = measureEncoded( dictionary, input, nEncoded );
	if ( !eResult ) {
		return eResult;
	}
	if ( nEncoded > nCapacity ) {
		return false;
	}
	const SIRStringView output{ pOutput, nEncoded };
	if ( !SIRStringOps::isValid( output ) || SIRStringOps::overlaps( input, output ) ) {
		return false;
	}
	const SIRStringView dictionaryStorage{ reinterpret_cast<const char *>( &dictionary ), static_cast<uint32_t>( sizeof( dictionary ) ) };
	if ( SIRStringOps::overlaps( dictionaryStorage, output ) ) {
		return false;
	}
	uint32_t iInput = 0;
	uint32_t iOutput = 0;
	while ( iInput < input.getSize() ) {
		const uint32_t iCode = dictionary.getMatch( { input.getData() + iInput, input.getSize() - iInput } );
		const uint8_t nCode = static_cast<uint8_t>( iCode );
		memcpy( pOutput + iOutput++, &nCode, 1 );
		if ( iCode == 255 ) {
			pOutput[iOutput++] = input.getData()[iInput++];
		} else {
			iInput += dictionary.getSymbol( iCode ).getSize();
		}
	}
	m_bRaw = false;
	m_pDictionary = &dictionary;
	m_Encoded = output;
	m_nDecodedBytes = input.getSize();
	return true;
}

bool SIRCompressedString::tryBind( const SIRStringDictionary& dictionary, SIRStringView encoded, uint32_t nDecodedBytes ) noexcept
{
	uint32_t nMeasured = 0;
	const bool eResult = measureDecoded( dictionary, encoded, nMeasured );
	if ( !eResult ) {
		return eResult;
	}
	if ( nMeasured != nDecodedBytes ) {
		return false;
	}
	m_bRaw = false;
	m_pDictionary = &dictionary;
	m_Encoded = encoded;
	m_nDecodedBytes = nDecodedBytes;
	return true;
}

bool SIRCompressedString::tryDecode( char *pszOutput, uint32_t nCapacity ) const noexcept
{
	if ( pszOutput == nullptr || ( m_pDictionary == nullptr && !m_bRaw ) ) {
		return false;
	}
	if ( nCapacity <= m_nDecodedBytes ) {
		return false;
	}
	if ( m_bRaw ) {
		return SIRStringOps::copyTerminated( m_Encoded, pszOutput, nCapacity );
	}
	const SIRStringView output{ pszOutput, m_nDecodedBytes + 1 };
	const SIRStringView dictionaryStorage{ reinterpret_cast<const char *>( m_pDictionary ), static_cast<uint32_t>( sizeof( SIRStringDictionary ) ) };
	if ( SIRStringOps::overlaps( output, m_Encoded ) || SIRStringOps::overlaps( output, dictionaryStorage ) ) {
		return false;
	}
	uint32_t nMeasured = 0;
	const bool eResult = measureDecoded( *m_pDictionary, m_Encoded, nMeasured );
	if ( !eResult ) {
		return eResult;
	}
	if ( nMeasured != m_nDecodedBytes ) {
		return false;
	}
	uint32_t iInput = 0;
	uint32_t iOutput = 0;
	while ( iInput < m_Encoded.getSize() ) {
		const uint8_t nCode = static_cast<uint8_t>( m_Encoded.getData()[iInput++] );
		if ( nCode == 255 ) {
			pszOutput[iOutput++] = m_Encoded.getData()[iInput++];
		} else {
			const SIRStringView symbol = m_pDictionary->getSymbol( nCode );
			if ( m_nDecodedBytes - iOutput >= 8 ) {
				memcpy( pszOutput + iOutput, symbol.getData(), 8 );
			} else {
				memcpy( pszOutput + iOutput, symbol.getData(), symbol.getSize() );
			}
			iOutput += symbol.getSize();
		}
	}
	pszOutput[iOutput] = '\0';
	return true;
}

SIRCompressedString::SIRCompressedString() noexcept
	: m_bRaw( false )
{
}

bool SIRCompressedString::isRaw( void ) const noexcept
{
	return m_bRaw;
}

bool SIRCompressedString::tryBindRaw( SIRStringView raw ) noexcept
{
	if ( !SIRStringOps::isValid( raw ) ) {
		return false;
	}
	m_bRaw = true;
	m_pDictionary = nullptr;
	m_Encoded = raw;
	m_nDecodedBytes = raw.getSize();
	return true;
}

uint32_t SIRStringDictionary::getOptimalMatch( SIRStringView input, const uint32_t *pCosts ) const noexcept
{
	if ( input.getData() == nullptr || input.getSize() == 0 || pCosts == nullptr ) {
		return 255;
	}
	uint32_t nBestCost = 2 + pCosts[1];
	uint32_t iBest = 255;
	uint16_t iLink = m_iHeads[static_cast<uint8_t>( input.getData()[0] )];
	while ( iLink != 0 ) {
		const uint32_t iSymbol = iLink - 1;
		const uint32_t nLength = m_nLengths[iSymbol];
		if ( nLength <= input.getSize() && 1 + pCosts[nLength] < nBestCost ) {
			if ( SIRMemoryOps::equalBytes( input.getData(), m_szSymbols[iSymbol], nLength ) ) {
				nBestCost = 1 + pCosts[nLength];
				iBest = iSymbol;
			}
		}
		iLink = m_iNext[iSymbol];
	}
	return iBest;
}

bool SIRCompressedString::tryEncodeOptimal(
	const SIRStringDictionary& dictionary,
	SIRStringView input,
	const SIRStringEncodeOutput& output,
	const SIRStringEncodeWorkspace& workspace
) noexcept
{
	if ( !SIRStringOps::isValid( input ) || workspace.pCosts == nullptr ) {
		return false;
	}
	if ( input.getSize() >= UINT32_MAX / sizeof( uint32_t ) ) {
		return false;
	}
	if ( workspace.nCount <= input.getSize() ) {
		return false;
	}
	const SIRStringView scratch{ reinterpret_cast<const char *>( workspace.pCosts ), ( input.getSize() + 1 ) * static_cast<uint32_t>( sizeof( uint32_t ) ) };
	const SIRStringView destination{ output.pBytes, output.nCapacity };
	const SIRStringView table{ reinterpret_cast<const char *>( &dictionary ), static_cast<uint32_t>( sizeof( dictionary ) ) };
	if ( !SIRStringOps::isValid( destination ) || SIRStringOps::overlaps( scratch, input ) || SIRStringOps::overlaps( scratch, destination ) ) {
		return false;
	}
	if ( SIRStringOps::overlaps( scratch, table ) || SIRStringOps::overlaps( destination, table ) || SIRStringOps::overlaps( destination, input ) ) {
		return false;
	}
	const SIRStringView self{ reinterpret_cast<const char *>( this ), static_cast<uint32_t>( sizeof( *this ) ) };
	if ( SIRStringOps::overlaps( scratch, self ) || SIRStringOps::overlaps( destination, self ) ) {
		return false;
	}
	uint32_t *pCosts = workspace.pCosts;
	pCosts[input.getSize()] = 0;
	for ( uint32_t i = input.getSize(); i != 0; ) {
		--i;
		const uint32_t iCode = dictionary.getOptimalMatch( { input.getData() + i, input.getSize() - i }, pCosts + i );
		pCosts[i] = iCode == 255 ? 2 + pCosts[i + 1] : 1 + pCosts[i + dictionary.getSymbol( iCode ).getSize()];
	}
	// Raw fallback is selected only by this new API; legacy codec remains wire-compatible.
	if ( pCosts[0] >= input.getSize() ) {
		if ( input.getSize() > output.nCapacity ) {
			return false;
		}
		if ( input.getSize() != 0 ) {
			memcpy( output.pBytes, input.getData(), input.getSize() );
		}
		return tryBindRaw( { output.pBytes, input.getSize() } );
	}
	if ( pCosts[0] > output.nCapacity ) {
		return false;
	}
	uint32_t iInput = 0;
	uint32_t iOutput = 0;
	while ( iInput < input.getSize() ) {
		const uint32_t iCode = dictionary.getOptimalMatch( { input.getData() + iInput, input.getSize() - iInput }, pCosts + iInput );
		output.pBytes[iOutput++] = static_cast<char>( iCode );
		if ( iCode == 255 ) {
			output.pBytes[iOutput++] = input.getData()[iInput++];
		} else {
			iInput += dictionary.getSymbol( iCode ).getSize();
		}
	}
	m_bRaw = false;
	m_pDictionary = &dictionary;
	m_Encoded = { output.pBytes, iOutput };
	m_nDecodedBytes = input.getSize();
	return true;
}
