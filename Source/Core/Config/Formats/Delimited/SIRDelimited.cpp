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

#include <Core/Config/Formats/Delimited/SIRDelimited.h>
#include <limits.h>
#include <string.h>

SIRDelimitedReader::SIRDelimitedReader( void ) noexcept
	: m_pAllocator( nullptr ),
	  m_Limits{},
	  m_Options{},
	  m_Input{},
	  m_Source{},
	  m_pRowBytes( nullptr ),
	  m_pFields( nullptr ),
	  m_nRowCapacity( 0 ),
	  m_nFieldCapacity( 0 ),
	  m_nRowBytes( 0 ),
	  m_nFields( 0 ),
	  m_nFieldStart( 0 ),
	  m_nRows( 0 ),
	  m_nOffset( 0 ),
	  m_nFetched( 0 ),
	  m_nLine( 1 ),
	  m_nColumn( 1 ),
	  m_nChunkStart( 0 ),
	  m_nChunkLength( 0 ),
	  m_eState( SIRDelimitedState::DelimitedStart ),
	  m_eFailure( SIRConfigResult::ConfigOk ),
	  m_bOpened( false ),
	  m_bStreaming( false ),
	  m_bEnd( false ),
	  m_bRowStarted( false ),
	  m_bSkipLF( false ),
	  m_bPrevCR( false ),
	  m_szChunk{}
{
}

SIRDelimitedReader::~SIRDelimitedReader( void ) noexcept
{
	close();
}

bool SIRDelimitedReader::validOptions( const SIRDelimitedOptions& options ) const noexcept
{
	return options.nDelimiter != '\r' && options.nDelimiter != '\n' && options.nDelimiter != options.nQuote && options.nQuote != '\r' && options.nQuote != '\n';
}

bool SIRDelimitedReader::bindWorkspace( uint8_t *pRow, uint32_t nRowBytes, SIRDelimitedField *pFields, uint32_t nFields ) noexcept
{
	if ( m_bOpened || !pRow || !pFields || nRowBytes == 0 || nFields == 0 ) {
		return false;
	}
	m_pRowBytes = pRow;
	m_pFields = pFields;
	m_nRowCapacity = nRowBytes;
	m_nFieldCapacity = nFields;
	m_bBorrowedWorkspace = true;
	return true;
}

SIRConfigResult SIRDelimitedReader::openCommon( const SIRConfigParseContext& context, const SIRDelimitedOptions& options ) noexcept
{
	if ( m_bOpened || !validOptions( options ) ||
		 ( !m_bBorrowedWorkspace && ( context.pScratchAllocator == nullptr || context.pScratchAllocator->pfnAllocate == nullptr ||
										context.pScratchAllocator->pfnDeallocate == nullptr ) ) ) {
		return SIRConfigResult::ConfigInvalidArgument;
	}

	const SIRConfigLimits& limits = context.limits;
	if ( limits.nMaxInputBytes == 0 || limits.nMaxScratchLiveBytes == 0 || limits.nMaxScalarBytes == 0 || limits.nMaxRowBytes == 0 || limits.nMaxColumns == 0 ||
		 limits.nMaxRows == 0 ) {
		return SIRConfigResult::ConfigInvalidArgument;
	}

	if ( m_bBorrowedWorkspace && ( m_nRowCapacity < limits.nMaxRowBytes || m_nFieldCapacity < limits.nMaxColumns ||
									 uint64_t( limits.nMaxColumns ) * sizeof( SIRDelimitedField ) + limits.nMaxRowBytes > limits.nMaxScratchLiveBytes ) ) {
		return SIRConfigResult::ConfigLimitExceeded;
	}
	m_pAllocator = m_bBorrowedWorkspace ? nullptr : context.pScratchAllocator;
	m_Limits = limits;
	m_Options = options;
	m_bOpened = true;
	return SIRConfigResult::ConfigOk;
}

SIRConfigResult SIRDelimitedReader::openBuffer( const SIRConfigInput& input, const SIRConfigParseContext& context, const SIRDelimitedOptions& options ) noexcept
{
	if ( input.nBytes != 0 && input.pBytes == nullptr ) {
		return SIRConfigResult::ConfigInvalidArgument;
	}
	if ( input.nBytes > context.limits.nMaxInputBytes ) {
		return SIRConfigResult::ConfigLimitExceeded;
	}

	SIRConfigResult eResult = openCommon( context, options );
	if ( eResult != SIRConfigResult::ConfigOk ) {
		return eResult;
	}

	m_Input = input;
	m_nFetched = input.nBytes;
	return SIRConfigResult::ConfigOk;
}

