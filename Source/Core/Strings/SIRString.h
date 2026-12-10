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

#ifndef __SIR_STRING_H__
#define __SIR_STRING_H__

#include <Core/SIRPCH.h>
#include <Core/Algorithms/SIRMemoryOps.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>

#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Strings/SIRStringOps.h>
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <new>
#include <stdlib.h>
#include <utility>

// Byte-oriented UTF-8 storage; operations use byte offsets, not code points.
// All dynamic allocations use the supplied memory domain. The terminating
// NUL is always present, including when the value contains embedded NULs.
//
// Fallible try* operations return bool without modifying the
// string on allocation failure. Convenience methods terminate on contract failure.
class SIRString
{
public:
	using size_type = uint32_t;
	using iterator = char *;
	using const_iterator = const char *;

	static constexpr size_type npos = std::numeric_limits<uint32_t>::max();

	explicit SIRString( const SIRContainerAllocator *pAllocator ) noexcept
		: m_pAllocator( pAllocator ),
		  m_nLength( 0 ),
		  m_nCapacity( INLINE_CAPACITY )
	{
		m_szInline[0] = '\0';
	}

	SIRString( const SIRContainerAllocator *pAllocator, const char *szText )
		: SIRString( szText, pAllocator )
	{
	}

	SIRString( const char *szText, const SIRContainerAllocator *pAllocator )
		: SIRString( pAllocator )
	{
		assign( szText );
	}

	SIRString( const char *pBytes, size_type nBytes, const SIRContainerAllocator *pAllocator )
		: SIRString( pAllocator )
	{
		assign( pBytes, nBytes );
	}

	SIRString( SIRStringView text, const SIRContainerAllocator *pAllocator )
		: SIRString( pAllocator )
	{
		assign( text );
	}

	SIRString( size_type nCount, char nValue, const SIRContainerAllocator *pAllocator )
		: SIRString( pAllocator )
	{
		assign( nCount, nValue );
	}

	SIRString( const SIRString& other )
		: SIRString( other.m_pAllocator )
	{
		assign( other );
	}

	SIRString( const SIRString& other, const SIRContainerAllocator *pAllocator )
		: SIRString( pAllocator )
	{
		assign( other );
	}

	SIRString( SIRString&& other ) noexcept
		: m_pAllocator( other.m_pAllocator ),
		  m_nLength( other.m_nLength ),
		  m_nCapacity( other.m_nCapacity )
	{
		if ( other.isInline() ) {
			memcpy( m_szInline, other.m_szInline, m_nLength + 1 );
		} else {
			m_pHeap = other.m_pHeap;
		}

		other.resetInline();
	}

	~SIRString( void ) noexcept
	{
		release();
	}

	SIRString& operator=( const SIRString& other )
	{
		if ( this != &other ) {
			assign( other );
		}
		return *this;
	}

	// Move assignment transfers the source's allocator domain along with its
	// allocation. Copy assignment retains the destination's allocator domain.
	SIRString& operator=( SIRString&& other ) noexcept
	{
		if ( this != &other ) {
			release();
			m_pAllocator = other.m_pAllocator;
			m_nLength = other.m_nLength;
			m_nCapacity = other.m_nCapacity;

			if ( other.isInline() ) {
				memcpy( m_szInline, other.m_szInline, m_nLength + 1 );
			} else {
				m_pHeap = other.m_pHeap;
			}

			other.resetInline();
		}
		return *this;
	}

	SIRString& operator=( const char *szText )
	{
		assign( szText );
		return *this;
	}

	SIRString& operator=( SIRStringView text )
	{
		assign( text );
		return *this;
	}

	SIRString& operator=( char nValue )
	{
		assign( 1, nValue );
		return *this;
	}

	const SIRContainerAllocator *getAllocator( void ) const noexcept
	{
		return m_pAllocator;
	}

	size_type size( void ) const noexcept
	{
		return m_nLength;
	}

	size_type length( void ) const noexcept
	{
		return m_nLength;
	}

	size_type getByteLength( void ) const noexcept
	{
		return m_nLength;
	}

	bool empty( void ) const noexcept
	{
		return m_nLength == 0;
	}

	// Usable character slots, excluding the terminating NUL.
	size_type capacity( void ) const noexcept
	{
		return m_nCapacity - 1;
	}

