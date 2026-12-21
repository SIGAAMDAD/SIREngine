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

bool SIRConsoleLogSink::initialize( uint32_t nCapacity, SIRStringPool& rBlobPool ) noexcept
{
	if ( !rBlobPool.isInitialized() || rBlobPool.getScope() != SIRStringPoolScope::ScopedBlob || nCapacity == 0 ) {
		return false;
	}
	reset();
	m_pBlobPool = &rBlobPool;
	m_nCapacity = nCapacity > s_nMaxRecords ? s_nMaxRecords : nCapacity;
	return true;
}

SIRLogSinkResult SIRConsoleLogSink::write( const SIRLogRecord& record ) noexcept
{
	const uint32_t nWrite = m_nWrite.load( std::memory_order_relaxed );
	const uint32_t nRead = m_nRead.load( std::memory_order_acquire );
	if ( m_nCapacity == 0 || nWrite - nRead >= m_nCapacity ) {
		return SIRLogSinkResult::LogSinkFull;
	}
	SIRConsoleLogRecord candidate;
	SIR_CHECK( candidate.message.tryBindPool( *m_pBlobPool ) );
	SIR_CHECK( candidate.source.tryBindPool( *m_pBlobPool ) );
	SIR_CHECK( candidate.function.tryBindPool( *m_pBlobPool ) );
	candidate.metadata = record;
	candidate.metadata.Message = {};
	candidate.metadata.Source = {};
	candidate.metadata.Function = {};
	const uint32_t nBytes = std::min( record.Message.getSize(), candidate.message.getCapacity() );
	if ( !candidate.source.tryAssign( record.Source.substr( 0, candidate.source.getCapacity() ) ) ||
		 !candidate.function.tryAssign( record.Function.substr( 0, candidate.function.getCapacity() ) ) ||
		 !candidate.message.tryAssign( record.Message.substr( 0, nBytes ) ) ) {
		return SIRLogSinkResult::LogSinkError;
	}
	if ( nBytes != record.Message.getSize() ) {
		candidate.metadata.nFlags |= static_cast<uint8_t>( SIRLogRecordFlag::LogTruncated );
	}
	SIRConsoleLogRecord& rDestination = m_Records[nWrite % m_nCapacity];
	SIR_CHECK( rDestination.message.tryBindPool( *m_pBlobPool ) );
	SIR_CHECK( rDestination.source.tryBindPool( *m_pBlobPool ) );
	SIR_CHECK( rDestination.function.tryBindPool( *m_pBlobPool ) );
	rDestination = std::move( candidate );
	m_nWrite.store( nWrite + 1, std::memory_order_release );
	return SIRLogSinkResult::LogSinkOk;
}

SIRLogSinkResult SIRConsoleLogSink::flush( void ) noexcept
{
	return SIRLogSinkResult::LogSinkOk;
}

uint32_t SIRConsoleLogSink::drain( SIRConsoleLogRecord *pRecords, uint32_t nCapacity ) noexcept
{
	if ( pRecords == nullptr )
		return 0;
	const uint32_t nRead = m_nRead.load( std::memory_order_relaxed );
	const uint32_t nWrite = m_nWrite.load( std::memory_order_acquire );
	const uint32_t nCount = ( nWrite - nRead ) < nCapacity ? ( nWrite - nRead ) : nCapacity;
	uint32_t nDrained = 0;
	for ( ; nDrained < nCount; ++nDrained ) {
		SIRConsoleLogRecord& rRecord = pRecords[nDrained];
		if ( !rRecord.message.empty() || !rRecord.source.empty() || !rRecord.function.empty() ) {
			break;
		}
		SIR_CHECK( rRecord.message.tryBindPool( *m_pBlobPool ) );
		SIR_CHECK( rRecord.source.tryBindPool( *m_pBlobPool ) );
		SIR_CHECK( rRecord.function.tryBindPool( *m_pBlobPool ) );
		rRecord = std::move( m_Records[( nRead + nDrained ) % m_nCapacity] );
	}
	m_nRead.store( nRead + nDrained, std::memory_order_release );
	return nDrained;
}

void SIRConsoleLogSink::reset( void ) noexcept
{
	for ( uint32_t iRecord = 0; iRecord < m_nCapacity; ++iRecord ) {
		m_Records[iRecord].message.clear();
		m_Records[iRecord].source.clear();
		m_Records[iRecord].function.clear();
	}
	m_nCapacity = 0;
	m_pBlobPool = nullptr;
	m_nRead.store( 0, std::memory_order_relaxed );
	m_nWrite.store( 0, std::memory_order_relaxed );
}
