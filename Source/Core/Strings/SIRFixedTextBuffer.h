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

#ifndef __SIR_FIXEDTEXTBUFFER_H__
#define __SIR_FIXEDTEXTBUFFER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRIndexViewOps.h>

#include <Core/Base/SIRStringView.h>
#include <Core/Algorithms/SIRStringOps.h>

// Unpublished fixed text scratch / literal descriptor; no pool identity or ownership.
// Capacity counts payload bytes; one additional byte is reserved for the terminator.
template <auto nCapacityValue>
class SIRFixedTextBuffer final
{
	static constexpr uint32_t nCapacity = SIRTemplateExtent<nCapacityValue>::template as<uint32_t>();

public:
	constexpr explicit SIRFixedTextBuffer( void ) noexcept;
	constexpr explicit SIRFixedTextBuffer( const SIRFixedTextBuffer& other ) noexcept;
	constexpr explicit SIRFixedTextBuffer( SIRFixedTextBuffer&& other ) noexcept;
	~SIRFixedTextBuffer() noexcept = default;

	SIRFixedTextBuffer& operator=( const SIRFixedTextBuffer& other ) noexcept;
	SIRFixedTextBuffer& operator=( SIRFixedTextBuffer&& other ) noexcept;

	[[nodiscard]] constexpr uint32_t getCapacity( void ) const noexcept
	{
		return nCapacity;
	}

	[[nodiscard]] constexpr uint32_t getByteLength( void ) const noexcept
	{
		if constexpr ( nCapacity <= 255 ) {
			return nCapacity - static_cast<uint8_t>( m_szData[nCapacity] );
		}
		uint32_t nLength = 0;
		for ( uint32_t iByte = 0; iByte < LENGTH_BYTES; ++iByte ) {
			nLength |= static_cast<uint32_t>( static_cast<uint8_t>( m_szData[static_cast<size_t>( nCapacity ) + 1 + iByte] ) ) << ( iByte * 8 );
		}
		return nLength;
	}

	[[nodiscard]] constexpr const char *cStr( void ) const noexcept
	{
		return m_szData;
	}

	[[nodiscard]] constexpr SIRStringView getView( void ) const noexcept
	{
		return { m_szData, getByteLength() };
	}

	[[nodiscard]] bool tryAssign( SIRStringView view ) noexcept;
	[[nodiscard]] bool tryAppend( SIRStringView view ) noexcept;
	constexpr void clear( void ) noexcept;

	void formatPrintf( const char *pszFormat, ... ) noexcept
	{
		va_list args;
		va_start( args, pszFormat );
		const int nWritten = std::vsnprintf( m_szData, static_cast<size_t>( nCapacity ) + 1, pszFormat, args );
		va_end( args );
		const uint32_t nLength = nWritten < 0 ? 0 : ( static_cast<uint32_t>( nWritten ) > nCapacity ? nCapacity : static_cast<uint32_t>( nWritten ) );
		m_szData[nLength] = '\0';
		setLength( nLength );
	}


	using size_type = uint32_t;
	using value_type = char;
	using const_iterator = const char *;

	[[nodiscard]] constexpr uint32_t size( void ) const noexcept { return getByteLength(); }
	[[nodiscard]] constexpr uint32_t length( void ) const noexcept { return size(); }
	[[nodiscard]] static constexpr uint32_t capacity( void ) noexcept { return nCapacity; }
	[[nodiscard]] constexpr bool empty( void ) const noexcept { return size() == 0; }
	[[nodiscard]] constexpr const char *data( void ) const noexcept { return m_szData; }
	[[nodiscard]] constexpr const char *c_str( void ) const noexcept { return data(); }
	[[nodiscard]] constexpr const_iterator begin( void ) const noexcept { return data(); }
	[[nodiscard]] constexpr const_iterator end( void ) const noexcept { return data() + size(); }
	[[nodiscard]] constexpr const_iterator cbegin( void ) const noexcept { return begin(); }
	[[nodiscard]] constexpr const_iterator cend( void ) const noexcept { return end(); }

	[[nodiscard]] constexpr bool try_at( uint32_t iIndex, const char *& rpByte ) const noexcept
	{
		rpByte = iIndex < size() ? data() + iIndex : nullptr;
		return rpByte != nullptr;
	}

	[[nodiscard]] constexpr char operator[]( uint32_t iIndex ) const
	{
		SIR_ASSERT( iIndex < size() && "SIRFixedTextBuffer: index out of range" );
		return m_szData[iIndex];
	}

	[[nodiscard]] constexpr char at( uint32_t iIndex ) const
	{
		SIR_CHECK( iIndex < size() && "SIRFixedTextBuffer::at: index out of range" );
		return m_szData[iIndex];
	}

	template <size_t N>
	[[nodiscard]] constexpr bool try_assign_literal( const char ( &szText )[N] ) noexcept
	{
		if ( N - 1 > nCapacity || szText[N - 1] != '\0' ) {
			return false;
		}
		for ( size_t iByte = 0; iByte < N; ++iByte ) {
			m_szData[iByte] = szText[iByte];
		}
		setLength( static_cast<uint32_t>( N - 1 ) );
		return true;
	}