	// Backward-compatible: physical byte capacity, including the NUL slot.
	size_type getCapacity( void ) const noexcept
	{
		return m_nCapacity;
	}

	static constexpr size_type max_size( void ) noexcept
	{
		return std::numeric_limits<uint32_t>::max() - 1;
	}

	char *data( void ) noexcept
	{
		return isInline() ? m_szInline : m_pHeap;
	}

	const char *data( void ) const noexcept
	{
		return isInline() ? m_szInline : m_pHeap;
	}

	const char *c_str( void ) const noexcept
	{
		return data();
	}

	const char *cStr( void ) const noexcept
	{
		return data();
	}

	SIRStringView getView( void ) const noexcept
	{
		return { data(), m_nLength };
	}

	SIRContainerFootprint getFootprint( void ) const noexcept
	{
		return { INLINE_CAPACITY, isInline() ? 0u : m_nCapacity, 0, 0, static_cast<uint64_t>( m_nLength ) + 1 };
	}

	iterator begin( void ) noexcept
	{
		return data();
	}

	const_iterator begin( void ) const noexcept
	{
		return data();
	}

	const_iterator cbegin( void ) const noexcept
	{
		return data();
	}

	iterator end( void ) noexcept
	{
		return data() + m_nLength;
	}

	const_iterator end( void ) const noexcept
	{
		return data() + m_nLength;
	}

	const_iterator cend( void ) const noexcept
	{
		return data() + m_nLength;
	}

	char& operator[]( size_type iIndex ) noexcept
	{
		SIR_ASSERT( iIndex <= m_nLength );
		return data()[iIndex];
	}

	const char& operator[]( size_type iIndex ) const noexcept
	{
		SIR_ASSERT( iIndex <= m_nLength );
		return data()[iIndex];
	}

	bool tryGetByte( size_type iIndex, char *pResult ) const noexcept
	{
		if ( iIndex >= m_nLength || pResult == nullptr ) {
			return false;
		}

		*pResult = data()[iIndex];
		return true;
	}

	char& at( size_type iIndex )
	{
		if ( iIndex >= m_nLength ) {
			SIR_CHECK( false );
		}
		return data()[iIndex];
	}

	const char& at( size_type iIndex ) const
	{
		if ( iIndex >= m_nLength ) {
			SIR_CHECK( false );
		}
		return data()[iIndex];
	}

	char& front( void ) noexcept
	{
		SIR_ASSERT( !empty() );
		return data()[0];
	}

	const char& front( void ) const noexcept
	{
		SIR_ASSERT( !empty() );
		return data()[0];
	}

	char& back( void ) noexcept
	{
		SIR_ASSERT( !empty() );
		return data()[m_nLength - 1];
	}

	const char& back( void ) const noexcept
	{
		SIR_ASSERT( !empty() );
		return data()[m_nLength - 1];
	}

	bool tryReserve( size_type nCharacters ) noexcept
	{
		if ( nCharacters > max_size() ) {
			return false;
		}
		return tryReserveBytes( nCharacters + 1 );
	}

	void reserve( size_type nCharacters )
	{
		checkResult( tryReserve( nCharacters ) );
	}

	bool tryShrinkToFit( void ) noexcept
	{
		if ( isInline() || m_nCapacity == m_nLength + 1 ) {
			return true;
		}

		if ( m_nLength + 1 <= INLINE_CAPACITY ) {
			char *pOld = m_pHeap;
			size_type nOldCapacity = m_nCapacity;
			memcpy( m_szInline, pOld, m_nLength + 1 );
			m_nCapacity = INLINE_CAPACITY;
			SIRRawStorage::deallocate( m_pAllocator, pOld, nOldCapacity, alignof( char ) );
			return true;
		}

		void *pMemory = nullptr;
		const size_type nRequired = m_nLength + 1;
		bool eResult = SIRRawStorage::tryAllocate( m_pAllocator, nRequired, alignof( char ), &pMemory );
		if ( !eResult ) {
			return eResult;
		}

		memcpy( pMemory, m_pHeap, nRequired );
		SIRRawStorage::deallocate( m_pAllocator, m_pHeap, m_nCapacity, alignof( char ) );
		m_pHeap = static_cast<char *>( pMemory );
		m_nCapacity = nRequired;
		return true;
	}

