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

#ifndef __SIR_SPAN_H__
#define __SIR_SPAN_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRAssertCore.h>

#include <Core/Base/SIRIndexViewOps.h>
#include <iterator>
#include <limits>
#include <type_traits>
#include <assert.h>
#include <stddef.h>

template <typename T, typename Size = size_t>
class SIRSpan
{
public:
	using size_type = Size;

	using value_type = typename std::remove_cv<T>::type;
	using difference_type = ptrdiff_t;
	using pointer = T *;
	using reference = T&;
	using iterator = T *;
	using const_iterator = const T *;
	using reverse_iterator = std::reverse_iterator<iterator>;
	using const_reverse_iterator = std::reverse_iterator<const_iterator>;

	reverse_iterator rbegin( void ) const noexcept
	{
		return reverse_iterator( end() );
	}

	reverse_iterator rend( void ) const noexcept
	{
		return reverse_iterator( begin() );
	}

	const_reverse_iterator crbegin( void ) const noexcept
	{
		return const_reverse_iterator( cend() );
	}

	const_reverse_iterator crend( void ) const noexcept
	{
		return const_reverse_iterator( cbegin() );
	}

	constexpr iterator begin( void ) const noexcept
	{
		return data();
	}

	constexpr iterator end( void ) const noexcept
	{
		return data() == nullptr ? nullptr : data() + size();
	}

	constexpr const_iterator cbegin( void ) const noexcept
	{
		return begin();
	}

	constexpr const_iterator cend( void ) const noexcept
	{
		return end();
	}

	constexpr T *try_at( size_t iIndex ) const noexcept
	{
		return iIndex < size() ? data() + iIndex : nullptr;
	}

	constexpr T& front( void ) const noexcept
	{
		SIR_ASSERT( !empty() );
		return data()[0];
	}

	constexpr T& back( void ) const noexcept
	{
		SIR_ASSERT( !empty() );
		return data()[size() - 1];
	}

	SIRSpan( void ) noexcept = default;

	constexpr SIRSpan( const SIRSpan& ) noexcept = default;
	constexpr SIRSpan( SIRSpan&& ) noexcept = default;
	constexpr SIRSpan& operator=( const SIRSpan& ) noexcept = default;
	constexpr SIRSpan& operator=( SIRSpan&& ) noexcept = default;
	~SIRSpan( void ) = default;

	constexpr explicit SIRSpan( T *pData, Size nSize ) noexcept;

	template <typename U, typename = std::enable_if_t<std::is_convertible_v<U ( * )[], T ( * )[]>>>
	SIR_FORCEINLINE constexpr SIRSpan( const SIRSpan<U, Size>& span ) noexcept
		: m_pData( span.data() ),
		  m_nSize( span.size() )
	{
	}

	constexpr T& operator[]( size_t nIndex ) const noexcept;
	constexpr T *data( void ) const noexcept;

	constexpr Size size( void ) const noexcept;
	constexpr size_t size_bytes( void ) const noexcept;
	constexpr bool empty( void ) const noexcept;

	constexpr T *try_front( void ) const noexcept
	{
		return try_at( 0 );
	}

	constexpr T *try_back( void ) const noexcept
	{
		return empty() ? nullptr : try_at( size() - 1 );
	}

	constexpr SIRSpan first( size_t nCount ) const noexcept
	{
		return nCount <= size() ? subspan( 0, nCount ) : SIRSpan{};
	}

	constexpr SIRSpan last( size_t nCount ) const noexcept
	{
		return nCount <= size() ? subspan( size() - nCount, nCount ) : SIRSpan{};
	}

	template <size_t N>
	constexpr SIRSpan( T ( &rArray )[N] ) noexcept
		: m_pData( rArray ),
		  m_nSize( static_cast<Size>( N ) )
	{
		static_assert( N <= std::numeric_limits<Size>::max(), "Array exceeds span capacity" );
	}

	constexpr SIRSpan subspan( size_t nOffset, size_t nCount ) const noexcept;

private:
	// Default initialization leaves the range unspecified; value initialization creates an empty view.
	T *m_pData;
	Size m_nSize;
};

static_assert( std::is_trivial<SIRSpan<int>>::value && std::is_standard_layout<SIRSpan<int>>::value, "SIRSpan must remain a trivial, standard-layout view" );

template <typename T, typename Size>
SIR_FORCEINLINE constexpr SIRSpan<T, Size>::SIRSpan( T *pData, Size nSize ) noexcept
	: m_pData( pData ),
	  m_nSize( nSize )
{
}

template <typename T, typename Size>
SIR_FORCEINLINE constexpr T& SIRSpan<T, Size>::operator[]( size_t nIndex ) const noexcept
{
	SIR_ASSERT( nIndex < m_nSize );
	return m_pData[nIndex];
}

template <typename T, typename Size>
SIR_FORCEINLINE constexpr T *SIRSpan<T, Size>::data( void ) const noexcept
{
	return m_pData;
}

template <typename T, typename Size>
SIR_FORCEINLINE constexpr Size SIRSpan<T, Size>::size( void ) const noexcept
{
	return m_nSize;
}

template <typename T, typename Size>
SIR_FORCEINLINE constexpr bool SIRSpan<T, Size>::empty( void ) const noexcept
{
	return m_nSize == 0;
}

template <typename T, typename Size>
constexpr size_t SIRSpan<T, Size>::size_bytes( void ) const noexcept
{
	return m_nSize * sizeof( T );
}

template <typename T, typename Size>
constexpr SIRSpan<T, Size> SIRSpan<T, Size>::subspan( size_t nOffset, size_t nCount ) const noexcept
{
	if ( nOffset > m_nSize ) {
		return SIRSpan<T, Size>{};
	}

	const size_t nNewSize = SIRViewOps::clamp_count( m_nSize, nOffset, nCount );

	return SIRSpan<T, Size>( m_pData == nullptr ? nullptr : m_pData + nOffset, static_cast<Size>( nNewSize ) );
}

#endif // __SIR_SPAN_H__
