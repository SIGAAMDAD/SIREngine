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

#ifndef __SIR_DELIMITED_H__
#define __SIR_DELIMITED_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Config/SIRConfigTypes.h>

struct SIRDelimitedOptions
{
	uint8_t nDelimiter;
	uint8_t nQuote;
	bool bStrictQuotes;
	bool bWriteCRLF;
};

struct SIRDelimitedField
{
	SIRStringView value;
	uint32_t nOffset;
};

struct SIRDelimitedRowView
{
	const SIRDelimitedField *pFields;
	uint32_t nFields;
};
enum class SIRDelimitedState : uint8_t
{
	DelimitedStart = 0,
	DelimitedUnquoted,
	DelimitedQuoted,
	DelimitedAfterQuote
};

class SIRDelimitedReader
{
public:
	SIRDelimitedReader( void ) noexcept;
	SIRDelimitedReader( const SIRDelimitedReader& ) = delete;
	SIRDelimitedReader& operator=( const SIRDelimitedReader& ) = delete;
	~SIRDelimitedReader( void ) noexcept;

	// Optional caller-owned scratch, reserved at subsystem startup. Both spans
	// remain exclusive until close(); no allocations occur while parsing.
	bool bindWorkspace( uint8_t *pRow, uint32_t nRowBytes, SIRDelimitedField *pFields, uint32_t nFields ) noexcept;
	SIRConfigResult openBuffer( const SIRConfigInput& input, const SIRConfigParseContext& context, const SIRDelimitedOptions& options ) noexcept;
	SIRConfigResult openStream( const SIRConfigSource& source, const SIRConfigParseContext& context, const SIRDelimitedOptions& options ) noexcept;
	SIRConfigResult nextRow( SIRDelimitedRowView *pRow, SIRConfigDiagnostic *pDiagnostic ) noexcept;
	void close( void ) noexcept;

private:
	SIRConfigResult openCommon( const SIRConfigParseContext& context, const SIRDelimitedOptions& options ) noexcept;
	SIRConfigResult readByte( uint8_t *pByte, bool *pEnd ) noexcept;
	SIRConfigResult appendByte( uint8_t nByte ) noexcept;
	SIRConfigResult completeField( void ) noexcept;
	SIRConfigResult completeRow( SIRDelimitedRowView *pRow ) noexcept;
	SIRConfigResult fail( SIRConfigResult eResult, SIRConfigDiagnostic *pDiagnostic ) noexcept;
	bool validOptions( const SIRDelimitedOptions& options ) const noexcept;

	const SIRContainerAllocator *m_pAllocator;
	SIRConfigLimits m_Limits;
	SIRDelimitedOptions m_Options;
	SIRConfigInput m_Input;
	SIRConfigSource m_Source;
	uint8_t *m_pRowBytes;
	SIRDelimitedField *m_pFields;
	uint32_t m_nRowCapacity;
	uint32_t m_nFieldCapacity;
	uint32_t m_nRowBytes;
	uint32_t m_nFields;
	uint32_t m_nFieldStart;
	uint32_t m_nRows;
	uint64_t m_nOffset;
	uint64_t m_nFetched;
	uint32_t m_nLine;
	uint32_t m_nColumn;
	uint32_t m_nChunkStart;
	uint32_t m_nChunkLength;
	SIRDelimitedState m_eState;
	SIRConfigResult m_eFailure;
	bool m_bBorrowedWorkspace = false;
	bool m_bOpened;
	bool m_bStreaming;
	bool m_bEnd;
	bool m_bRowStarted;
	bool m_bSkipLF;
	bool m_bPrevCR;
	uint8_t m_szChunk[1024];
};

class SIRDelimitedWriter
{
public:
	SIRDelimitedWriter( void ) noexcept;
	SIRConfigResult open( const SIRConfigSink& sink, const SIRConfigParseContext& context, const SIRDelimitedOptions& options ) noexcept;
	SIRConfigResult writeRow( const SIRStringView *pFields, uint32_t nFieldCount ) noexcept;
	SIRConfigResult finish( void ) noexcept;
	void close( void ) noexcept;

private:
	bool needsQuote( const SIRStringView& field ) const noexcept;
	SIRConfigResult writeSpan( const uint8_t *pBytes, uint64_t nBytes ) noexcept;
	SIRConfigResult writeByte( uint8_t nByte ) noexcept;
	SIRConfigResult computeRowBytes( const SIRStringView *pFields, uint32_t nFieldCount, uint64_t *pBytes ) const noexcept;

	SIRConfigSink m_Sink;
	SIRConfigLimits m_Limits;
	SIRDelimitedOptions m_Options;
	uint64_t m_nOutputBytes;
	uint32_t m_nRows;
	SIRConfigResult m_eFailure;
	bool m_bOpened;
};

class SIRCsv
{
public:
	static SIRDelimitedOptions defaultOptions( void ) noexcept;
};

class SIRTsv
{
public:
	static SIRDelimitedOptions defaultOptions( void ) noexcept;
};

#endif // __SIR_DELIMITED_H__