	void shrink_to_fit( void )
	{
		checkResult( tryShrinkToFit() );
	}

	void clear( void ) noexcept
	{
		m_nLength = 0;
		data()[0] = '\0';
	}

	bool tryResize( size_type nCharacters, char nValue = '\0' ) noexcept
	{
		if ( nCharacters > max_size() ) {
			return false;
		}
		if ( nCharacters > m_nLength ) {
			bool eResult = tryEnsureCapacity( nCharacters + 1 );
			if ( !eResult ) {
				return eResult;
			}
			memset( data() + m_nLength, nValue, nCharacters - m_nLength );
		}

		m_nLength = nCharacters;
		data()[m_nLength] = '\0';
		return true;
	}

	void resize( size_type nCharacters, char nValue = '\0' )
	{
		checkResult( tryResize( nCharacters, nValue ) );
	}

	bool tryAppendChar( char nValue ) noexcept
	{
		if ( m_nLength == max_size() ) {
			return false;
		}

		bool eResult = tryEnsureCapacity( m_nLength + 2 );
		if ( !eResult ) {
			return eResult;
		}

		data()[m_nLength] = nValue;
		++m_nLength;
		data()[m_nLength] = '\0';
		return true;
	}

	bool tryAppendBytes( const char *pBytes, size_type nBytes ) noexcept
	{
		if ( nBytes == 0 ) {
			return true;
		}
		if ( pBytes == nullptr ) {
			return false;
		}
		if ( static_cast<uint64_t>( m_nLength ) + nBytes > max_size() ) {
			return false;
		}

		size_type iSource = 0;
		bool bAliased = sourceOffset( pBytes, &iSource );
		if ( bAliased && static_cast<uint64_t>( iSource ) + nBytes > static_cast<uint64_t>( m_nLength ) + 1 ) {
			return false;
		}

		bool eResult = tryEnsureCapacity( m_nLength + nBytes + 1 );
		if ( !eResult ) {
			return eResult;
		}

		char *pDestination = data() + m_nLength;
		if ( bAliased ) {
			SIRMemoryOps::moveBytes( pDestination, data() + iSource, nBytes );
		} else {
			memcpy( pDestination, pBytes, nBytes );
		}

		m_nLength += nBytes;
		data()[m_nLength] = '\0';
		return true;
	}

	bool tryAssignBytes( const char *pBytes, size_type nBytes ) noexcept
	{
		if ( pBytes == nullptr && nBytes != 0 ) {
			return false;
		}
		if ( nBytes > max_size() ) {
			return false;
		}

		size_type iSource = 0;
		bool bAliased = sourceOffset( pBytes, &iSource );
		if ( bAliased && static_cast<uint64_t>( iSource ) + nBytes > static_cast<uint64_t>( m_nLength ) + 1 ) {
			return false;
		}

		bool eResult = tryEnsureCapacity( nBytes + 1 );
		if ( !eResult ) {
			return eResult;
		}

		if ( nBytes != 0 ) {
			if ( bAliased ) {
				SIRMemoryOps::moveBytes( data(), data() + iSource, nBytes );
			} else {
				memcpy( data(), pBytes, nBytes );
			}
		}

		m_nLength = nBytes;
		data()[m_nLength] = '\0';
		return true;
	}

	bool tryAppend( const SIRString& other ) noexcept
	{
		return tryAppendBytes( other.data(), other.size() );
	}

	bool tryAppend( SIRStringView text ) noexcept
	{
		return tryAppendBytes( text.getData(), text.getSize() );
	}

	bool tryAppend( const char *szText ) noexcept
	{
		size_type nBytes = 0;
		bool eResult = tryTextLength( szText, &nBytes );
		return eResult ? tryAppendBytes( szText, nBytes ) : eResult;
	}

	bool tryAppend( size_type nCount, char nValue ) noexcept
	{
		if ( static_cast<uint64_t>( m_nLength ) + nCount > max_size() ) {
			return false;
		}

		bool eResult = tryEnsureCapacity( m_nLength + nCount + 1 );
		if ( !eResult ) {
			return eResult;
		}

		memset( data() + m_nLength, nValue, nCount );
		m_nLength += nCount;
		data()[m_nLength] = '\0';
		return true;
	}

