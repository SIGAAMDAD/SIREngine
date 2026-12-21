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

#include <Core/Base/SIRStringView.h>
#include <Core/Algorithms/SIRStringOps.h>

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

	[[nodiscard]] SIRStringView getView( void ) const noexcept
	{
		return { m_pszStorage, m_nLength };
	}

	[[nodiscard]] uint32_t getRemainingCapacity( void ) const noexcept
	{
		return m_nCapacity == 0 ? 0 : m_nCapacity - m_nLength - 1;
	}

	[[nodiscard]] bool tryAppend( SIRStringView view ) noexcept
	{
		if ( m_nCapacity == 0 || !SIRStringOps::copyTerminated( view, m_pszStorage + m_nLength, m_nCapacity - m_nLength ) ) {
			return false;
		}
		m_nLength += view.getSize();
		return true;
	}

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

	void clear( void ) noexcept
	{
		m_nLength = 0;
		if ( m_nCapacity != 0 ) {
			m_pszStorage[0] = '\0';
		}
	}


	[[nodiscard]] constexpr uint32_t size( void ) const noexcept { return m_nLength; }
	[[nodiscard]] constexpr bool empty( void ) const noexcept { return size() == 0; }
	[[nodiscard]] constexpr uint32_t capacity( void ) const noexcept { return m_nCapacity == 0 ? 0 : m_nCapacity - 1; }
	[[nodiscard]] constexpr const char *data( void ) const noexcept { return m_pszStorage; }
	[[nodiscard]] constexpr const char *c_str( void ) const noexcept { return data(); }
	[[nodiscard]] bool try_push_back( char nByte ) noexcept
	{
		return tryAppend( { &nByte, 1 } );
	}

	// Fallible STL-style aliases; legacy names remain source-compatible.
	[[nodiscard]] bool try_append( SIRStringView view ) noexcept
	{
		return tryAppend( view );
	}

	[[nodiscard]] bool try_append_unsigned( uint64_t nValue ) noexcept
	{
		return tryAppendUnsigned( nValue );
	}

	[[nodiscard]] bool try_append_batch( const SIRStringView *pViews, uint32_t nCount ) noexcept
	{
		return tryAppendBatch( pViews, nCount );
	}

	[[nodiscard]] bool try_append_generated( uint32_t nBytes, void ( *pfnWrite )( char *, uint32_t, void * ) noexcept, void *pContext ) noexcept
	{
		return tryAppendGenerated( nBytes, pfnWrite, pContext );
	}

private:
	char *m_pszStorage;
	uint32_t m_nCapacity;
	uint32_t m_nLength{};
};

#endif // __SIR_STRING_BUILDER_H__
