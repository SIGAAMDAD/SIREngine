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

#include <Core/Config/Formats/INI/SIRIni.h>
#include <Core/Algorithms/SIRStringOps.h>
#include <string.h>

static bool sirIniSpace( uint8_t nByte ) noexcept
{
	return nByte == ' ' || nByte == '\t';
}

struct SIRIniLocation
{
	uint64_t nOffset;
	uint32_t nLine;
	uint32_t nColumn;
};

static SIRConfigResult sirIniFail( SIRConfigResult eError, SIRIniLocation location, SIRConfigDiagnostic *pDiagnostic ) noexcept
{
	if ( pDiagnostic != nullptr ) {
		*pDiagnostic = {};
		pDiagnostic->eResult = eError;
		pDiagnostic->nLine = location.nLine;
		pDiagnostic->nColumn = location.nColumn;
		pDiagnostic->nByteOffset = location.nOffset;
	}
	return eError;
}

SIRConfigResult SIRIniCodec::parse( const SIRConfigInput& input,
	const SIRConfigLimits& limits,
	const SIRIniStorage& storage,
	SIRIniParseResult *pResult ) noexcept
{
	if ( pResult == nullptr ) {
		return SIRConfigResult::ConfigInvalidArgument;
	}
	*pResult = {};
	uint32_t *pCount = &pResult->nCount;
	SIRConfigDiagnostic *pDiagnostic = &pResult->diagnostic;
	if ( ( input.nBytes != 0 && input.pBytes == nullptr ) || storage.pEntries == nullptr || storage.pszValues == nullptr || storage.nEntryCapacity == 0 ||
		 storage.nValueStride < 2 || storage.nEntryCapacity > SIZE_MAX / storage.nValueStride ||
		 storage.nValueCapacity < static_cast<size_t>( storage.nEntryCapacity ) * storage.nValueStride || limits.nMaxInputBytes == 0 ||
		 limits.nMaxScalarBytes == 0 || limits.nMaxNodes == 0 ) {
		return sirIniFail( SIRConfigResult::ConfigInvalidArgument, { 0, 1, 1 }, pDiagnostic );
	}
	*pCount = 0;
	if ( input.nBytes > limits.nMaxInputBytes ) {
		return sirIniFail( SIRConfigResult::ConfigLimitExceeded, { 0, 1, 1 }, pDiagnostic );
	}
	char szSection[SIR_INI_MAX_SECTION_BYTES + 1];
	memset( szSection, 0, sizeof( szSection ) );
	uint64_t nOffset = 0;
	uint32_t nLine = 1;
	while ( nOffset < input.nBytes ) {
		const uint64_t nStart = nOffset;
		while ( nOffset < input.nBytes && input.pBytes[nOffset] != '\n' && input.pBytes[nOffset] != '\r' ) {
			if ( input.pBytes[nOffset] == 0 ) {
				return sirIniFail( SIRConfigResult::ConfigInvalidEncoding, { nOffset, nLine, static_cast<uint32_t>( nOffset - nStart + 1 ) }, pDiagnostic );
			}
			++nOffset;
		}
		const uint64_t nEnd = nOffset;
		if ( nOffset < input.nBytes ) {
			const uint8_t nBreak = input.pBytes[nOffset++];
			if ( nOffset < input.nBytes && input.pBytes[nOffset] != nBreak && ( input.pBytes[nOffset] == '\r' || input.pBytes[nOffset] == '\n' ) ) {
				++nOffset;
			}
		}
		if ( limits.nMaxRowBytes != 0 && nEnd - nStart > limits.nMaxRowBytes ) {
			return sirIniFail( SIRConfigResult::ConfigLimitExceeded, { nStart, nLine, 1 }, pDiagnostic );
		}
		uint64_t nHead = nStart;
		while ( nHead < nEnd && sirIniSpace( input.pBytes[nHead] ) ) {
			++nHead;
		}
		if ( nHead == nEnd || input.pBytes[nHead] == ';' || input.pBytes[nHead] == '#' ) {
			++nLine;
			continue;
		}
		if ( input.pBytes[nHead] == '[' ) {
			uint64_t nClose = nHead + 1;
			while ( nClose < nEnd && input.pBytes[nClose] != ']' ) {
				++nClose;
			}
			const size_t nLength = static_cast<size_t>( nClose - nHead - 1 );
			if ( nClose == nEnd || nLength == 0 || nLength > SIR_INI_MAX_SECTION_BYTES ) {
				return sirIniFail( SIRConfigResult::ConfigSyntaxError, { nHead, nLine, 1 }, pDiagnostic );
			}
			for ( uint64_t iByte = nClose + 1; iByte < nEnd; ++iByte ) {
				if ( !sirIniSpace( input.pBytes[iByte] ) ) {
					return sirIniFail( SIRConfigResult::ConfigSyntaxError, { iByte, nLine, 1 }, pDiagnostic );
				}
			}
			memcpy( szSection, input.pBytes + nHead + 1, nLength );
			szSection[nLength] = 0;
			++nLine;
			continue;
		}
		uint64_t nEqual = nHead;
		while ( nEqual < nEnd && input.pBytes[nEqual] != '=' ) {
			++nEqual;
		}
		if ( nEqual == nEnd ) {
			return sirIniFail( SIRConfigResult::ConfigSyntaxError, { nHead, nLine, 1 }, pDiagnostic );
		}
		uint64_t nKeyEnd = nEqual;
		while ( nKeyEnd > nHead && sirIniSpace( input.pBytes[nKeyEnd - 1] ) ) {
			--nKeyEnd;
		}
		const size_t nKeyLen = static_cast<size_t>( nKeyEnd - nHead );
		if ( nKeyLen == 0 || nKeyLen > SIR_INI_MAX_KEY_BYTES ) {
			return sirIniFail( SIRConfigResult::ConfigLimitExceeded, { nHead, nLine, 1 }, pDiagnostic );
		}
		if ( *pCount >= storage.nEntryCapacity || *pCount >= limits.nMaxNodes ) {
			return sirIniFail( SIRConfigResult::ConfigLimitExceeded, { nHead, nLine, 1 }, pDiagnostic );
		}
		SIRIniEntry& entry = storage.pEntries[*pCount];
		entry = {};
		entry.nLine = nLine;
		memcpy( entry.szKey, input.pBytes + nHead, nKeyLen );
		memcpy( entry.szSection, szSection, strlen( szSection ) + 1 );
		for ( uint32_t iPrev = 0; iPrev < *pCount; ++iPrev ) {
			const SIRIniEntry& prev = storage.pEntries[iPrev];
			if ( SIRStringOps::equalsAsciiInsensitive( SIRStringView::fromCString( prev.szKey ), SIRStringView::fromCString( entry.szKey ) ) &&
				 SIRStringOps::equalsAsciiInsensitive( SIRStringView::fromCString( prev.szSection ), SIRStringView::fromCString( entry.szSection ) ) ) {
				return sirIniFail( SIRConfigResult::ConfigDuplicateKey, { nHead, nLine, 1 }, pDiagnostic );
			}
		}
		uint64_t nValueStart = nEqual + 1;
		while ( nValueStart < nEnd && sirIniSpace( input.pBytes[nValueStart] ) ) {
			++nValueStart;
		}
		char *pszValue = storage.pszValues + static_cast<size_t>( *pCount ) * storage.nValueStride;
		uint32_t nBytes = 0;
		if ( nValueStart < nEnd && input.pBytes[nValueStart] == '"' ) {
			entry.bQuoted = true;
			uint64_t iByte = nValueStart + 1;
			bool bClosed = false;
			for ( ; iByte < nEnd; ++iByte ) {
				uint8_t nByte = input.pBytes[iByte];
				if ( nByte == '"' ) {
					bClosed = true;
					++iByte;
					break;
				}
				if ( nByte == '\\' ) {
					if ( ++iByte == nEnd ) {
						return sirIniFail( SIRConfigResult::ConfigSyntaxError, { nStart, nLine, 1 }, pDiagnostic );
					}
					const uint8_t nEscape = input.pBytes[iByte];
					if ( nEscape == 'n' ) {
						nByte = '\n';
					} else if ( nEscape == 'r' ) {
						nByte = '\r';
					} else if ( nEscape == 't' ) {
						nByte = '\t';
					} else if ( nEscape == '"' || nEscape == '\\' ) {
						nByte = nEscape;
					} else {
						return sirIniFail( SIRConfigResult::ConfigSyntaxError, { iByte, nLine, 1 }, pDiagnostic );
					}
				}
				if ( nBytes + 1 >= storage.nValueStride || nBytes + 1 > limits.nMaxScalarBytes ) {
					return sirIniFail( SIRConfigResult::ConfigLimitExceeded, { nStart, nLine, 1 }, pDiagnostic );
				}
				pszValue[nBytes++] = static_cast<char>( nByte );
			}
			if ( !bClosed ) {
				return sirIniFail( SIRConfigResult::ConfigSyntaxError, { nStart, nLine, 1 }, pDiagnostic );
			}
			while ( iByte < nEnd && sirIniSpace( input.pBytes[iByte] ) ) {
				++iByte;
			}
			if ( iByte < nEnd && input.pBytes[iByte] != ';' && input.pBytes[iByte] != '#' ) {
				return sirIniFail( SIRConfigResult::ConfigSyntaxError, { iByte, nLine, 1 }, pDiagnostic );
			}
		} else {
			uint64_t nStop = nValueStart;
			while ( nStop < nEnd && input.pBytes[nStop] != ';' && input.pBytes[nStop] != '#' ) {
				++nStop;
			}
			while ( nStop > nValueStart && sirIniSpace( input.pBytes[nStop - 1] ) ) {
				--nStop;
			}
			if ( nStop - nValueStart >= storage.nValueStride || nStop - nValueStart > limits.nMaxScalarBytes ) {
				return sirIniFail( SIRConfigResult::ConfigLimitExceeded, { nStart, nLine, 1 }, pDiagnostic );
			}
			nBytes = static_cast<uint32_t>( nStop - nValueStart );
			if ( nBytes != 0 ) {
				memcpy( pszValue, input.pBytes + nValueStart, nBytes );
			}
		}
		if ( !SIRStringOps::isValidUtf8( { pszValue, nBytes } ) || SIRStringView( pszValue, nBytes ).contains( '\0' ) ) {
			return sirIniFail( SIRConfigResult::ConfigInvalidEncoding, { nStart, nLine, 1 }, pDiagnostic );
		}
		pszValue[nBytes] = 0;
		entry.pszValue = pszValue;
		entry.nValueBytes = nBytes;
		++*pCount;
		++nLine;
	}
	if ( pDiagnostic != nullptr ) {
		*pDiagnostic = {};
		pDiagnostic->eResult = SIRConfigResult::ConfigOk;
	}
	return SIRConfigResult::ConfigOk;
}