	bool tryAssign( const SIRString& other ) noexcept
	{
		return tryAssignBytes( other.data(), other.size() );
	}

	bool tryAssign( SIRStringView text ) noexcept
	{
		return tryAssignBytes( text.getData(), text.getSize() );
	}

	bool tryAssign( const char *szText ) noexcept
	{
		size_type nBytes = 0;
		bool eResult = tryTextLength( szText, &nBytes );
		return eResult ? tryAssignBytes( szText, nBytes ) : eResult;
	}

	bool tryAssign( size_type nCount, char nValue ) noexcept
	{
		if ( nCount > max_size() ) {
			return false;
		}

		bool eResult = tryEnsureCapacity( nCount + 1 );
		if ( !eResult ) {
			return eResult;
		}

		memset( data(), nValue, nCount );
		m_nLength = nCount;
		data()[m_nLength] = '\0';
		return true;
	}

	SIRString& append( const SIRString& other )
	{
		checkResult( tryAppend( other ) );
		return *this;
	}

	SIRString& append( SIRStringView text )
	{
		checkResult( tryAppend( text ) );
		return *this;
	}

	SIRString& append( const char *szText )
	{
		checkResult( tryAppend( szText ) );
		return *this;
	}

	SIRString& append( const char *pBytes, size_type nBytes )
	{
		checkResult( tryAppendBytes( pBytes, nBytes ) );
		return *this;
	}

	SIRString& append( size_type nCount, char nValue )
	{
		checkResult( tryAppend( nCount, nValue ) );
		return *this;
	}

	SIRString& assign( const SIRString& other )
	{
		checkResult( tryAssign( other ) );
		return *this;
	}

	SIRString& assign( SIRStringView text )
	{
		checkResult( tryAssign( text ) );
		return *this;
	}

	SIRString& assign( const char *szText )
	{
		checkResult( tryAssign( szText ) );
		return *this;
	}

	SIRString& assign( const char *pBytes, size_type nBytes )
	{
		checkResult( tryAssignBytes( pBytes, nBytes ) );
		return *this;
	}

	SIRString& assign( size_type nCount, char nValue )
	{
		checkResult( tryAssign( nCount, nValue ) );
		return *this;
	}

	void push_back( char nValue )
	{
		checkResult( tryAppendChar( nValue ) );
	}

	void pop_back( void ) noexcept
	{
		SIR_ASSERT( !empty() );
		--m_nLength;
		data()[m_nLength] = '\0';
	}

	SIRString& operator+=( const SIRString& other )
	{
		return append( other );
	}

	SIRString& operator+=( SIRStringView text )
	{
		return append( text );
	}

	SIRString& operator+=( const char *szText )
	{
		return append( szText );
	}

	SIRString& operator+=( char nValue )
	{
		push_back( nValue );
		return *this;
	}

	bool tryInsertBytes( size_type iIndex, const char *pBytes, size_type nBytes ) noexcept
	{
		if ( iIndex > m_nLength ) {
			return false;
		}
		if ( nBytes == 0 ) {
			return true;
		}
		if ( pBytes == nullptr ) {
			return false;
		}
		if ( static_cast<uint64_t>( m_nLength ) + nBytes > max_size() ) {
			return false;
		}

		size_type iSource = 0;
		const bool bAliased = sourceOffset( pBytes, &iSource );
		if ( bAliased && static_cast<uint64_t>( iSource ) + nBytes > static_cast<uint64_t>( m_nLength ) + 1 ) {
			return false;
		}

		bool eResult = tryEnsureCapacity( m_nLength + nBytes + 1 );
		if ( !eResult ) {
			return eResult;
		}

		char *pBuffer = data();
		SIRMemoryOps::moveBytes( pBuffer + iIndex + nBytes, pBuffer + iIndex, m_nLength - iIndex + 1 );
		if ( bAliased ) {
			copyInsertedAlias( iIndex, iSource, nBytes );
		} else {
			memcpy( pBuffer + iIndex, pBytes, nBytes );
		}

		m_nLength += nBytes;
		pBuffer[m_nLength] = '\0';
		return true;
	}

	bool tryInsert( size_type iIndex, const SIRString& other ) noexcept
	{
		return tryInsertBytes( iIndex, other.data(), other.size() );
	}

