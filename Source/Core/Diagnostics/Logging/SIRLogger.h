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
#include <Core/Diagnostics/SIRDiagnosticFormat.h>

// Formatting is synchronous. Only finished bytes and static site metadata cross threads.
class SIRLogger final
{
public:
	// Like UE's IsLogActive, the category type supplies the compile-time limit.
	template<SIRLogSeverity SEVERITY, typename CategoryType>
	static bool isLogActive( const CategoryType& rCategory ) noexcept;

	template<typename... Args>
	static void log( const SIRLogCategoryBase& rCategory, const SIRLogSite& rSite, fmt::format_string<Args...> format, Args&&...args ) noexcept;

	template<typename Format, typename Tuple, size_t... I>
	static void logTuple(
		const SIRLogCategoryBase& rCategory,
		const SIRLogSite& rSite,
		const Format& rFormat,
		Tuple&& args,
		std::index_sequence<I...>
	) noexcept;

	template<typename TFormat, typename... TArgs>
	static void logTuple(
		const SIRLogCategoryBase& rCategory,
		const SIRLogSite& rSite,
		fmt::format_string<std::conditional_t<std::is_rvalue_reference<TArgs>::value, std::remove_reference_t<TArgs>, TArgs>...> format,
		std::tuple<TFormat, TArgs...>&& args
	) noexcept;

private:
	static void emergency( const SIRLogCategoryBase& category, SIRLogSeverity eSeverity, SIRStringView message ) noexcept;
};

#endif // __SIR_LOGGER_H__
