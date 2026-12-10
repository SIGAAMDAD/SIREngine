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

#ifndef __SIR_STRING_BUILDER_H__
#define __SIR_STRING_BUILDER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Strings/SIRString.h>

// Caller-owned scratch buffer. Single writer. No allocations or implicit truncation.
class SIRStringBuilder final
{
public:
	explicit SIRStringBuilder( char *pszStorage, uint32_t nCapacity ) noexcept;
	explicit SIRStringBuilder( const SIRStringBuilder& ) = delete;
	explicit SIRStringBuilder( SIRStringBuilder&& ) = delete;
	~SIRStringBuilder() noexcept = default;
	SIRStringBuilder& operator=( const SIRStringBuilder& ) = delete;
	SIRStringBuilder& operator=( SIRStringBuilder&& ) = delete;

	[[nodiscard]] SIRStringView getView( void ) const noexcept;
	[[nodiscard]] uint32_t getRemainingCapacity( void ) const noexcept;
	[[nodiscard]] bool tryAppend( SIRStringView view ) noexcept;
	[[nodiscard]] bool tryAppendUnsigned( uint64_t nValue ) noexcept;
	[[nodiscard]] bool tryAppendBatch( const SIRStringView *pViews, uint32_t nCount ) noexcept;
	[[nodiscard]] bool tryAppendGenerated( uint32_t nBytes, void ( *pfnWrite )( char *, uint32_t, void * ) noexcept, void *pContext ) noexcept;
	void appendTruncated( SIRStringView text ) noexcept;
	void appendRepeated( char nByte, uint32_t nCount ) noexcept;

	uint32_t getCapacity() const noexcept
	{
		return m_nCapacity;
	}

	void appendFormatted( const char *pszFormat, va_list& args ) noexcept;
	void appendNumber( uint64_t nValue, uint8_t nBase = 10 ) noexcept;
	void clear( void ) noexcept;

private:
	char *m_pszStorage;
	uint32_t m_nCapacity;
	uint32_t m_nLength{};
};

#endif // __SIR_STRING_BUILDER_H__
