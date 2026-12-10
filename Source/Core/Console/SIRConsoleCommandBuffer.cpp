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

#include <Core/Console/SIRConsoleCommandBuffer.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>

using ConsoleResult = SIRConsoleResult;

static bool isHorizontalSpace( char nChar ) noexcept
{
	return nChar == ' ' || nChar == '\t';
}

static bool isLineBreak( char nChar ) noexcept
{
	return nChar == '\r' || nChar == '\n';
}

// At token boundaries only. URI slashes and quoted slashes are ordinary bytes.
static ConsoleResult skipComment( SIRStringView text, uint32_t& iCursor ) noexcept
{
	if ( text.size() - iCursor < 2 || text[iCursor] != '/' ) {
		return ConsoleResult::ConsoleOk;
	}
	const char nNext = text[iCursor + 1];
	if ( nNext == '/' ) {
		iCursor += 2;
		while ( iCursor < text.size() && !isLineBreak( text[iCursor] ) ) {
			++iCursor;
		}
	} else if ( nNext == '*' ) {
		iCursor += 2;
		while ( text.size() - iCursor >= 2 ) {
			if ( text[iCursor] == '*' && text[iCursor + 1] == '/' ) {
				iCursor += 2;
				return ConsoleResult::ConsoleOk;
			}
			++iCursor;
		}
		return ConsoleResult::ConsoleInvalid;
	}
	return ConsoleResult::ConsoleOk;
}

ConsoleResult SIRConsoleCommandBuffer::nextStatement( SIRStringView text, uint32_t& iCursor, SIRStringView& rStatement ) noexcept
{
	rStatement = {};
	while ( iCursor < text.size() ) {
		const uint32_t iStart = iCursor;
		bool bQuoted = false;
		bool bBoundary = true;
		bool bContent = false;
		while ( iCursor < text.size() ) {
			const char nChar = text[iCursor];
			if ( bQuoted ) {
				if ( isLineBreak( nChar ) ) {
					return ConsoleResult::ConsoleInvalid;
				}
				if ( nChar == '\\' && text.size() - iCursor >= 2 ) {
					const char nNext = text[iCursor + 1];
					if ( nNext == '"' || nNext == '\\' ) {
						iCursor += 2;
						continue;
					}
				}
				if ( nChar == '"' ) {
					bQuoted = false;
				}
				++iCursor;
				continue;
			}
			if ( nChar == ';' || isLineBreak( nChar ) ) {
				break;
			}
			if ( bBoundary && nChar == '/' ) {
				const uint32_t iBefore = iCursor;
				const ConsoleResult eResult = skipComment( text, iCursor );
				if ( eResult != ConsoleResult::ConsoleOk ) {
					return eResult;
				}
				if ( iCursor != iBefore ) {
					continue;
				}
			}
			bBoundary = isHorizontalSpace( nChar );
			if ( !bBoundary ) {
				bContent = true;
				bQuoted = nChar == '"';
			}
			++iCursor;
		}
		if ( bQuoted ) {
			return ConsoleResult::ConsoleInvalid;
		}
		const uint32_t nBytes = iCursor - iStart;
		if ( iCursor < text.size() ) {
			++iCursor;
		}
		if ( bContent ) {
			rStatement = SIRStringView( text.data() + iStart, nBytes );
			return ConsoleResult::ConsoleOk;
		}
	}
	return ConsoleResult::ConsoleOk;
}

// The input is validated statement storage. Plain tokens need no copying;
// decode quoted/escaped portions in place without changing subsequent tokens.
ConsoleResult SIRConsoleCommandBuffer::tokenize( SIRSpan<char> text, SIRSpan<SIRStringView> tokens, uint32_t& nTokens ) noexcept
{
	nTokens = 0;
	const SIRStringView source( text.data(), text.size() );
	uint32_t iRead = 0;
	while ( iRead < text.size() ) {
		if ( isHorizontalSpace( text[iRead] ) ) {
			++iRead;
			continue;
		}
		const uint32_t iBefore = iRead;
		const ConsoleResult eResult = skipComment( source, iRead );
		if ( eResult != ConsoleResult::ConsoleOk ) {
			return eResult;
		}
		if ( iRead != iBefore ) {
			continue;
		}
		if ( nTokens == tokens.size() ) {
			return ConsoleResult::ConsoleCapacity;
		}
		const uint32_t iStart = iRead;
		while ( iRead < text.size() && !isHorizontalSpace( text[iRead] ) && text[iRead] != '"' ) {
			++iRead;
		}
		uint32_t iWrite = iRead;
		if ( iRead < text.size() && text[iRead] == '"' ) {
			bool bQuoted = false;
			while ( iRead < text.size() ) {
				const char nChar = text[iRead];
				if ( !bQuoted && isHorizontalSpace( nChar ) ) {
					break;
				}
				++iRead;
				if ( nChar == '"' ) {
					bQuoted = !bQuoted;
					continue;
				}
				if ( bQuoted && nChar == '\\' && iRead < text.size() ) {
					const char nNext = text[iRead];
					if ( nNext == '"' || nNext == '\\' ) {
						text[iWrite++] = nNext;
						++iRead;
						continue;
					}
				}
				text[iWrite++] = nChar;
			}
		}
		tokens[nTokens++] = SIRStringView( text.data() + iStart, iWrite - iStart );
	}
	return ConsoleResult::ConsoleOk;
}