SIRConfigResult SIRDelimitedReader::openStream(
	const SIRConfigSource& source,
	const SIRConfigParseContext& context,
	const SIRDelimitedOptions& options
) noexcept
{
	if ( source.pfnRead == nullptr ) {
		return SIRConfigResult::ConfigInvalidArgument;
	}

	SIRConfigResult eResult = openCommon( context, options );
	if ( eResult != SIRConfigResult::ConfigOk ) {
		return eResult;
	}

	m_Source = source;
	m_bStreaming = true;
	return SIRConfigResult::ConfigOk;
}

void SIRDelimitedReader::close( void ) noexcept
{
	if ( m_pAllocator != nullptr ) {
		if ( m_pRowBytes != nullptr ) {
			m_pAllocator->pfnDeallocate( m_pAllocator->pContext, m_pRowBytes, m_nRowCapacity, alignof( uint8_t ) );
		}
		if ( m_pFields != nullptr ) {
			m_pAllocator->pfnDeallocate(
				m_pAllocator->pContext, m_pFields, static_cast<size_t>( m_nFieldCapacity * sizeof( SIRDelimitedField ) ), alignof( SIRDelimitedField )
			);
		}
	}

	m_bBorrowedWorkspace = false;
	m_pAllocator = nullptr;
	m_pRowBytes = nullptr;
	m_pFields = nullptr;
	m_nRowCapacity = 0;
	m_nFieldCapacity = 0;
	m_bOpened = false;
	m_bStreaming = false;
	m_bEnd = false;
	m_bRowStarted = false;
	m_bSkipLF = false;
	m_bPrevCR = false;
	m_Input = {};
	m_Source = {};
	m_nRowBytes = 0;
	m_nFields = 0;
	m_nFieldStart = 0;
	m_nRows = 0;
	m_nOffset = 0;
	m_nFetched = 0;
	m_nLine = 1;
	m_nColumn = 1;
	m_nChunkStart = 0;
	m_nChunkLength = 0;
	m_eState = SIRDelimitedState::DelimitedStart;
	m_eFailure = SIRConfigResult::ConfigOk;
}

SIRConfigResult SIRDelimitedReader::readByte( uint8_t *pByte, bool *pEnd ) noexcept
{
	*pEnd = false;
	if ( !m_bStreaming ) {
		if ( m_nOffset == m_Input.nBytes ) {
			*pEnd = true;
			return SIRConfigResult::ConfigOk;
		}
		*pByte = m_Input.pBytes[m_nOffset++];
	} else {
		if ( m_nChunkStart == m_nChunkLength ) {
			if ( m_bEnd ) {
				*pEnd = true;
				return SIRConfigResult::ConfigOk;
			}
			uint64_t nRead = 0;
			SIRConfigResult eResult = m_Source.pfnRead( m_Source.pContext, m_szChunk, sizeof( m_szChunk ), &nRead );
			if ( eResult == SIRConfigResult::ConfigEnd ) {
				if ( nRead != 0 ) {
					return SIRConfigResult::ConfigIoError;
				}
				m_bEnd = true;
				*pEnd = true;
				return SIRConfigResult::ConfigOk;
			}
			if ( eResult != SIRConfigResult::ConfigOk ) {
				return eResult;
			}
			if ( nRead == 0 || nRead > sizeof( m_szChunk ) ) {
				return SIRConfigResult::ConfigIoError;
			}
			if ( nRead > m_Limits.nMaxInputBytes - m_nFetched ) {
				return SIRConfigResult::ConfigLimitExceeded;
			}
			m_nFetched += nRead;
			m_nChunkLength = static_cast<uint32_t>( nRead );
			m_nChunkStart = 0;
		}
		*pByte = m_szChunk[m_nChunkStart++];
		++m_nOffset;
	}

	if ( *pByte == '\r' ) {
		++m_nLine;
		m_nColumn = 1;
	} else if ( *pByte == '\n' ) {
		if ( !m_bPrevCR ) {
			++m_nLine;
		}
		m_nColumn = 1;
	} else {
		++m_nColumn;
	}
	m_bPrevCR = *pByte == '\r';
	return SIRConfigResult::ConfigOk;
}

