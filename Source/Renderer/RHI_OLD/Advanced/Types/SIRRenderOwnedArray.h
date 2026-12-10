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

#ifndef __SIR_RENDER_OWNED_ARRAY_H__
#define __SIR_RENDER_OWNED_ARRAY_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../../Common/Types/SIRRenderTypes.h"
#include <new>

// Construction-time array storage. No borrowed spans or per-element allocations.
// Replace the allocation primitive with the engine allocator when integrating Core.
template <typename T>
struct SIRRenderOwnedArray
{
	SIRRenderOwnedArray() noexcept = default;
	SIRRenderOwnedArray( const SIRRenderOwnedArray& ) = delete;
	SIRRenderOwnedArray& operator=( const SIRRenderOwnedArray& ) = delete;

	~SIRRenderOwnedArray() noexcept
	{
		delete[] m_pData;
	}

	bool assign( SIRSpan<const T> source ) noexcept
	{
		const size_t nCount = source.getSize();
		if ( nCount > SIZE_MAX / sizeof( T ) ) {
			return false;
		}
		T *pData = nCount ? new ( std::nothrow ) T[nCount]{} : nullptr;
		if ( nCount && !pData ) {
			return false;
		}
		for ( size_t i = 0; i < nCount; ++i ) {
			pData[i] = source[i];
		}
		delete[] m_pData;
		m_pData = pData;
		m_nCount = nCount;
		return true;
	}

	SIRSpan<const T> view( void ) const noexcept
	{
		return { m_pData, m_nCount };
	}

	size_t size( void ) const noexcept
	{
		return m_nCount;
	}

	T& operator[]( size_t nIndex ) noexcept
	{
		return m_pData[nIndex];
	}

	const T& operator[]( size_t nIndex ) const noexcept
	{
		return m_pData[nIndex];
	}

private:
	T *m_pData{};
	size_t m_nCount{};
};

#endif // __SIR_RENDER_OWNED_ARRAY_H__