	bool tryInsert( size_type iIndex, SIRStringView text ) noexcept
	{
		if ( text.getSize() > max_size() ) {
			return false;
		}
		return tryInsertBytes( iIndex, text.getData(), static_cast<size_type>( text.getSize() ) );
	}

	bool tryInsert( size_type iIndex, const char *szText ) noexcept
	{
		size_type nBytes = 0;
		bool eResult = tryTextLength( szText, &nBytes );
		return eResult ? tryInsertBytes( iIndex, szText, nBytes ) : eResult;
	}

	bool tryInsert( size_type iIndex, size_type nCount, char nValue ) noexcept
	{
		if ( iIndex > m_nLength ) {
			return false;
		}
		if ( static_cast<uint64_t>( m_nLength ) + nCount > max_size() ) {
			return false;
		}

		bool eResult = tryEnsureCapacity( m_nLength + nCount + 1 );
		if ( !eResult ) {
			return eResult;
		}

		SIRMemoryOps::moveBytes( data() + iIndex + nCount, data() + iIndex, m_nLength - iIndex + 1 );
		memset( data() + iIndex, nValue, nCount );
		m_nLength += nCount;
		return true;
	}

	SIRString& insert( size_type iIndex, const SIRString& other )
	{
		checkInsertResult( iIndex, tryInsert( iIndex, other ) );
		return *this;
	}

	SIRString& insert( size_type iIndex, SIRStringView text )
	{
		checkInsertResult( iIndex, tryInsert( iIndex, text ) );
		return *this;
	}

	SIRString& insert( size_type iIndex, const char *szText )
	{
		checkInsertResult( iIndex, tryInsert( iIndex, szText ) );
		return *this;
	}

	SIRString& insert( size_type iIndex, const char *pBytes, size_type nBytes )
	{
		checkInsertResult( iIndex, tryInsertBytes( iIndex, pBytes, nBytes ) );
		return *this;
	}

	SIRString& insert( size_type iIndex, size_type nCount, char nValue )
	{
		checkInsertResult( iIndex, tryInsert( iIndex, nCount, nValue ) );
		return *this;
	}

	bool tryErase( size_type iIndex = 0, size_type nCount = npos ) noexcept
	{
		if ( iIndex > m_nLength ) {
			return false;
		}

		const size_type nRemoved = minCount( nCount, m_nLength - iIndex );
		SIRMemoryOps::moveBytes( data() + iIndex, data() + iIndex + nRemoved, m_nLength - iIndex - nRemoved + 1 );
		m_nLength -= nRemoved;
		return true;
	}

	SIRString& erase( size_type iIndex = 0, size_type nCount = npos )
	{
		if ( iIndex > m_nLength ) {
			SIR_CHECK( false );
		}
		tryErase( iIndex, nCount );
		return *this;
	}

	bool tryReplaceBytes( size_type iIndex, size_type nCount, const char *pBytes, size_type nBytes ) noexcept
	{
		if ( iIndex > m_nLength || ( pBytes == nullptr && nBytes != 0 ) ) {
			return false;
		}

		const size_type nRemoved = minCount( nCount, m_nLength - iIndex );
		const uint64_t nNewLength = static_cast<uint64_t>( m_nLength - nRemoved ) + nBytes;
		if ( nNewLength > max_size() ) {
			return false;
		}

		size_type iSource = 0;
		const bool bAliased = sourceOffset( pBytes, &iSource );
		if ( bAliased && static_cast<uint64_t>( iSource ) + nBytes > static_cast<uint64_t>( m_nLength ) + 1 ) {
			return false;
		}

		// SIREqual-size replacement leaves the suffix at its existing address.
		// memmove also handles replacement from within this string without staging.
		if ( nRemoved == nBytes ) {
			if ( nBytes != 0 ) {
				SIRMemoryOps::moveBytes( data() + iIndex, pBytes, nBytes );
			}
			return true;
		}

		// Only self-replacement needs staging. The ordinary path allocates
		// nothing beyond any required capacity growth.
		SIRString szStaged( m_pAllocator );
		if ( bAliased ) {
			bool eResult = szStaged.tryAssignBytes( pBytes, nBytes );
			if ( !eResult ) {
				return eResult;
			}
			pBytes = szStaged.data();
		}

		bool eResult = tryEnsureCapacity( static_cast<size_type>( nNewLength ) + 1 );
		if ( !eResult ) {
			return eResult;
		}

		char *pBuffer = data();
		SIRMemoryOps::moveBytes( pBuffer + iIndex + nBytes, pBuffer + iIndex + nRemoved, m_nLength - iIndex - nRemoved + 1 );
		if ( nBytes != 0 ) {
			memcpy( pBuffer + iIndex, pBytes, nBytes );
		}

		m_nLength = static_cast<size_type>( nNewLength );
		pBuffer[m_nLength] = '\0';
		return true;
	}

