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

#include "SIRLogCategory.h"
#include "SIRLogTypes.h"
#include <Core/Diagnostics/Logging/SIRLogger.h>
#include <Core/Platform/Shared/Diagnostics/SIRPlatformDebug.h>

template<SIRLogSeverity SEVERITY, typename CategoryType>
bool SIRLogger::isLogActive( const CategoryType& rCategory ) noexcept
{
	static_assert( SEVERITY < SIRLogSeverity::LogOff, "Invalid message severity" );
	if constexpr ( SEVERITY == SIRLogSeverity::LogFatal ) {
		return true;
	} else if constexpr ( SEVERITY >= SIR_LOG_COMPILED_MINIMUM && SEVERITY >= CategoryType::COMPILED_MINIMUM ) {
		return !rCategory.isSuppressed( SEVERITY );
	}
	return false;
}

template<typename... Args>
void SIRLogger::log( const SIRLogCategoryBase& category, const SIRLogSite& rSite, fmt::format_string<Args...> format, Args&&...args ) noexcept
{
	if ( SIRStringFormatter::isActive() ) {
		return;
	}

	const SIRLogSeverity eSeverity = rSite.eSeverity;
	SIRLogWriteSlot slot{};
	const SIRLogResult eResult = SIRLoggerSystem::begin( category, rSite, slot );
	if ( eResult == SIRLogResult::LogOk ) {
		const SIRStringFormatResult result = SIRStringFormatter::write( slot.message, format, std::forward<Args>( args )... );
		SIRLoggerSystem::finish( *slot.pRecord, result );
		if ( result.bFailed && eSeverity >= SIRLogSeverity::LogWarning ) {
			emergency( category, eSeverity, "Formatting failed" );
		}
		return;
	}
	if ( eSeverity < SIRLogSeverity::LogWarning || eResult == SIRLogResult::LogReentrant ) {
		return;
	}

	char szMessage[384];
	const SIRStringFormatResult result = SIRStringFormatter::write( szMessage, format, std::forward<Args>( args )... );
	emergency( category, eSeverity, result.bFailed ? SIRStringView( "Formatting failed" ) : SIRStringView( szMessage, result.nBytes ) );
}

template<typename Format, typename Tuple, size_t... I>
void SIRLogger::logTuple(
	const SIRLogCategoryBase& rCategory,
	const SIRLogSite& rSite,
	const Format& rFormat,
	Tuple&& args,
	std::index_sequence<I...>
) noexcept
{
	log( rCategory, rSite, rFormat, std::get<I + 1>( std::forward<Tuple>( args ) )... );
}

template<typename TFormat, typename... TArgs>
void SIRLogger::logTuple(
	const SIRLogCategoryBase& rCategory,
	const SIRLogSite& rSite,
	fmt::format_string<std::conditional_t<std::is_rvalue_reference<TArgs>::value, std::remove_reference_t<TArgs>, TArgs>...> format,
	std::tuple<TFormat, TArgs...>&& args
) noexcept
{
	logTuple( rCategory, rSite, format, std::forward<std::tuple<TFormat, TArgs...>>( args ), std::index_sequence_for<TArgs...>{} );
}

void SIRLogger::emergency( const SIRLogCategoryBase& category, SIRLogSeverity eSeverity, SIRStringView message ) noexcept
{
	char szOutput[768];
	const SIRStringFormatResult
		eResult = SIRStringFormatter::write( szOutput, FMT_STRING( "[{}][{}] {}\n" ), category.getName(), sirLogSeverityName( eSeverity ), message );
	if ( !eResult.bFailed ) {
		static_cast<void>( SIRPlatformDebug::writeEmergency( { szOutput, eResult.nBytes } ) );
	}
}
