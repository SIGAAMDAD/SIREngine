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

#ifndef __SIR_LOGGER_H__
#define __SIR_LOGGER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Diagnostics/Logging/SIRLoggerSystem.h>

// Formatting is synchronous. Only finished bytes and static site metadata cross threads.
class SIRLogger final
{
public:
	// Like UE's IsLogActive, the category type supplies the compile-time limit.
	template <SIRLogSeverity SEVERITY, typename CategoryType>
	static bool isLogActive( const CategoryType& rCategory ) noexcept
	{
		static_assert( SEVERITY < SIRLogSeverity::LogOff, "Invalid message severity" );
		if constexpr ( SEVERITY == SIRLogSeverity::LogFatal ) {
			return true;
		} else if constexpr ( SEVERITY >= SIR_LOG_COMPILED_MINIMUM && SEVERITY >= CategoryType::COMPILED_MINIMUM ) {
			return !rCategory.isSuppressed( SEVERITY );
		}
		return false;
	}

	template <typename... Args>
	static void log( const SIRLogCategoryBase& category, const SIRLogSite& rSite, fmt::format_string<Args...> format, Args&&...args ) noexcept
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

	template <typename Format, typename Tuple, size_t... I>
	static void logTuple( const SIRLogCategoryBase& category, const SIRLogSite& rSite, const Format& format, Tuple&& args, std::index_sequence<I...> ) noexcept
	{
		log( category, rSite, format, std::get<I + 1>( std::forward<Tuple>( args ) )... );
	}

	template <typename Format, typename... Args>
	static void logTuple( const SIRLogCategoryBase& category, const SIRLogSite& rSite, const Format& format, std::tuple<Args...>&& args ) noexcept
	{
		logTuple( category, rSite, format, std::move( args ), std::make_index_sequence<sizeof...( Args ) - 1>{} );
	}

private:
	static void emergency( const SIRLogCategoryBase& category, SIRLogSeverity eSeverity, SIRStringView message ) noexcept;
};

#endif // __SIR_LOGGER_H__
