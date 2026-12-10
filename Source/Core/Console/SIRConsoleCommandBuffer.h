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

#ifndef __SIR_CONSOLE_COMMAND_BUFFER_H__
#define __SIR_CONSOLE_COMMAND_BUFFER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Console/SIRConsoleTypes.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Platform/Shared/Threading/SIRSync.h>

// Only copied command text and scalar invocation metadata enter the ring.
struct SIRConsoleCommandRecord
{
	SIRConsoleInvocation invocation{};
	uint32_t nBytes{};
	uint8_t nDepth{};
};

class SIRConsoleCommandBuffer final
{
public:
	SIRConsoleCommandBuffer( void ) noexcept = default;
	SIRConsoleCommandBuffer( const SIRConsoleCommandBuffer& ) = delete;
	SIRConsoleCommandBuffer& operator=( const SIRConsoleCommandBuffer& ) = delete;

	bool initialize( uint32_t nCapacity, const SIRContainerAllocator *pAllocator ) noexcept;
	void startAccepting( void ) noexcept;
	void stopAccepting( void ) noexcept;
	void shutdown( void ) noexcept;

	// The caller owns immutable text until the call returns. Successful batches
	// are committed in mutex acquisition order; a rejected batch changes nothing.
	// Append is multi-producer; insert/pop/hasPending are sole-consumer operations.
	// The consumer and producers must be quiescent before storage is destroyed.
	SIRConsoleResult append( SIRStringView text, const SIRConsoleCommandRecord& rRecord, uint32_t nMaxStatementBytes ) noexcept;
	SIRConsoleResult insert( SIRStringView text, const SIRConsoleCommandRecord& rRecord, uint32_t nMaxStatementBytes ) noexcept;
	bool pop( SIRSpan<char> scratch, SIRConsoleCommandRecord& rRecord ) noexcept;
	bool hasPending( void ) const noexcept
	{
		return m_iHead.load( std::memory_order_relaxed ) != m_iTail.load( std::memory_order_acquire );
	}

private:
	friend class SIRConsoleSystem;
	static SIRConsoleResult nextStatement( SIRStringView text, uint32_t& iCursor, SIRStringView& rStatement ) noexcept;
	static SIRConsoleResult tokenize( SIRSpan<char> text, SIRSpan<SIRStringView> tokens, uint32_t& nTokens ) noexcept;
	SIRConsoleResult enqueue( SIRStringView text, const SIRConsoleCommandRecord& rRecord, uint32_t nMaxStatementBytes, bool bFront ) noexcept;
	uint32_t advance( uint32_t iOffset, uint32_t nBytes ) const noexcept;
	uint32_t advancePosition( uint32_t iPosition, uint32_t nBytes ) const noexcept;
	uint32_t physicalOffset( uint32_t iPosition ) const noexcept;
	uint32_t usedBytes( uint32_t iHead, uint32_t iTail ) const noexcept;
	uint32_t write( uint32_t iOffset, const void *pData, uint32_t nBytes ) noexcept;
	uint32_t read( uint32_t iOffset, void *pData, uint32_t nBytes ) const noexcept;

	SIRVector<char> m_Bytes{ nullptr };
	SIRMutex m_Mutex;
	// Positions are modulo twice the capacity; the extra lap bit distinguishes
	// full and empty even for non-power-of-two capacities. Only the consumer
	// advances head; serialized append producers publish tail after copying.
	std::atomic<uint32_t> m_iHead{ 0 };
	std::atomic<uint32_t> m_iTail{ 0 };
	bool m_bAccepting{};
};

#endif // __SIR_CONSOLE_COMMAND_BUFFER_H__
