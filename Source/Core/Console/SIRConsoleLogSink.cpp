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

#include <Core/Console/SIRConsoleLogSink.h>

static uint32_t ringAdvance( uint32_t iPosition, uint32_t nBytes, uint32_t nCapacity ) noexcept
{
	const uint32_t nRemaining = 2U * nCapacity - iPosition;
	return nBytes >= nRemaining ? nBytes - nRemaining : iPosition + nBytes;
}

static uint32_t ringOffset( uint32_t iPosition, uint32_t nCapacity ) noexcept
{
	return iPosition >= nCapacity ? iPosition - nCapacity : iPosition;
}

static uint32_t ringUsed( uint32_t iRead, uint32_t iWrite, uint32_t nCapacity ) noexcept
{
	return iWrite >= iRead ? iWrite - iRead : 2U * nCapacity - ( iRead - iWrite );
}

bool SIRConsoleLogSink::initialize( uint32_t nCapacity, const SIRContainerAllocator *pAllocator, uint32_t nTextBytes ) noexcept
{
	shutdown();
	const uint32_t nCount = nCapacity > s_nMaxRecords ? s_nMaxRecords : nCapacity;
	if ( !nCount || nTextBytes > UINT32_MAX / 2U ) {
		return false;
	}
	const uint32_t nTextCapacity = nTextBytes ? nTextBytes : nCount * 256U;
	m_Records = SIRVector<PackedRecord>( pAllocator );
	m_Text = SIRVector<char>( pAllocator );
	if ( !m_Records.resize( nCount ) || !m_Text.resize( nTextCapacity ) ) {
		shutdown();
		return false;
	}
	m_nCapacity = nCount;
	return true;
}

void SIRConsoleLogSink::shutdown( void ) noexcept
{
	reset();
	m_nCapacity = 0;
	m_Records = SIRVector<PackedRecord>( nullptr );
	m_Text = SIRVector<char>( nullptr );
}

uint32_t SIRConsoleLogSink::writeText( uint32_t iPosition, SIRStringView text ) noexcept
{
	if ( text.empty() ) {
		return iPosition;
	}
	const uint32_t iOffset = ringOffset( iPosition, m_Text.size() );
	const uint32_t nRemaining = m_Text.size() - iOffset;
	const uint32_t nFirst = text.size() < nRemaining ? text.size() : nRemaining;
	memcpy( m_Text.data() + iOffset, text.data(), nFirst );
	if ( nFirst < text.size() ) {
		memcpy( m_Text.data(), text.data() + nFirst, text.size() - nFirst );
	}
	return ringAdvance( iPosition, text.size(), m_Text.size() );
}

uint32_t SIRConsoleLogSink::readText( uint32_t iPosition, char *pOutput, uint32_t nBytes ) const noexcept
{
	if ( !nBytes ) {
		return iPosition;
	}
	const uint32_t iOffset = ringOffset( iPosition, m_Text.size() );
	const uint32_t nRemaining = m_Text.size() - iOffset;
	const uint32_t nFirst = nBytes < nRemaining ? nBytes : nRemaining;
	memcpy( pOutput, m_Text.data() + iOffset, nFirst );
	if ( nFirst < nBytes ) {
		memcpy( pOutput + nFirst, m_Text.data(), nBytes - nFirst );
	}
	return ringAdvance( iPosition, nBytes, m_Text.size() );
}

SIRLogSinkResult SIRConsoleLogSink::write( const SIRLogRecord& record ) noexcept
{
	const uint32_t iWrite = m_nWrite.load( std::memory_order_relaxed );
	const uint32_t iRead = m_nRead.load( std::memory_order_acquire );
	if ( !m_nCapacity || ringUsed( iRead, iWrite, m_nCapacity ) >= m_nCapacity ) {
		return SIRLogSinkResult::LogSinkFull;
	}
	const SIRStringView message = record.Message.substr( 0, 512 );
	const SIRStringView source = record.Source.substr( 0, 256 );
	const SIRStringView function = record.Function.substr( 0, 128 );
	const uint32_t nBytes = message.size() + source.size() + function.size();
	const uint32_t iTextRead = m_iTextRead.load( std::memory_order_acquire );
	if ( nBytes > m_Text.size() - ringUsed( iTextRead, m_iTextWrite, m_Text.size() ) ) {
		return SIRLogSinkResult::LogSinkFull;
	}
	PackedRecord& rDestination = m_Records[ringOffset( iWrite, m_nCapacity )];
	rDestination.metadata = record;
	rDestination.metadata.Message = {};
	rDestination.metadata.Source = {};
	rDestination.metadata.Function = {};
	rDestination.nMessageBytes = static_cast<uint16_t>( message.size() );
	rDestination.nSourceBytes = static_cast<uint16_t>( source.size() );
	rDestination.nFunctionBytes = static_cast<uint16_t>( function.size() );
	if ( message.size() != record.Message.size() ) {
		rDestination.metadata.nFlags |= static_cast<uint8_t>( SIRLogRecordFlag::LogTruncated );
	}
	m_iTextWrite = writeText( m_iTextWrite, message );
	m_iTextWrite = writeText( m_iTextWrite, source );
	m_iTextWrite = writeText( m_iTextWrite, function );
	m_nWrite.store( ringAdvance( iWrite, 1, m_nCapacity ), std::memory_order_release );
	return SIRLogSinkResult::LogSinkOk;
}

SIRLogSinkResult SIRConsoleLogSink::flush( void ) noexcept
{
	return SIRLogSinkResult::LogSinkOk;
}

uint32_t SIRConsoleLogSink::drain( SIRConsoleLogRecord *pRecords, uint32_t nCapacity ) noexcept
{
	if ( !pRecords || !m_nCapacity ) {
		return 0;
	}
	uint32_t iRead = m_nRead.load( std::memory_order_relaxed );
	const uint32_t iWrite = m_nWrite.load( std::memory_order_acquire );
	const uint32_t nAvailable = ringUsed( iRead, iWrite, m_nCapacity );
	const uint32_t nCount = nAvailable < nCapacity ? nAvailable : nCapacity;
	uint32_t iTextRead = m_iTextRead.load( std::memory_order_relaxed );
	for ( uint32_t i = 0; i < nCount; ++i ) {
		const PackedRecord& rSource = m_Records[ringOffset( iRead, m_nCapacity )];
		SIRConsoleLogRecord& rDestination = pRecords[i];
		rDestination.metadata = rSource.metadata;
		rDestination.message.resize( rSource.nMessageBytes );
		rDestination.source.resize( rSource.nSourceBytes );
		rDestination.function.resize( rSource.nFunctionBytes );
		iTextRead = readText( iTextRead, rDestination.message.data(), rSource.nMessageBytes );
		iTextRead = readText( iTextRead, rDestination.source.data(), rSource.nSourceBytes );
		iTextRead = readText( iTextRead, rDestination.function.data(), rSource.nFunctionBytes );
		iRead = ringAdvance( iRead, 1, m_nCapacity );
	}
	// Both text and metadata are consumed before either range is reused.
	m_iTextRead.store( iTextRead, std::memory_order_release );
	m_nRead.store( iRead, std::memory_order_release );
	return nCount;
}

void SIRConsoleLogSink::reset( void ) noexcept
{
	m_nRead.store( 0, std::memory_order_relaxed );
	m_nWrite.store( 0, std::memory_order_relaxed );
	m_iTextRead.store( 0, std::memory_order_relaxed );
	m_iTextWrite = 0;
}