SIRConfigResult SIRDelimitedReader::appendByte( uint8_t nByte ) noexcept
{
	if ( m_nRowBytes >= m_Limits.nMaxRowBytes ) {
		return SIRConfigResult::ConfigLimitExceeded;
	}
	if ( m_nRowBytes - m_nFieldStart >= m_Limits.nMaxScalarBytes ) {
		return SIRConfigResult::ConfigLimitExceeded;
	}

	if ( m_nRowBytes == m_nRowCapacity ) {
		const uint32_t nLimit = m_Limits.nMaxRowBytes;
		const uint32_t nCapacity = m_nRowCapacity == 0 ? 64 : ( m_nRowCapacity > UINT32_MAX / 2 ? UINT32_MAX : m_nRowCapacity * 2 );
		const uint32_t nNext = nCapacity > nLimit ? nLimit : nCapacity;
		if ( nNext <= m_nRowCapacity ) {
			return SIRConfigResult::ConfigLimitExceeded;
		}
		uint8_t *pNext = static_cast<uint8_t *>( m_pAllocator->pfnAllocate( m_pAllocator->pContext, nNext, alignof( uint8_t ) ) );
		if ( pNext == nullptr ) {
			return SIRConfigResult::ConfigOutOfMemory;
		}
		if ( m_nRowBytes != 0 ) {
			memcpy( pNext, m_pRowBytes, m_nRowBytes );
		}
		if ( m_pRowBytes != nullptr ) {
			m_pAllocator->pfnDeallocate( m_pAllocator->pContext, m_pRowBytes, m_nRowCapacity, alignof( uint8_t ) );
		}
		m_pRowBytes = pNext;
		m_nRowCapacity = nNext;
	}

	m_pRowBytes[m_nRowBytes++] = nByte;
	return SIRConfigResult::ConfigOk;
}

SIRConfigResult SIRDelimitedReader::completeField( void ) noexcept
{
	if ( m_nFields >= m_Limits.nMaxColumns ) {
		return SIRConfigResult::ConfigLimitExceeded;
	}

	if ( m_nFields == m_nFieldCapacity ) {
		const uint32_t nCapacity = m_nFieldCapacity == 0 ? 8 : ( m_nFieldCapacity > UINT32_MAX / 2 ? UINT32_MAX : m_nFieldCapacity * 2 );
		const uint32_t nNext = nCapacity > m_Limits.nMaxColumns ? m_Limits.nMaxColumns : nCapacity;
		if ( nNext <= m_nFieldCapacity || static_cast<size_t>( nNext ) > SIZE_MAX / sizeof( SIRDelimitedField ) ) {
			return SIRConfigResult::ConfigLimitExceeded;
		}
		const size_t nBytes = static_cast<size_t>( nNext * sizeof( SIRDelimitedField ) );
		SIRDelimitedField *pNext =
			static_cast<SIRDelimitedField *>( m_pAllocator->pfnAllocate( m_pAllocator->pContext, nBytes, alignof( SIRDelimitedField ) ) );
		if ( pNext == nullptr ) {
			return SIRConfigResult::ConfigOutOfMemory;
		}
		if ( m_nFields != 0 ) {
			memcpy( pNext, m_pFields, static_cast<size_t>( m_nFields * sizeof( SIRDelimitedField ) ) );
		}
		if ( m_pFields != nullptr ) {
			m_pAllocator->pfnDeallocate(
				m_pAllocator->pContext, m_pFields, static_cast<size_t>( m_nFieldCapacity * sizeof( SIRDelimitedField ) ), alignof( SIRDelimitedField )
			);
		}
		m_pFields = pNext;
		m_nFieldCapacity = nNext;
	}

	SIRDelimitedField& field = m_pFields[m_nFields++];
	field.nOffset = m_nFieldStart;
	field.value = { nullptr, m_nRowBytes - m_nFieldStart };
	m_nFieldStart = m_nRowBytes;
	return SIRConfigResult::ConfigOk;
}

