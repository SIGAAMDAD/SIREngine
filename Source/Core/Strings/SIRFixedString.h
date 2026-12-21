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

#ifndef __SIR_FIXEDSTRING_H__
#define __SIR_FIXEDSTRING_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRIndexViewOps.h>
#include <Core/Strings/SIRString.h>
#include <Core/Strings/SIRFixedTextBuffer.h>

// Runtime fixed-capacity owner. The capacity constraint lives in the base so
// mutation through a SIRString reference cannot exceed it. Text is pooled.
template <auto nCapacityValue>
class SIRFixedString final : public SIRString
{
	static constexpr uint32_t CAPACITY = SIRTemplateExtent<nCapacityValue>::template as<uint32_t>();
	static_assert( CAPACITY < UINT32_MAX, "Terminator must fit" );

public:
	SIRFixedString( const SIRFixedString& rOther ) = default;
	SIRFixedString( SIRFixedString&& rOther ) noexcept = default;
	SIRFixedString& operator=( const SIRFixedString& rOther ) = default;
	SIRFixedString& operator=( SIRFixedString&& rOther ) noexcept = default;
	~SIRFixedString( void ) noexcept = default;

	static bool try_clone_construct( SIRFixedString *pDestination, const SIRFixedString& rSource ) noexcept
	{
		return tryCloneOwner( pDestination, rSource );
	}

	explicit SIRFixedString( void ) noexcept;
	explicit SIRFixedString( SIRStringPool& rPool ) noexcept;
	using SIRString::operator=;
	static constexpr uint32_t capacity( void ) noexcept { return CAPACITY; }
	template <size_t N>
	[[nodiscard]] bool try_assign_literal( const char ( &szText )[N] ) noexcept;
	void formatPrintf( const char *szFormat, ... ) noexcept;
};

template <auto nCapacityValue>
SIRFixedString<nCapacityValue>::SIRFixedString( void ) noexcept
	: SIRString( CAPACITY, getDefaultAllocator() )
{
}

template <auto nCapacityValue>
SIRFixedString<nCapacityValue>::SIRFixedString( SIRStringPool& rPool ) noexcept
	: SIRFixedString()
{
	SIR_CHECK( tryBindPool( rPool ) );
}

template <auto nCapacityValue>
template <size_t N>
bool SIRFixedString<nCapacityValue>::try_assign_literal( const char ( &szText )[N] ) noexcept
{
	if ( N - 1 > CAPACITY || szText[N - 1] != '\0' ) {
		return false;
	}
	return tryAssignBytes( szText, static_cast<uint32_t>( N - 1 ) );
}

template <auto nCapacityValue>
void SIRFixedString<nCapacityValue>::formatPrintf( const char *szFormat, ... ) noexcept
{
	char szText[static_cast<size_t>( CAPACITY ) + 1];
	va_list args;
	va_start( args, szFormat );
	const int nWritten = std::vsnprintf( szText, sizeof( szText ), szFormat, args );
	va_end( args );
	SIR_CHECK( nWritten >= 0 && static_cast<uint32_t>( nWritten ) <= CAPACITY );
	SIR_CHECK( tryAssignBytes( szText, static_cast<uint32_t>( nWritten ) ) );
}

#endif // __SIR_FIXEDSTRING_H__