	bool tryReplace( size_type iIndex, size_type nCount, SIRStringView text ) noexcept
	{
		if ( text.getSize() > max_size() ) {
			return false;
		}
		return tryReplaceBytes( iIndex, nCount, text.getData(), static_cast<size_type>( text.getSize() ) );
	}

	bool tryReplace( size_type iIndex, size_type nCount, const SIRString& other ) noexcept
	{
		return tryReplaceBytes( iIndex, nCount, other.data(), other.size() );
	}

	bool tryReplace( size_type iIndex, size_type nCount, const char *szText ) noexcept
	{
		size_type nBytes = 0;
		bool eResult = tryTextLength( szText, &nBytes );
		return eResult ? tryReplaceBytes( iIndex, nCount, szText, nBytes ) : eResult;
	}

	SIRString& replace( size_type iIndex, size_type nCount, SIRStringView text )
	{
		checkInsertResult( iIndex, tryReplace( iIndex, nCount, text ) );
		return *this;
	}

	SIRString& replace( size_type iIndex, size_type nCount, const SIRString& other )
	{
		checkInsertResult( iIndex, tryReplace( iIndex, nCount, other ) );
		return *this;
	}

	SIRString& replace( size_type iIndex, size_type nCount, const char *szText )
	{
		checkInsertResult( iIndex, tryReplace( iIndex, nCount, szText ) );
		return *this;
	}

	SIRString& replace( size_type iIndex, size_type nCount, const char *pBytes, size_type nBytes )
	{
		checkInsertResult( iIndex, tryReplaceBytes( iIndex, nCount, pBytes, nBytes ) );
		return *this;
	}

	SIRString substr( size_type iIndex = 0, size_type nCount = npos ) const
	{
		if ( iIndex > m_nLength ) {
			SIR_CHECK( false );
		}

		SIRString result( m_pAllocator );
		result.assign( data() + iIndex, minCount( nCount, m_nLength - iIndex ) );
		return result;
	}

	void swap( SIRString& other ) noexcept
	{
		if ( this != &other ) {
			SIRString temporary( std::move( other ) );
			other = std::move( *this );
			*this = std::move( temporary );
		}
	}

	int compare( SIRStringView text ) const noexcept
	{
		return SIRStringOps::compare( getView(), text );
	}

	int compare( const SIRString& other ) const noexcept
	{
		return compare( other.getView() );
	}

	int compare( const char *szText ) const
	{
		return compare( SIRStringView::fromCString( szText ) );
	}

	size_type find( SIRStringView needle, size_type iStart = 0 ) const noexcept
	{
		if ( iStart > m_nLength || needle.getSize() > m_nLength - iStart ) {
			return npos;
		}

		const size_type iFound =
			SIRStringOps::find( { data() + iStart, m_nLength - iStart }, { needle.getData(), static_cast<size_type>( needle.getSize() ) } );
		return iFound == npos ? npos : iFound + iStart;
	}

	size_type find( const SIRString& needle, size_type iStart = 0 ) const noexcept
	{
		return find( needle.getView(), iStart );
	}

	size_type find( char nValue, size_type iStart = 0 ) const noexcept
	{
		if ( iStart >= m_nLength ) {
			return npos;
		}
		const uint32_t iFound = SIRStringOps::findByte( { data() + iStart, m_nLength - iStart }, nValue );
		return iFound == UINT32_MAX ? npos : iStart + iFound;
	}

