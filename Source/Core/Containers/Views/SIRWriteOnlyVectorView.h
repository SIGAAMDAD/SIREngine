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

#ifndef __SIR_WRITEONLYVECTORVIEW_H__
#define __SIR_WRITEONLYVECTORVIEW_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Detail/SIRContainerValidation.h>
#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/Base/SIRIndexViewOps.h>

#include <cstring>


#include <Core/Memory/Storage/SIRStorageTypes.h>
#include <stdint.h>
#include <type_traits>
#include <utility>

template <typename T>
class SIRWriteOnlyVectorView
{
public:
	using size_type = uint32_t;

	constexpr bool empty( void ) const noexcept
	{
		return size() == 0;
	}

	using value_type = T;

	explicit constexpr SIRWriteOnlyVectorView( void ) noexcept = default;

	constexpr SIRWriteOnlyVectorView( const SIRWriteOnlyVectorView& ) noexcept = default;
	constexpr SIRWriteOnlyVectorView( SIRWriteOnlyVectorView&& ) noexcept = default;
	constexpr SIRWriteOnlyVectorView& operator=( const SIRWriteOnlyVectorView& ) noexcept = default;
	constexpr SIRWriteOnlyVectorView& operator=( SIRWriteOnlyVectorView&& ) noexcept = default;
	~SIRWriteOnlyVectorView( void ) = default;

	constexpr SIRWriteOnlyVectorView( T *pData, uint32_t nSize ) noexcept
		: m_pData( pData ),
		  m_nSize( pData != nullptr ? nSize : 0 )
	{
	}

	constexpr uint32_t size( void ) const noexcept
	{
		return m_nSize;
	}

	constexpr bool try_write( uint32_t iIndex, const T& rValue ) noexcept
	{
		static_assert( std::is_nothrow_copy_assignable<T>::value, "Write view requires nothrow copy assignment" );
		SIR_CONTAINER_TRY_REQUIRE( !( iIndex >= m_nSize ), false );
		m_pData[iIndex] = rValue;
		return true;
	}

	constexpr bool try_write_range( uint32_t iOffset, const T *pValues, uint32_t nCount ) noexcept
	{
		static_assert( std::is_nothrow_copy_assignable<T>::value, "Write view requires nothrow copy assignment" );
		SIR_CONTAINER_TRY_REQUIRE( !( !SIRViewOps::fits( m_nSize, iOffset, nCount ) || ( nCount != 0 && pValues == nullptr ) ), false );
		if constexpr ( std::is_scalar<T>::value && !std::is_volatile<T>::value ) {
			if ( nCount != 0 ) {
				T *pDestination = m_pData + iOffset;
				const size_t nBytes = size_t( nCount ) * sizeof( T );
				const uintptr_t nDestination = reinterpret_cast<uintptr_t>( pDestination );
				const uintptr_t nSource = reinterpret_cast<uintptr_t>( pValues );
				if ( nDestination <= nSource || nDestination - nSource >= nBytes ) {
					SIRMemoryOps::moveBytes( pDestination, pValues, nBytes );
					return true;
				}
			}
		}
		for ( uint32_t i = 0; i < nCount; ++i ) {
			m_pData[iOffset + i] = pValues[i];
		}
		return true;
	}

private:
	T *m_pData = nullptr;
	uint32_t m_nSize = 0;
};

#endif // __SIR_WRITEONLYVECTORVIEW_H__