bool SIRConsoleCommandBuffer::initialize( uint32_t nCapacity, const SIRContainerAllocator *pAllocator ) noexcept
{
	shutdown();
	m_Bytes = SIRVector<char>( pAllocator );
	return nCapacity > sizeof( SIRConsoleCommandRecord ) && nCapacity <= UINT32_MAX / 2U && m_Bytes.resize( nCapacity );
}

void SIRConsoleCommandBuffer::startAccepting( void ) noexcept
{
	SIRScopedLock<SIRMutex> lock( m_Mutex );
	m_bAccepting = true;
}

void SIRConsoleCommandBuffer::stopAccepting( void ) noexcept
{
	SIRScopedLock<SIRMutex> lock( m_Mutex );
	m_bAccepting = false;
}

void SIRConsoleCommandBuffer::shutdown( void ) noexcept
{
	SIRScopedLock<SIRMutex> lock( m_Mutex );
	m_bAccepting = false;
	m_iHead.store( 0, std::memory_order_relaxed );
	m_iTail.store( 0, std::memory_order_relaxed );
	m_Bytes = SIRVector<char>( nullptr );
}

uint32_t SIRConsoleCommandBuffer::advance( uint32_t iOffset, uint32_t nBytes ) const noexcept
{
	const uint32_t nRemaining = m_Bytes.size() - iOffset;
	return nBytes >= nRemaining ? nBytes - nRemaining : iOffset + nBytes;
}

uint32_t SIRConsoleCommandBuffer::advancePosition( uint32_t iPosition, uint32_t nBytes ) const noexcept
{
	const uint32_t nRemaining = 2U * m_Bytes.size() - iPosition;
	return nBytes >= nRemaining ? nBytes - nRemaining : iPosition + nBytes;
}

uint32_t SIRConsoleCommandBuffer::physicalOffset( uint32_t iPosition ) const noexcept
{
	return iPosition >= m_Bytes.size() ? iPosition - m_Bytes.size() : iPosition;
}

uint32_t SIRConsoleCommandBuffer::usedBytes( uint32_t iHead, uint32_t iTail ) const noexcept
{
	return iTail >= iHead ? iTail - iHead : 2U * m_Bytes.size() - ( iHead - iTail );
}

uint32_t SIRConsoleCommandBuffer::write( uint32_t iOffset, const void *pData, uint32_t nBytes ) noexcept
{
	const uint32_t nRemaining = m_Bytes.size() - iOffset;
	const uint32_t nFirst = nBytes < nRemaining ? nBytes : nRemaining;
	memcpy( m_Bytes.data() + iOffset, pData, nFirst );
	if ( nFirst < nBytes ) {
		memcpy( m_Bytes.data(), static_cast<const char *>( pData ) + nFirst, nBytes - nFirst );
	}
	return advance( iOffset, nBytes );
}

uint32_t SIRConsoleCommandBuffer::read( uint32_t iOffset, void *pData, uint32_t nBytes ) const noexcept
{
	const uint32_t nRemaining = m_Bytes.size() - iOffset;
	const uint32_t nFirst = nBytes < nRemaining ? nBytes : nRemaining;
	memcpy( pData, m_Bytes.data() + iOffset, nFirst );
	if ( nFirst < nBytes ) {
		memcpy( static_cast<char *>( pData ) + nFirst, m_Bytes.data(), nBytes - nFirst );
	}
	return advance( iOffset, nBytes );
}

ConsoleResult SIRConsoleCommandBuffer::append( SIRStringView text, const SIRConsoleCommandRecord& rRecord, uint32_t nMaxStatementBytes ) noexcept
{
	return enqueue( text, rRecord, nMaxStatementBytes, false );
}

