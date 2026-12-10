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

#include <Core/Diagnostics/Logging/SIRLogOutput.h>
#include <Core/Strings/Formatting/SIRStringFormatter.h>

SIRLogSinkResult SIRLogOutput::write( FILE *pFile, const SIRLogRecord& record ) noexcept
{
	if ( pFile == nullptr ) {
		return SIRLogSinkResult::LogSinkInvalid;
	}
	char szPrefix[512];
	const SIRStringFormatResult result = SIRStringFormatter::write(
		szPrefix,
		FMT_STRING( "[{}.{:03}][tid={}][{}][{}][{}:{}] " ),
		record.nTimestampNs / UINT64_C( 1000000000 ),
		( record.nTimestampNs / UINT64_C( 1000000 ) ) % 1000,
		record.nThreadId,
		record.Category,
		sirLogSeverityName( record.eSeverity ),
		record.Source,
		record.nSourceLine
	);
	if ( result.bFailed || fwrite( szPrefix, 1, result.nBytes, pFile ) != result.nBytes ) {
		return SIRLogSinkResult::LogSinkError;
	}
	if ( !record.Message.isEmpty() && fwrite( record.Message.getData(), 1, record.Message.getSize(), pFile ) != record.Message.getSize() ) {
		return SIRLogSinkResult::LogSinkError;
	}
	if ( ( record.nFlags & static_cast<uint8_t>( SIRLogRecordFlag::LogTruncated ) ) != 0 ) {
		static constexpr char szTruncated[] = " [truncated]";
		if ( fwrite( szTruncated, 1, sizeof( szTruncated ) - 1, pFile ) != sizeof( szTruncated ) - 1 ) {
			return SIRLogSinkResult::LogSinkError;
		}
	}
	return fputc( '\n', pFile ) == EOF ? SIRLogSinkResult::LogSinkError : SIRLogSinkResult::LogSinkOk;
}
