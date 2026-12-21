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

#ifndef __SIR_LOG_MACROS_H__
#define __SIR_LOG_MACROS_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include <Core/Diagnostics/Logging/SIRLogger.h>
#include <Core/Diagnostics/Assertions/SIRAssert.h>

// Severity tokens use the same spelling as category declarations (Info, Debug, ...).
#define SIR_LOG_ACTIVE( category, severity ) ( ::SIRLogger::isLogActive<::SIRLogSeverity::Log##severity>( category ) )
#define SIR_GET_LOG_SEVERITY( category ) ( ( category ).getSeverity() )
#define SIR_SET_LOG_SEVERITY( category, severity ) ( ( category ).setSeverity( ::SIRLogSeverity::Log##severity ) )

template<SIRLogSeverity SEVERITY, typename Category, typename ConditionFn, typename LogFn, typename FatalFn>
SIR_FORCEINLINE void LogDispatch( const Category& rCategory, ConditionFn&& condition, LogFn&& log, FatalFn&& fatal ) noexcept
{
	if constexpr ( SEVERITY == SIRLogSeverity::LogFatal && std::forward<ConditionFn>( condition )() ) {
		SIRAssert::beginFailure();
		std::forward<FatalFn>( fatal )();
	} else {
		const bool bActive = SEVERITY >= SIR_LOG_COMPILED_MINIMUM && SEVERITY >= rCategory.getCompileTimeSeverity();
		if ( !bActive ) {
			return;
		}
		if ( rCategory.isSuppressed( SEVERITY ) ) {
			SIRLoggerSystem::countFiltered();
		} else if ( std::forward<ConditionFn>( condition )() ) {
			std::forward<LogFn>( log )();
			if ( rCategory.getBreakOnLog() ) {
				rCategory.postTrigger();
			}
		}
	}
}

// The condition and formatting arguments are evaluated only after suppression.
// Fatal logs bypass suppression and the asynchronous logger.
// Keep dispatch logic out of the macro; the call-site lambdas preserve lazy evaluation.
#define SIR_PRIVATE_LOG( condition, category, severity, ... )                                                                                                  \
	do {                                                                                                                                                       \
		static_assert( ::SIRLogSeverity::Log##severity < ::SIRLogSeverity::LogOff, "Invalid message severity" );                                               \
		static constexpr ::SIRLogSite SIR_LogSite{ SIR_DIAGNOSTIC_SOURCE_LOCATION, ::SIRLogSeverity::Log##severity, SIR_DIAGNOSTIC_FIRST( __VA_ARGS__ ) };     \
		const ::SIRAssertContext SIR_LogAssertContext{ #category, __FILE__, __func__, static_cast<uint32_t>( __LINE__ ), true };                               \
		::LogDispatch<::SIRLogSeverity::Log##severity>(                                                                                                        \
			category,                                                                                                                                          \
			[&]() noexcept {                                                                                                                                   \
				return static_cast<bool>( condition );                                                                                                         \
			},                                                                                                                                                 \
			[&]() noexcept {                                                                                                                                   \
				::SIRLogger::logTuple( category, SIR_LogSite, FMT_STRING( SIR_DIAGNOSTIC_FIRST( __VA_ARGS__ ) ), std::forward_as_tuple( __VA_ARGS__ ) );       \
			},                                                                                                                                                 \
			[&]() noexcept {                                                                                                                                   \
				::SIRAssertFormat::failTuple( SIR_LogAssertContext, FMT_STRING( SIR_DIAGNOSTIC_FIRST( __VA_ARGS__ ) ), std::forward_as_tuple( __VA_ARGS__ ) ); \
			}                                                                                                                                                  \
		);                                                                                                                                                     \
	} while ( false )

#define SIR_LOG( category, severity, ... ) SIR_PRIVATE_LOG( true, category, severity, __VA_ARGS__ )
#define SIR_CLOG( condition, category, severity, ... ) SIR_PRIVATE_LOG( condition, category, severity, __VA_ARGS__ )

#define SIR_LOG_ERROR( category, ... ) SIR_LOG( category, Error, __VA_ARGS__ )
#define SIR_LOG_WARNING( category, ... ) SIR_LOG( category, Warning, __VA_ARGS__ )
#define SIR_LOG_INFO( category, ... ) SIR_LOG( category, Info, __VA_ARGS__ )
#define SIR_LOG_DEBUG( category, ... ) SIR_LOG( category, Debug, __VA_ARGS__ )
#define SIR_LOG_TRACE( category, ... ) SIR_LOG( category, Trace, __VA_ARGS__ )
#define SIR_LOG_FATAL( category, ... ) SIR_LOG( category, Fatal, __VA_ARGS__ )

#endif // __SIR_LOG_MACROS_H__