	size_type rfind( SIRStringView needle, size_type iStart = npos ) const noexcept
	{
		if ( needle.getSize() > m_nLength ) {
			return npos;
		}

		const size_type iLast = minCount( iStart, m_nLength - static_cast<size_type>( needle.getSize() ) );
		if ( needle.isEmpty() ) {
			return iLast;
		}

		return SIRStringOps::rfind( getView(), { needle.getData(), static_cast<size_type>( needle.getSize() ) }, iLast );
	}

	size_type rfind( char nValue, size_type iStart = npos ) const noexcept
	{
		if ( empty() ) {
			return npos;
		}

		const size_type iLast = minCount( iStart, m_nLength - 1 );
		return SIRStringOps::rfind( getView(), { &nValue, 1 }, iLast );
	}

	bool contains( SIRStringView needle ) const noexcept
	{
		return find( needle ) != npos;
	}

	bool starts_with( SIRStringView prefix ) const noexcept
	{
		return prefix.getSize() <= m_nLength && ( prefix.isEmpty() || SIRMemoryOps::equalBytes( data(), prefix.getData(), prefix.getSize() ) );
	}

	bool ends_with( SIRStringView suffix ) const noexcept
	{
		return suffix.getSize() <= m_nLength &&
			   ( suffix.isEmpty() || SIRMemoryOps::equalBytes( data() + m_nLength - suffix.getSize(), suffix.getData(), suffix.getSize() ) );
	}

	friend bool operator==( const SIRString& left, const SIRString& right ) noexcept
	{
		return left.compare( right ) == 0;
	}

	friend bool operator!=( const SIRString& left, const SIRString& right ) noexcept
	{
		return left.compare( right ) != 0;
	}

	friend bool operator<( const SIRString& left, const SIRString& right ) noexcept
	{
		return left.compare( right ) < 0;
	}

	friend bool operator<=( const SIRString& left, const SIRString& right ) noexcept
	{
		return left.compare( right ) <= 0;
	}

	friend bool operator>( const SIRString& left, const SIRString& right ) noexcept
	{
		return left.compare( right ) > 0;
	}

	friend bool operator>=( const SIRString& left, const SIRString& right ) noexcept
	{
		return left.compare( right ) >= 0;
	}

	friend bool operator==( const SIRString& left, SIRStringView right ) noexcept
	{
		return left.compare( right ) == 0;
	}

	friend bool operator==( SIRStringView left, const SIRString& right ) noexcept
	{
		return right.compare( left ) == 0;
	}

	friend bool operator<( const SIRString& left, SIRStringView right ) noexcept
	{
		return left.compare( right ) < 0;
	}

	friend bool operator<( SIRStringView left, const SIRString& right ) noexcept
	{
		return right.compare( left ) > 0;
	}

	friend bool operator<=( const SIRString& left, SIRStringView right ) noexcept
	{
		return left.compare( right ) <= 0;
	}

	friend bool operator<=( SIRStringView left, const SIRString& right ) noexcept
	{
		return right.compare( left ) >= 0;
	}

	friend bool operator>( const SIRString& left, SIRStringView right ) noexcept
	{
		return left.compare( right ) > 0;
	}

	friend bool operator>( SIRStringView left, const SIRString& right ) noexcept
	{
		return right.compare( left ) < 0;
	}

	friend bool operator>=( const SIRString& left, SIRStringView right ) noexcept
	{
		return left.compare( right ) >= 0;
	}

	friend bool operator>=( SIRStringView left, const SIRString& right ) noexcept
	{
		return right.compare( left ) <= 0;
	}

	friend bool operator!=( const SIRString& left, SIRStringView right ) noexcept
	{
		return left.compare( right ) != 0;
	}

	friend bool operator!=( SIRStringView left, const SIRString& right ) noexcept
	{
		return right.compare( left ) != 0;
	}

	friend SIRString operator+( SIRString left, const SIRString& right )
	{
		left.append( right );
		return left;
	}

	friend SIRString operator+( SIRString left, SIRStringView right )
	{
		left.append( right );
		return left;
	}

	friend SIRString operator+( SIRStringView left, const SIRString& right )
	{
		SIRString result( right.m_pAllocator );
		if ( static_cast<uint64_t>( left.getSize() ) + right.size() > max_size() ) {
			SIR_CHECK( false );
		}
		result.reserve( left.getSize() + right.size() );
		result.append( left );
		result.append( right );
		return result;
	}

