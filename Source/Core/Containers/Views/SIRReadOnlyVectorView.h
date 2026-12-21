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

#ifndef __SIR_READONLYVECTORVIEW_H__
#define __SIR_READONLYVECTORVIEW_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRSpan.h>

#include <Core/Base/SIRAssertCore.h>

// The read-only vector view retains a 32-bit length and strict subview bounds.
template <typename T>
class SIRReadOnlyVectorView : public SIRSpan<const T, uint32_t>
{
	using Base = SIRSpan<const T, uint32_t>;

public:
	using const_reference = const T&;
	using const_pointer = const T *;

	explicit constexpr SIRReadOnlyVectorView() noexcept
		: Base( nullptr, 0 )
	{
	}

	constexpr SIRReadOnlyVectorView( const T *pData, uint32_t nSize )
		: Base( pData, pData != nullptr ? nSize : 0 )
	{
		SIR_ASSERT( ( pData != nullptr || nSize == 0 ) && "SIRReadOnlyVectorView::SIRReadOnlyVectorView: pData != nullptr || nSize == 0" );
	}

	constexpr SIRReadOnlyVectorView( const SIRReadOnlyVectorView& ) noexcept = default;
	constexpr SIRReadOnlyVectorView( SIRReadOnlyVectorView&& ) noexcept = default;
	constexpr SIRReadOnlyVectorView& operator=( const SIRReadOnlyVectorView& ) noexcept = default;
	constexpr SIRReadOnlyVectorView& operator=( SIRReadOnlyVectorView&& ) noexcept = default;
	~SIRReadOnlyVectorView( void ) = default;

	constexpr SIRReadOnlyVectorView subview( uint32_t nOffset, uint32_t nCount ) const noexcept
	{
		if ( !SIRViewOps::fits( this->size(), nOffset, nCount ) ) {
			return SIRReadOnlyVectorView();
		}
		return { this->data() == nullptr ? nullptr : this->data() + nOffset, nCount };
	}
};
#endif // __SIR_READONLYVECTORVIEW_H__
