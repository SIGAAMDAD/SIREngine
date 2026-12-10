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

#ifndef __SIR_CONSOLE_LOG_SINK_H__
#define __SIR_CONSOLE_LOG_SINK_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Diagnostics/Logging/SIRLoggerSink.h>
#include <Core/Strings/SIRFixedString.h>
#include <Core/Containers/Sequences/SIRVector.h>

struct SIRConsoleLogRecord
{
	SIRLogRecord metadata{};
	SIRFixedString<512> message{};
	SIRFixedString<256> source{};
	SIRFixedString<128> function{};
};

class SIRConsoleLogSink final : public SIRLoggerSink
{
public:
	SIRConsoleLogSink( void ) noexcept = default;
	~SIRConsoleLogSink() noexcept override = default;
	SIRConsoleLogSink( const SIRConsoleLogSink& ) = delete;
	SIRConsoleLogSink( SIRConsoleLogSink&& ) = delete;
	SIRConsoleLogSink& operator=( const SIRConsoleLogSink& ) = delete;
	SIRConsoleLogSink& operator=( SIRConsoleLogSink&& ) = delete;
	bool initialize( uint32_t nCapacity, const SIRContainerAllocator *pAllocator = getDefaultAllocator(), uint32_t nTextBytes = 0 ) noexcept;
	void shutdown( void ) noexcept;
	SIRLogSinkResult write( const SIRLogRecord& record ) noexcept override;
	SIRLogSinkResult flush( void ) noexcept override;
	uint32_t drain( SIRConsoleLogRecord *pRecords, uint32_t nCapacity ) noexcept;
	void reset( void ) noexcept;

private:
	static constexpr uint32_t s_nMaxRecords = 256;
	struct PackedRecord
	{
		SIRLogRecord metadata{};
		uint16_t nMessageBytes{};
		uint16_t nSourceBytes{};
		uint16_t nFunctionBytes{};
	};

	uint32_t writeText( uint32_t iPosition, SIRStringView text ) noexcept;
	uint32_t readText( uint32_t iPosition, char *pOutput, uint32_t nBytes ) const noexcept;
	SIRVector<PackedRecord> m_Records{ nullptr };
	SIRVector<char> m_Text{ nullptr };
	std::atomic<uint32_t> m_iTextRead{ 0 };
	uint32_t m_iTextWrite{};
	std::atomic<uint32_t> m_nWrite{ 0 };
	std::atomic<uint32_t> m_nRead{ 0 };
	uint32_t m_nCapacity{};
};

#endif // __SIR_CONSOLE_LOG_SINK_H__