	friend SIRString operator+( SIRString left, char nValue )
	{
		left.push_back( nValue );
		return left;
	}

private:
	static constexpr size_type INLINE_CAPACITY = 24;

	const SIRContainerAllocator *m_pAllocator;
	size_type m_nLength;
	size_type m_nCapacity;

	union
	{
		char m_szInline[INLINE_CAPACITY];
		char *m_pHeap;
	};

	static size_type minCount( size_type nLeft, size_type nRight ) noexcept
	{
		return nLeft < nRight ? nLeft : nRight;
	}

	bool isInline( void ) const noexcept
	{
		return m_nCapacity == INLINE_CAPACITY;
	}

	void resetInline( void ) noexcept
	{
		m_nCapacity = INLINE_CAPACITY;
		m_nLength = 0;
		m_szInline[0] = '\0';
	}

	bool sourceOffset( const char *pBytes, size_type *piOffset ) const noexcept
	{
		if ( pBytes == nullptr ) {
			return false;
		}

		const uintptr_t nStart = reinterpret_cast<uintptr_t>( data() );
		const uintptr_t nSource = reinterpret_cast<uintptr_t>( pBytes );
		if ( nSource < nStart || nSource - nStart > m_nLength ) {
			return false;
		}

		*piOffset = static_cast<size_type>( nSource - nStart );
		return true;
	}

	void copyInsertedAlias( size_type iIndex, size_type iSource, size_type nBytes ) noexcept
	{
		char *pBuffer = data();
		if ( static_cast<uint64_t>( iSource ) + nBytes <= iIndex ) {
			SIRMemoryOps::moveBytes( pBuffer + iIndex, pBuffer + iSource, nBytes );
		} else if ( iSource >= iIndex ) {
			SIRMemoryOps::moveBytes( pBuffer + iIndex, pBuffer + iSource + nBytes, nBytes );
		} else {
			const size_type nBefore = iIndex - iSource;
			SIRMemoryOps::moveBytes( pBuffer + iIndex, pBuffer + iSource, nBefore );
			SIRMemoryOps::moveBytes( pBuffer + iIndex + nBefore, pBuffer + iIndex + nBytes, nBytes - nBefore );
		}
	}

	static bool tryTextLength( const char *szText, size_type *pnBytes ) noexcept
	{
		if ( szText == nullptr || pnBytes == nullptr ) {
			return false;
		}
		const size_t nLength = strlen( szText );
		if ( nLength > max_size() ) {
			return false;
		}
		*pnBytes = static_cast<size_type>( nLength );
		return true;
	}

	bool tryEnsureCapacity( size_type nRequiredBytes ) noexcept
	{
		if ( nRequiredBytes <= m_nCapacity ) {
			return true;
		}

		size_type nGrowth = 0;
		bool eResult = SIRRawStorage::calculateGrowth( m_nCapacity, nRequiredBytes, &nGrowth );
		if ( !eResult ) {
			return eResult;
		}
		return tryReserveBytes( nGrowth );
	}

	bool tryReserveBytes( size_type nCapacity ) noexcept
	{
		if ( nCapacity <= m_nCapacity ) {
			return true;
		}

		void *pStorage = nullptr;
		bool eResult = SIRRawStorage::tryAllocate( m_pAllocator, nCapacity, alignof( char ), &pStorage );
		if ( !eResult ) {
			return eResult;
		}

		memcpy( pStorage, data(), m_nLength + 1 );
		if ( !isInline() ) {
			SIRRawStorage::deallocate( m_pAllocator, m_pHeap, m_nCapacity, alignof( char ) );
		}

		m_pHeap = static_cast<char *>( pStorage );
		m_nCapacity = nCapacity;
		return true;
	}

	void release( void ) noexcept
	{
		if ( !isInline() ) {
			SIRRawStorage::deallocate( m_pAllocator, m_pHeap, m_nCapacity, alignof( char ) );
		}
	}

	static void checkResult( bool eResult ) noexcept
	{
		if ( !eResult ) {
			SIR_CHECK( false );
		}
	}

	void checkInsertResult( size_type iIndex, bool eResult ) const noexcept
	{
		if ( iIndex > m_nLength ) {
			SIR_CHECK( false );
		}
		checkResult( eResult );
	}
};

#endif // __SIR_STRING_H__
