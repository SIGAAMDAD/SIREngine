// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_READONLYVECTORVIEW_H__
#define __SIR_READONLYVECTORVIEW_H__

#include <Core/Containers/Views/SIRSpan.h>

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>

// The read-only vector view retains a 32-bit length and strict subview bounds.
template <typename T>
class SIRReadOnlyVectorView : public SIRSpan<const T, uint32_t>
{
	using Base = SIRSpan<const T, uint32_t>;

public:
	using const_reference = const T&;
	using const_pointer = const T *;

	explicit SIRReadOnlyVectorView() noexcept
		: Base( nullptr, 0 )
	{
	}

	SIRReadOnlyVectorView( const T *pData, uint32_t nSize ) noexcept
		: Base( pData, pData != nullptr ? nSize : 0 )
	{
		SIR_ASSERT( pData != nullptr || nSize == 0 );
	}

	SIRReadOnlyVectorView subview( uint32_t nOffset, uint32_t nCount ) const noexcept
	{
		if ( !SIRViewOps::fits( this->size(), nOffset, nCount ) ) {
			return SIRReadOnlyVectorView();
		}
		return { this->data() == nullptr ? nullptr : this->data() + nOffset, nCount };
	}
};
#endif // __SIR_READONLYVECTORVIEW_H__
