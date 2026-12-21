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

#ifndef __SIR_ASSERT_H__
#define __SIR_ASSERT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRAssertCore.h>
#include <Core/Diagnostics/SIRDiagnosticFormat.h>

class SIRAssertFormat final
{
public:
	template <typename... Args>
	[[noreturn]] static void fail( const SIRAssertContext& context, fmt::format_string<Args...> format, Args&&...args ) noexcept
	{
		char szMessage[384];
		const SIRStringFormatResult result = SIRStringFormatter::write( szMessage, format, std::forward<Args>( args )... );
		if ( result.bFailed ) {
			SIRAssert::finishFailure( context, "Formatting failed", 17 );
		}
		SIRAssert::finishFailure( context, szMessage, result.nBytes );
	}

	template <typename... Args>
	static bool ensure( const SIRAssertContext& context, fmt::format_string<Args...> format, Args&&...args ) noexcept
	{
		char szMessage[384];
		const SIRStringFormatResult result = SIRStringFormatter::write( szMessage, format, std::forward<Args>( args )... );
		return result.bFailed ? SIRAssert::reportEnsure( context, "Formatting failed", 17 ) : SIRAssert::reportEnsure( context, szMessage, result.nBytes );
	}

	template <typename Format, typename Tuple, size_t... I>
	[[noreturn]] static void failTuple( const SIRAssertContext& context, const Format& format, Tuple&& args, std::index_sequence<I...> ) noexcept
	{
		fail( context, format, std::get<I + 1>( std::forward<Tuple>( args ) )... );
	}

	template <typename TFormat, typename... TArgs>
	[[noreturn]] static void failTuple( const SIRAssertContext& context, fmt::format_string<std::conditional_t<std::is_rvalue_reference<TArgs>::value, std::remove_reference_t<TArgs>, TArgs>...> format, std::tuple<TFormat, TArgs...>&& args ) noexcept
	{
		failTuple( context, format, std::forward<std::tuple<TFormat, TArgs...>>( args ), std::index_sequence_for<TArgs...>{} );
	}

	template <typename Format, typename Tuple, size_t... I>
	static bool ensureTuple( const SIRAssertContext& context, const Format& format, Tuple&& args, std::index_sequence<I...> ) noexcept
	{
		return ensure( context, format, std::get<I + 1>( std::forward<Tuple>( args ) )... );
	}

	template <typename TFormat, typename... TArgs>
	static bool ensureTuple( const SIRAssertContext& context, fmt::format_string<std::conditional_t<std::is_rvalue_reference<TArgs>::value, std::remove_reference_t<TArgs>, TArgs>...> format, std::tuple<TFormat, TArgs...>&& args ) noexcept
	{
		return ensureTuple( context, format, std::forward<std::tuple<TFormat, TArgs...>>( args ), std::index_sequence_for<TArgs...>{} );
	}
};

#define SIR_ASSERT_DETAIL_FATAL_MESSAGE( expressionText, ... ) \
	( SIRAssert::beginFailure(), \
		SIRAssertFormat::failTuple( \
			SIR_ASSERT_DETAIL_CONTEXT( expressionText ), FMT_STRING( SIR_DIAGNOSTIC_FIRST( __VA_ARGS__ ) ), std::forward_as_tuple( __VA_ARGS__ ) \
		) )
#define SIR_ASSERT_DETAIL_ENSURE_MESSAGE( expressionText, ... ) \
	SIRAssertFormat::ensureTuple( \
		SIR_ASSERT_DETAIL_CONTEXT( expressionText ), FMT_STRING( SIR_DIAGNOSTIC_FIRST( __VA_ARGS__ ) ), std::forward_as_tuple( __VA_ARGS__ ) \
	)
#define SIR_CHECK_MSG( expression, ... ) \
	( static_cast<bool>( expression ) ? static_cast<void>( 0 ) : SIR_ASSERT_DETAIL_FATAL_MESSAGE( #expression, __VA_ARGS__ ) )
#if SIR_DIAGNOSTIC_ASSERT_ENABLED
#define SIR_ASSERT_MSG( expression, ... ) SIR_CHECK_MSG( expression, __VA_ARGS__ )
#define SIR_VERIFY_MSG( expression, ... ) SIR_CHECK_MSG( expression, __VA_ARGS__ )
#else
#define SIR_ASSERT_MSG( expression, ... ) static_cast<void>( 0 )
#define SIR_VERIFY_MSG( expression, ... ) static_cast<void>( static_cast<bool>( expression ) )
#endif
#if SIR_DIAGNOSTIC_SLOW_ASSERT_ENABLED
#define SIR_ASSERT_SLOW_MSG( expression, ... ) SIR_CHECK_MSG( expression, __VA_ARGS__ )
#else
#define SIR_ASSERT_SLOW_MSG( expression, ... ) static_cast<void>( 0 )
#endif
#define SIR_ENSURE_MSG( expression, ... ) \
	( static_cast<bool>( expression ) || ( SIR_ASSERT_DETAIL_CLAIM() && SIR_ASSERT_DETAIL_ENSURE_MESSAGE( #expression, __VA_ARGS__ ) ) )
#define SIR_ENSURE_ALWAYS_MSG( expression, ... ) ( static_cast<bool>( expression ) || SIR_ASSERT_DETAIL_ENSURE_MESSAGE( #expression, __VA_ARGS__ ) )
#define SIR_UNREACHABLE_MSG( ... ) SIR_ASSERT_DETAIL_FATAL_MESSAGE( "unreachable", __VA_ARGS__ )
#define SIR_UNIMPLEMENTED_MSG( ... ) SIR_ASSERT_DETAIL_FATAL_MESSAGE( "unimplemented", __VA_ARGS__ )
#endif // __SIR_ASSERT_H__
