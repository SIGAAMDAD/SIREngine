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

#ifndef __SIR_PLATFORM_LOG_FILE_SINK_H__
#define __SIR_PLATFORM_LOG_FILE_SINK_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Diagnostics/Logging/SIRLoggerSink.h>

class SIRPlatformLogFileSink final : public SIRLoggerSink
{
public:
	SIRPlatformLogFileSink( void ) noexcept;
	~SIRPlatformLogFileSink( void ) noexcept override;
	bool initialize( SIRStringView path ) noexcept;
	void close( void ) noexcept;
	SIRLogSinkResult write( const SIRLogRecord& record ) noexcept override;
	SIRLogSinkResult flush( void ) noexcept override;

private:
	void *m_pFile{};
};

#endif // __SIR_PLATFORM_LOG_FILE_SINK_H__