// Writer validates the entire size bound before emitting any bytes to a sink.
static SIRConfigResult sirIniEmit( const SIRConfigSink& sink, const void *pBytes, uint64_t nBytes ) noexcept
{
	return nBytes == 0 ? SIRConfigResult::ConfigOk : sink.pfnWrite( sink.pContext, static_cast<const uint8_t *>( pBytes ), nBytes );
}

SIRConfigResult SIRIniCodec::write( const SIRIniEntry *pEntries, uint32_t nCount, const SIRConfigSink& sink, uint64_t nMaxBytes ) noexcept
{
	if ( sink.pfnWrite == nullptr || ( nCount != 0 && pEntries == nullptr ) || nMaxBytes == 0 ) {
		return SIRConfigResult::ConfigInvalidArgument;
	}
	uint64_t nTotal = 0;
	SIRStringView section{};
	for ( uint32_t i = 0; i < nCount; ++i ) {
		const SIRIniEntry& entry = pEntries[i];
		const size_t nSection = strlen( entry.szSection );
		const size_t nKey = strlen( entry.szKey );
		if ( nSection == 0 || nSection > SIR_INI_MAX_SECTION_BYTES || nKey == 0 || nKey > SIR_INI_MAX_KEY_BYTES ||
			 ( entry.nValueBytes != 0 && entry.pszValue == nullptr ) || !SIRStringOps::isValidUtf8( { entry.pszValue, entry.nValueBytes } ) ||
			 SIRStringView( entry.pszValue, entry.nValueBytes ).contains( '\0' ) ) {
			return SIRConfigResult::ConfigInvalidArgument;
		}
		if ( i > 0 ) {
			const int nCmp = strcmp( pEntries[i - 1].szSection, entry.szSection );
			if ( nCmp > 0 || ( nCmp == 0 && strcmp( pEntries[i - 1].szKey, entry.szKey ) >= 0 ) ) {
				return SIRConfigResult::ConfigDuplicateKey;
			}
		}
		if ( !section.equals( SIRStringView::fromCString( entry.szSection ) ) ) {
			nTotal += nSection + 3;
			section = SIRStringView::fromCString( entry.szSection );
		}
		nTotal += nKey + 6;
		for ( uint32_t j = 0; j < entry.nValueBytes; ++j ) {
			const uint8_t nByte = static_cast<uint8_t>( entry.pszValue[j] );
			nTotal += nByte == '\n' || nByte == '\r' || nByte == '\t' || nByte == '\\' || nByte == '"' ? 2 : 1;
		}
		if ( nTotal > nMaxBytes ) {
			return SIRConfigResult::ConfigLimitExceeded;
		}
	}
	section = {};
	for ( uint32_t i = 0; i < nCount; ++i ) {
		const SIRIniEntry& entry = pEntries[i];
		if ( !section.equals( SIRStringView::fromCString( entry.szSection ) ) ) {
			if ( sirIniEmit( sink, "[", 1 ) != SIRConfigResult::ConfigOk ||
				 sirIniEmit( sink, entry.szSection, strlen( entry.szSection ) ) != SIRConfigResult::ConfigOk ||
				 sirIniEmit( sink, "]\n", 2 ) != SIRConfigResult::ConfigOk ) {
				return SIRConfigResult::ConfigIoError;
			}
			section = SIRStringView::fromCString( entry.szSection );
		}
		if ( sirIniEmit( sink, entry.szKey, strlen( entry.szKey ) ) != SIRConfigResult::ConfigOk ||
			 sirIniEmit( sink, " = \"", 4 ) != SIRConfigResult::ConfigOk ) {
			return SIRConfigResult::ConfigIoError;
		}
		for ( uint32_t j = 0; j < entry.nValueBytes; ++j ) {
			const char nByte = entry.pszValue[j];
			char szEscape[2] = { '\\', 0 };
			if ( nByte == '\n' ) {
				szEscape[1] = 'n';
			} else if ( nByte == '\r' ) {
				szEscape[1] = 'r';
			} else if ( nByte == '\t' ) {
				szEscape[1] = 't';
			} else if ( nByte == '\\' || nByte == '"' ) {
				szEscape[1] = nByte;
			}
			if ( szEscape[1] != 0 ) {
				if ( sirIniEmit( sink, szEscape, 2 ) != SIRConfigResult::ConfigOk ) {
					return SIRConfigResult::ConfigIoError;
				}
			} else if ( sirIniEmit( sink, &nByte, 1 ) != SIRConfigResult::ConfigOk ) {
				return SIRConfigResult::ConfigIoError;
			}
		}
		if ( sirIniEmit( sink, "\"\n", 2 ) != SIRConfigResult::ConfigOk ) {
			return SIRConfigResult::ConfigIoError;
		}
	}
	return SIRConfigResult::ConfigOk;
}
