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

#include <Core/Platform/Shared/Diagnostics/SIRPlatformLogFileSink.h>
#include <Core/Diagnostics/Logging/SIRLogOutput.h>
#include <Core/Platform/Shared/Files/SIRPlatformFileSystem.h>

#include <cstdio>

SIRPlatformLogFileSink::SIRPlatformLogFileSink( void ) noexcept = default;

SIRPlatformLogFileSink::~SIRPlatformLogFileSink( void ) noexcept
{
	close();
}

void SIRPlatformLogFileSink::close( void ) noexcept
{
	if ( m_pFile != nullptr ) {
		std::fclose( static_cast<FILE *>( m_pFile ) );
		m_pFile = nullptr;
	}
}

bool SIRPlatformLogFileSink::initialize( SIRStringView path ) noexcept
{
	close();
	char szPath[SIR_FILESYSTEM_MAX_PATH_BYTES];
	m_pFile = SIRPlatformFileSystem::copyNativePath( path, szPath, sizeof( szPath ) ) ? std::fopen( szPath, "ab" ) : nullptr;
	return m_pFile != nullptr;
}

SIRLogSinkResult SIRPlatformLogFileSink::write( const SIRLogRecord& record ) noexcept
{
	return SIRLogOutput::write( static_cast<FILE *>( m_pFile ), record );
}

SIRLogSinkResult SIRPlatformLogFileSink::flush( void ) noexcept
{
	return m_pFile == nullptr || std::fflush( static_cast<FILE *>( m_pFile ) ) == 0 ? SIRLogSinkResult::LogSinkOk : SIRLogSinkResult::LogSinkError;
}