SIRConfigResult SIRDelimitedReader::completeRow( SIRDelimitedRowView *pRow ) noexcept
{
	if ( m_nRows >= m_Limits.nMaxRows ) {
		return SIRConfigResult::ConfigLimitExceeded;
	}
	for ( uint32_t iField = 0; iField < m_nFields; ++iField ) {
		SIRDelimitedField& field = m_pFields[iField];
		field.value = m_pRowBytes == nullptr ? SIRStringView( "" ) : SIRStringView::fromBytes( m_pRowBytes + field.nOffset, field.value.getSize() );
	}
	pRow->pFields = m_pFields;
	pRow->nFields = m_nFields;
	++m_nRows;
	return SIRConfigResult::ConfigOk;
}

SIRConfigResult SIRDelimitedReader::fail( SIRConfigResult eResult, SIRConfigDiagnostic *pDiagnostic ) noexcept
{
	if ( eResult != SIRConfigResult::ConfigOk && eResult != SIRConfigResult::ConfigEnd ) {
		m_eFailure = eResult;
	}
	if ( pDiagnostic != nullptr ) {
		pDiagnostic->eResult = eResult;
		pDiagnostic->nByteOffset = m_nOffset;
		pDiagnostic->nLine = m_nLine;
		pDiagnostic->nColumn = m_nColumn;
		pDiagnostic->nSourceId = 0;
		pDiagnostic->nFormatErrorCode = static_cast<uint32_t>( m_eState );
	}
	return eResult;
}

SIRConfigResult SIRDelimitedReader::nextRow( SIRDelimitedRowView *pRow, SIRConfigDiagnostic *pDiagnostic ) noexcept
{
	if ( !m_bOpened || pRow == nullptr ) {
		return SIRConfigResult::ConfigInvalidArgument;
	}
	pRow->pFields = nullptr;
	pRow->nFields = 0;
	if ( m_eFailure != SIRConfigResult::ConfigOk ) {
		return fail( m_eFailure, pDiagnostic );
	}
	if ( m_bEnd && m_nChunkStart == m_nChunkLength ) {
		return fail( SIRConfigResult::ConfigEnd, pDiagnostic );
	}

	m_nRowBytes = 0;
	m_nFields = 0;
	m_nFieldStart = 0;
	m_eState = SIRDelimitedState::DelimitedStart;
	m_bRowStarted = false;

	for ( ;; ) {
		uint8_t nByte = 0;
		bool bEnd = false;
		SIRConfigResult eResult = readByte( &nByte, &bEnd );
		if ( eResult != SIRConfigResult::ConfigOk ) {
			return fail( eResult, pDiagnostic );
		}
		if ( bEnd ) {
			if ( m_eState == SIRDelimitedState::DelimitedQuoted ) {
				return fail( SIRConfigResult::ConfigSyntaxError, pDiagnostic );
			}
			if ( !m_bRowStarted ) {
				return fail( SIRConfigResult::ConfigEnd, pDiagnostic );
			}
			eResult = completeField();
			if ( eResult == SIRConfigResult::ConfigOk ) {
				eResult = completeRow( pRow );
			}
			return fail( eResult, pDiagnostic );
		}

		if ( m_bSkipLF ) {
			m_bSkipLF = false;
			if ( nByte == '\n' ) {
				continue;
			}
		}
		m_bRowStarted = true;
		if ( m_eState == SIRDelimitedState::DelimitedQuoted ) {
			if ( nByte == m_Options.nQuote ) {
				m_eState = SIRDelimitedState::DelimitedAfterQuote;
			} else {
				eResult = appendByte( nByte );
			}
		} else if ( m_eState == SIRDelimitedState::DelimitedAfterQuote ) {
			if ( nByte == m_Options.nQuote ) {
				eResult = appendByte( nByte );
				m_eState = SIRDelimitedState::DelimitedQuoted;
			} else if ( nByte != m_Options.nDelimiter && nByte != '\n' && nByte != '\r' ) {
				eResult = SIRConfigResult::ConfigSyntaxError;
			}
		} else if ( nByte == m_Options.nQuote && m_eState == SIRDelimitedState::DelimitedStart ) {
			m_eState = SIRDelimitedState::DelimitedQuoted;
		} else if ( nByte == m_Options.nQuote && m_Options.bStrictQuotes ) {
			eResult = SIRConfigResult::ConfigSyntaxError;
		} else if ( nByte != m_Options.nDelimiter && nByte != '\n' && nByte != '\r' ) {
			eResult = appendByte( nByte );
			m_eState = SIRDelimitedState::DelimitedUnquoted;
		}

		if ( eResult != SIRConfigResult::ConfigOk ) {
			return fail( eResult, pDiagnostic );
		}
		if ( m_eState != SIRDelimitedState::DelimitedQuoted ) {
			if ( nByte == m_Options.nDelimiter || nByte == '\n' || nByte == '\r' ) {
				eResult = completeField();
				if ( eResult != SIRConfigResult::ConfigOk ) {
					return fail( eResult, pDiagnostic );
				}
				m_eState = SIRDelimitedState::DelimitedStart;
				if ( nByte == '\n' || nByte == '\r' ) {
					m_bSkipLF = nByte == '\r';
					return fail( completeRow( pRow ), pDiagnostic );
				}
			}
		}
	}
}

