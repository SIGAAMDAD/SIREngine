// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_WRITEONLYVECTORVIEW_H__
#define __SIR_WRITEONLYVECTORVIEW_H__

#include <Core/Containers/Detail/SIRContainerValidation.h>
#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/Containers/Detail/SIRIndexViewOps.h>
#include <Core/SIRPCH.h>
#include <cstring>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Storage/SIRStorageTypes.h>
#include <stdint.h>
#include <type_traits>
#include <utility>

template <typename T>
class SIRWriteOnlyVectorView
{
public:
	using size_type = uint32_t;

	bool empty( void ) const noexcept
	{
		return size() == 0;
	}

	using value_type = T;

	explicit SIRWriteOnlyVectorView( void ) noexcept = default;

	SIRWriteOnlyVectorView( T *pData, uint32_t nSize ) noexcept
		: m_pData( pData ),
		  m_nSize( pData != nullptr ? nSize : 0 )
	{
	}

	uint32_t size( void ) const noexcept
	{
		return m_nSize;
	}

	bool try_write( uint32_t iIndex, const T& rValue ) noexcept
	{
		static_assert( std::is_nothrow_copy_assignable<T>::value, "Write view requires nothrow copy assignment" );
		SIR_CONTAINER_REQUIRE( !( iIndex >= m_nSize ), false );
		m_pData[iIndex] = rValue;
		return true;
	}

	bool try_write_range( uint32_t iOffset, const T *pValues, uint32_t nCount ) noexcept
	{
		static_assert( std::is_nothrow_copy_assignable<T>::value, "Write view requires nothrow copy assignment" );
		SIR_CONTAINER_REQUIRE( !( !SIRViewOps::fits( m_nSize, iOffset, nCount ) || ( nCount != 0 && pValues == nullptr ) ), false );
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
