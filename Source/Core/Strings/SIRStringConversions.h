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

#ifndef __SIR_STRINGCONVERSIONS_H__
#define __SIR_STRINGCONVERSIONS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Strings/SIRString.h>
#include <charconv>

// Locale-independent number conversion. The input is a bounded byte range;
// output and consumed count change only after successful conversion.
class SIRStringConversions final
{
public:
	template <typename T, typename std::enable_if<std::is_integral<T>::value && !std::is_same<T, bool>::value, int>::type = 0>
	static bool try_parse( SIRStringView text, T *pValue, uint32_t *pConsumed = nullptr, int nBase = 10 ) noexcept
	{
		if ( text.empty() || pValue == nullptr || nBase < 2 ) {
			return false;
		}
		if ( nBase > 36 ) {
			return false;
		}
		T value{};
		const std::from_chars_result result = std::from_chars( text.begin(), text.end(), value, nBase );
		if ( result.ec != std::errc{} ) {
			return false;
		}
		*pValue = value;
		if ( pConsumed != nullptr ) {
			*pConsumed = static_cast<uint32_t>( result.ptr - text.begin() );
		}
		return true;
	}

	template <typename T, typename std::enable_if<std::is_floating_point<T>::value, int>::type = 0>
	static bool try_parse( SIRStringView text, T *pValue, uint32_t *pConsumed = nullptr, std::chars_format format = std::chars_format::general ) noexcept
	{
		if ( text.empty() || pValue == nullptr ) {
			return false;
		}
		T value{};
		const std::from_chars_result result = std::from_chars( text.begin(), text.end(), value, format );
		if ( result.ec != std::errc{} ) {
			return false;
		}
		*pValue = value;
		if ( pConsumed != nullptr ) {
			*pConsumed = static_cast<uint32_t>( result.ptr - text.begin() );
		}
		return true;
	}

	template <typename T, typename std::enable_if<std::is_integral<T>::value && !std::is_same<T, bool>::value, int>::type = 0>
	static bool try_format( T value, SIRString& rOutput, int nBase = 10 ) noexcept
	{
		if ( nBase < 2 || nBase > 36 ) {
			return false;
		}
		char szText[sizeof( T ) * CHAR_BIT + 2];
		const std::to_chars_result result = std::to_chars( szText, szText + sizeof( szText ), value, nBase );
		return result.ec == std::errc{} && rOutput.tryAssignBytes( szText, static_cast<uint32_t>( result.ptr - szText ) );
	}

	template <typename T, typename std::enable_if<std::is_floating_point<T>::value, int>::type = 0>
	static bool try_format( T value, SIRString& rOutput ) noexcept
	{
		char szText[128];
		const std::to_chars_result result = std::to_chars( szText, szText + sizeof( szText ), value, std::chars_format::general );
		return result.ec == std::errc{} && rOutput.tryAssignBytes( szText, static_cast<uint32_t>( result.ptr - szText ) );
	}
};
#endif // __SIR_STRINGCONVERSIONS_H__