SIRDelimitedWriter::SIRDelimitedWriter( void ) noexcept
	: m_Sink{},
	  m_Limits{},
	  m_Options{},
	  m_nOutputBytes( 0 ),
	  m_nRows( 0 ),
	  m_eFailure( SIRConfigResult::ConfigOk ),
	  m_bOpened( false )
{
}

SIRConfigResult SIRDelimitedWriter::open( const SIRConfigSink& sink, const SIRConfigParseContext& context, const SIRDelimitedOptions& options ) noexcept
{
	if ( m_bOpened || sink.pfnWrite == nullptr || context.limits.nMaxOutputBytes == 0 || context.limits.nMaxRows == 0 || context.limits.nMaxColumns == 0 ||
		 context.limits.nMaxScalarBytes == 0 || context.limits.nMaxRowBytes == 0 || options.nDelimiter == options.nQuote || options.nDelimiter == '\n' ||
		 options.nDelimiter == '\r' || options.nQuote == '\n' || options.nQuote == '\r' ) {
		return SIRConfigResult::ConfigInvalidArgument;
	}
	m_Sink = sink;
	m_Limits = context.limits;
	m_Options = options;
	m_bOpened = true;
	return SIRConfigResult::ConfigOk;
}

bool SIRDelimitedWriter::needsQuote( const SIRStringView& field ) const noexcept
{
	for ( uint32_t iByte = 0; iByte < field.getSize(); ++iByte ) {
		const uint8_t nByte = static_cast<uint8_t>( field.getData()[iByte] );
		if ( nByte == m_Options.nQuote || nByte == m_Options.nDelimiter || nByte == '\r' || nByte == '\n' ) {
			return true;
		}
	}
	return false;
}

SIRConfigResult SIRDelimitedWriter::computeRowBytes( const SIRStringView *pFields, uint32_t nFieldCount, uint64_t *pBytes ) const noexcept
{
	if ( nFieldCount == 0 || nFieldCount > m_Limits.nMaxColumns || pFields == nullptr ) {
		return SIRConfigResult::ConfigInvalidArgument;
	}
	uint64_t nTotal = static_cast<uint64_t>( nFieldCount - 1 ) + ( m_Options.bWriteCRLF ? 2u : 1u );
	for ( uint32_t iField = 0; iField < nFieldCount; ++iField ) {
		const SIRStringView& field = pFields[iField];
		if ( ( field.getData() == nullptr && field.getSize() != 0 ) || field.getSize() > m_Limits.nMaxScalarBytes ) {
			return SIRConfigResult::ConfigInvalidArgument;
		}
		const bool bQuoted = needsQuote( field );
		uint64_t nRequired = field.getSize() + ( bQuoted ? 2u : 0u );
		if ( bQuoted ) {
			for ( uint32_t iByte = 0; iByte < field.getSize(); ++iByte ) {
				if ( static_cast<uint8_t>( field.getData()[iByte] ) == m_Options.nQuote ) {
					++nRequired;
				}
			}
		}
		if ( nTotal > std::numeric_limits<uint64_t>::max() - nRequired ) {
			return SIRConfigResult::ConfigLimitExceeded;
		}
		nTotal += nRequired;
	}
	if ( nTotal > m_Limits.nMaxRowBytes ) {
		return SIRConfigResult::ConfigLimitExceeded;
	}
	*pBytes = nTotal;
	return SIRConfigResult::ConfigOk;
}

SIRConfigResult SIRDelimitedWriter::writeSpan( const uint8_t *pBytes, uint64_t nBytes ) noexcept
{
	if ( nBytes == 0 ) {
		return SIRConfigResult::ConfigOk;
	}
	SIRConfigResult eResult = m_Sink.pfnWrite( m_Sink.pContext, pBytes, nBytes );
	if ( eResult != SIRConfigResult::ConfigOk ) {
		m_eFailure = eResult;
		return eResult;
	}
	m_nOutputBytes += nBytes;
	return SIRConfigResult::ConfigOk;
}