	[[nodiscard]] constexpr bool try_push_back( char nValue ) noexcept
	{
		const uint32_t nLength = size();
		if ( nLength == nCapacity ) {
			return false;
		}
		m_szData[nLength] = nValue;
		m_szData[nLength + 1] = '\0';
		setLength( nLength + 1 );
		return true;
	}

	[[nodiscard]] constexpr bool try_pop_back( void ) noexcept
	{
		const uint32_t nLength = size();
		if ( nLength == 0 ) {
			return false;
		}
		m_szData[nLength - 1] = '\0';
		setLength( nLength - 1 );
		return true;
	}

	void push_back( char nValue )
	{
		SIR_CHECK( try_push_back( nValue ) && "SIRFixedTextBuffer: capacity exhausted" );
	}

	void pop_back( void )
	{
		SIR_CHECK( try_pop_back() && "SIRFixedTextBuffer: empty string" );
	}

	void assign( SIRStringView view )
	{
		SIR_CHECK( tryAssign( view ) && "SIRFixedTextBuffer: assignment failed" );
	}

	void append( SIRStringView view )
	{
		SIR_CHECK( tryAppend( view ) && "SIRFixedTextBuffer: append failed" );
	}

	// Fallible STL-style aliases; legacy names remain source-compatible.
	[[nodiscard]] bool try_assign( SIRStringView view ) noexcept
	{
		return tryAssign( view );
	}

	[[nodiscard]] bool try_append( SIRStringView view ) noexcept
	{
		return tryAppend( view );
	}

private:
	static_assert( nCapacity < UINT32_MAX, "Terminator must fit" );
	static constexpr uint32_t LENGTH_BYTES = nCapacity <= 255 ? 0 : ( nCapacity <= 65535 ? 2 : 4 );
	static_assert( static_cast<uint64_t>( nCapacity ) + 1 + LENGTH_BYTES <= SIZE_MAX, "Storage must be addressable" );
	constexpr void setLength( uint32_t nLength ) noexcept;
	char m_szData[static_cast<size_t>( nCapacity ) + 1 + LENGTH_BYTES];
};

template <auto nCapacityValue>
SIR_FORCEINLINE constexpr SIRFixedTextBuffer<nCapacityValue>::SIRFixedTextBuffer( void ) noexcept
	: m_szData{}
{
	clear();
}

template <auto nCapacityValue>
SIR_FORCEINLINE constexpr SIRFixedTextBuffer<nCapacityValue>::SIRFixedTextBuffer( const SIRFixedTextBuffer& other ) noexcept
	: m_szData{}
{
	const uint32_t nLength = other.getByteLength();
	for ( uint32_t iByte = 0; iByte <= nLength; ++iByte ) {
		m_szData[iByte] = other.m_szData[iByte];
	}
	setLength( nLength );
}

template <auto nCapacityValue>
constexpr SIRFixedTextBuffer<nCapacityValue>::SIRFixedTextBuffer( SIRFixedTextBuffer&& other ) noexcept
	: SIRFixedTextBuffer( static_cast<const SIRFixedTextBuffer&>( other ) )
{
}

template <auto nCapacityValue>
SIRFixedTextBuffer<nCapacityValue>& SIRFixedTextBuffer<nCapacityValue>::operator=( const SIRFixedTextBuffer& other ) noexcept
{
	if ( this != &other ) {
		const uint32_t nLength = other.getByteLength();
		memcpy( m_szData, other.m_szData, nLength + 1 );
		setLength( nLength );
	}
	return *this;
}

template <auto nCapacityValue>
SIRFixedTextBuffer<nCapacityValue>& SIRFixedTextBuffer<nCapacityValue>::operator=( SIRFixedTextBuffer&& other ) noexcept
{
	return operator=( static_cast<const SIRFixedTextBuffer&>( other ) );
}

template <auto nCapacityValue>
constexpr void SIRFixedTextBuffer<nCapacityValue>::setLength( uint32_t nLength ) noexcept
{
	if constexpr ( nCapacity <= 255 ) {
		m_szData[nCapacity] = static_cast<char>( nCapacity - nLength );
	} else {
		for ( uint32_t iByte = 0; iByte < LENGTH_BYTES; ++iByte ) {
			m_szData[static_cast<size_t>( nCapacity ) + 1 + iByte] = static_cast<char>( ( nLength >> ( iByte * 8 ) ) & 255 );
		}
	}
}

template <auto nCapacityValue>
bool SIRFixedTextBuffer<nCapacityValue>::tryAssign( SIRStringView view ) noexcept
{
	const bool eResult = SIRStringOps::copyTerminated( view, m_szData, nCapacity + 1 );
	if ( eResult ) {
		setLength( view.getSize() );
	}
	return eResult;
}

template <auto nCapacityValue>
bool SIRFixedTextBuffer<nCapacityValue>::tryAppend( SIRStringView view ) noexcept
{
	const uint32_t nOld = getByteLength();
	const bool eResult = SIRStringOps::copyTerminated( view, m_szData + nOld, nCapacity - nOld + 1 );
	if ( eResult ) {
		setLength( nOld + view.getSize() );
	}
	return eResult;
}

template <auto nCapacityValue>
constexpr void SIRFixedTextBuffer<nCapacityValue>::clear( void ) noexcept
{
	setLength( 0 );
	m_szData[0] = '\0';
}

#endif // __SIR_FIXEDTEXTBUFFER_H__