ConsoleResult SIRConsoleCommandBuffer::insert( SIRStringView text, const SIRConsoleCommandRecord& rRecord, uint32_t nMaxStatementBytes ) noexcept
{
	return enqueue( text, rRecord, nMaxStatementBytes, true );
}

ConsoleResult SIRConsoleCommandBuffer::enqueue( SIRStringView text, const SIRConsoleCommandRecord& rRecord, uint32_t nMaxStatementBytes, bool bFront ) noexcept
{
	if ( !text.empty() && ( !text.data() || memchr( text.data(), 0, text.size() ) ) ) {
		return ConsoleResult::ConsoleInvalid;
	}
	// Cache statement boundaries for normal batches. Very long scripts replay
	// only the uncached suffix after the complete batch has passed preflight.
	constexpr uint32_t CACHED_STATEMENTS = 64;
	struct StatementRange
	{
		uint32_t iOffset;
		uint32_t nBytes;
	};
	StatementRange szStatements[CACHED_STATEMENTS];
	uint32_t nCached = 0;
	uint32_t iReplayCursor = 0;
	uint64_t nRequired = 0;
	uint32_t iCursor = 0;
	SIRStringView statement;
	while ( iCursor < text.size() ) {
		const ConsoleResult eResult = nextStatement( text, iCursor, statement );
		if ( eResult != ConsoleResult::ConsoleOk ) {
			return eResult;
		}
		if ( statement.size() > nMaxStatementBytes ) {
			return ConsoleResult::ConsoleCapacity;
		}
		if ( !statement.empty() ) {
			nRequired += sizeof( SIRConsoleCommandRecord ) + uint64_t( statement.size() );
			if ( nCached < CACHED_STATEMENTS ) {
				szStatements[nCached++] = { static_cast<uint32_t>( statement.data() - text.data() ), statement.size() };
				iReplayCursor = iCursor;
			}
		}
	}

	SIRScopedLock<SIRMutex> lock( m_Mutex );
	if ( !m_bAccepting ) {
		return ConsoleResult::ConsoleNotReady;
	}
	const uint32_t iHead = m_iHead.load( std::memory_order_acquire );
	const uint32_t iTail = m_iTail.load( std::memory_order_relaxed );
	if ( nRequired > m_Bytes.size() - usedBytes( iHead, iTail ) ) {
		return ConsoleResult::ConsoleQueueFull;
	}
	const uint32_t nBytes = static_cast<uint32_t>( nRequired );
	if ( nBytes == 0 ) {
		return ConsoleResult::ConsoleOk;
	}
	const uint32_t iBegin = bFront ? advancePosition( iHead, 2U * m_Bytes.size() - nBytes ) : iTail;
	uint32_t iWrite = physicalOffset( iBegin );
	for ( uint32_t iStatement = 0; iStatement < nCached; ++iStatement ) {
		SIRConsoleCommandRecord record = rRecord;
		record.nBytes = szStatements[iStatement].nBytes;
		iWrite = write( iWrite, &record, sizeof( record ) );
		iWrite = write( iWrite, text.data() + szStatements[iStatement].iOffset, record.nBytes );
	}
	iCursor = iReplayCursor;
	while ( iCursor < text.size() ) {
		static_cast<void>( nextStatement( text, iCursor, statement ) );
		if ( statement.empty() ) {
			continue;
		}
		SIRConsoleCommandRecord record = rRecord;
		record.nBytes = statement.size();
		iWrite = write( iWrite, &record, sizeof( record ) );
		iWrite = write( iWrite, statement.data(), record.nBytes );
	}
	if ( bFront ) {
		// Insert is a consumer-only operation, serialized against append.
		m_iHead.store( iBegin, std::memory_order_release );
	} else {
		m_iTail.store( advancePosition( iTail, nBytes ), std::memory_order_release );
	}
	return ConsoleResult::ConsoleOk;
}

bool SIRConsoleCommandBuffer::pop( SIRSpan<char> scratch, SIRConsoleCommandRecord& rRecord ) noexcept
{
	const uint32_t iHead = m_iHead.load( std::memory_order_relaxed );
	if ( iHead == m_iTail.load( std::memory_order_acquire ) ) {
		return false;
	}
	const uint32_t iText = read( physicalOffset( iHead ), &rRecord, sizeof( rRecord ) );
	assert( rRecord.nBytes <= scratch.size() );
	static_cast<void>( read( iText, scratch.data(), rRecord.nBytes ) );
	// A producer may reuse the consumed bytes only after this release.
	m_iHead.store( advancePosition( iHead, sizeof( rRecord ) + rRecord.nBytes ), std::memory_order_release );
	return true;
}