SIRConfigResult SIRDelimitedWriter::writeByte( uint8_t nByte ) noexcept
{
	return writeSpan( &nByte, 1 );
}

SIRConfigResult SIRDelimitedWriter::writeRow( const SIRStringView *pFields, uint32_t nFieldCount ) noexcept
{
	if ( !m_bOpened ) {
		return SIRConfigResult::ConfigInvalidArgument;
	}
	if ( m_eFailure != SIRConfigResult::ConfigOk ) {
		return m_eFailure;
	}
	if ( m_nRows >= m_Limits.nMaxRows ) {
		return SIRConfigResult::ConfigLimitExceeded;
	}

	uint64_t nRequired = 0;
	SIRConfigResult eResult = computeRowBytes( pFields, nFieldCount, &nRequired );
	if ( eResult != SIRConfigResult::ConfigOk ) {
		return eResult;
	}
	if ( nRequired > m_Limits.nMaxOutputBytes - m_nOutputBytes ) {
		return SIRConfigResult::ConfigLimitExceeded;
	}

	for ( uint32_t iField = 0; iField < nFieldCount; ++iField ) {
		if ( iField != 0 ) {
			eResult = writeByte( m_Options.nDelimiter );
			if ( eResult != SIRConfigResult::ConfigOk ) {
				return eResult;
			}
		}
		const SIRStringView& field = pFields[iField];
		const bool bQuoted = needsQuote( field );
		if ( bQuoted ) {
			eResult = writeByte( m_Options.nQuote );
			if ( eResult != SIRConfigResult::ConfigOk ) {
				return eResult;
			}
		}
		if ( !bQuoted ) {
			eResult = writeSpan( reinterpret_cast<const uint8_t *>( field.getData() ), field.getSize() );
			if ( eResult != SIRConfigResult::ConfigOk ) {
				return eResult;
			}
		} else {
			uint32_t iStart = 0;
			for ( uint32_t iByte = 0; iByte < field.getSize(); ++iByte ) {
				if ( static_cast<uint8_t>( field.getData()[iByte] ) == m_Options.nQuote ) {
					eResult = writeSpan( reinterpret_cast<const uint8_t *>( field.getData() ) + iStart, iByte - iStart );
					if ( eResult != SIRConfigResult::ConfigOk ) {
						return eResult;
					}
					eResult = writeByte( m_Options.nQuote );
					if ( eResult != SIRConfigResult::ConfigOk ) {
						return eResult;
					}
					eResult = writeByte( m_Options.nQuote );
					if ( eResult != SIRConfigResult::ConfigOk ) {
						return eResult;
					}
					iStart = iByte + 1;
				}
			}
			eResult = writeSpan( reinterpret_cast<const uint8_t *>( field.getData() ) + iStart, field.getSize() - iStart );
			if ( eResult != SIRConfigResult::ConfigOk ) {
				return eResult;
			}
		}
		if ( bQuoted ) {
			eResult = writeByte( m_Options.nQuote );
			if ( eResult != SIRConfigResult::ConfigOk ) {
				return eResult;
			}
		}
	}

	const uint8_t szNewline[2] = { '\r', '\n' };
	const uint8_t nLF = '\n';
	eResult = m_Options.bWriteCRLF ? writeSpan( szNewline, 2 ) : writeSpan( &nLF, 1 );
	if ( eResult == SIRConfigResult::ConfigOk ) {
		++m_nRows;
	}
	return eResult;
}

SIRConfigResult SIRDelimitedWriter::finish( void ) noexcept
{
	return !m_bOpened ? SIRConfigResult::ConfigInvalidArgument : m_eFailure;
}

void SIRDelimitedWriter::close( void ) noexcept
{
	m_bOpened = false;
	m_Sink = {};
	m_eFailure = SIRConfigResult::ConfigOk;
	m_nRows = 0;
	m_nOutputBytes = 0;
}

SIRDelimitedOptions SIRCsv::defaultOptions( void ) noexcept
{
	return { ',', '"', true, true };
}

SIRDelimitedOptions SIRTsv::defaultOptions( void ) noexcept
{
	return { '\t', '"', true, true };
}
