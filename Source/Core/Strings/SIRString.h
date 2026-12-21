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

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Algorithms/SIRMemoryOps.h>


#include <Core/Base/SIRAssertCore.h>

#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Algorithms/SIRStringOps.h>
#include <Core/Strings/Interning/SIRStringPool.h>
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <new>
#include <limits>
#include <stdlib.h>
#include <utility>

// Owning canonical string reference. Pool lifetime must enclose every bound handle.
// Distinct owners may cross threads; access or mutation of the same handle requires exclusion.
// Returned character pointers are immutable and remain valid until mutation, destruction,
// or releaseDecoded(). A failed try_* operation preserves the prior value.
class SIRString
{
public:
	using size_type = uint32_t;
	using iterator = const char *;
	using value_type = char;
	using const_iterator = const char *;
	using reference = const char&;
	using const_reference = const char&;
	using pointer = const char *;
	using const_pointer = const char *;
	using difference_type = ptrdiff_t;

	static constexpr size_type npos = std::numeric_limits<uint32_t>::max();

	explicit SIRString( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept;
	explicit SIRString( SIRStringPool& rPool, const SIRContainerAllocator *pScratch = getDefaultAllocator() ) noexcept;
	explicit SIRString( std::nullptr_t ) noexcept;
	SIRString( const SIRContainerAllocator *pAllocator, const char *szText );
	SIRString( const char *szText, const SIRContainerAllocator *pAllocator = getDefaultAllocator() );
	SIRString( const char *pBytes, size_type nBytes, const SIRContainerAllocator *pAllocator = getDefaultAllocator() );
	SIRString( SIRStringView view, const SIRContainerAllocator *pAllocator = getDefaultAllocator() );
	SIRString( size_type nCount, char nValue, const SIRContainerAllocator *pAllocator = getDefaultAllocator() );
	SIRString( const SIRString& rOther );
	SIRString( const SIRString& rOther, const SIRContainerAllocator *pAllocator );
	SIRString( SIRString&& rOther ) noexcept;
	~SIRString( void ) noexcept;
	SIRString& operator=( const SIRString& rOther );
	SIRString& operator=( SIRString&& rOther ) noexcept;

	static constexpr bool CAN_FALLIBLE_COPY = true;
	[[nodiscard]] bool try_copy_from( const SIRString& rOther ) noexcept { return tryAssign( rOther ); }
	[[nodiscard]] bool try_move_from( SIRString& rOther ) noexcept;
	static bool try_clone_construct( SIRString *pDestination, const SIRString& rSource ) noexcept
	{
		return tryCloneOwner( pDestination, rSource );
	}

	[[nodiscard]] bool tryBindPool( SIRStringPool& rPool ) noexcept;
	[[nodiscard]] bool tryAssignInPool( SIRStringPool& rPool, SIRStringView view ) noexcept;
	[[nodiscard]] bool tryAssignAtom( SIRStringPool& rPool, SIRStringAtom atom ) noexcept;
	[[nodiscard]] SIRStringAtom getAtom( void ) const noexcept;
	[[nodiscard]] SIRStringPool *getPool( void ) const noexcept;
	[[nodiscard]] bool isBlob( void ) const noexcept;
	[[nodiscard]] bool tryGetView( SIRStringView& rView ) const noexcept;
	void releaseDecoded( void ) const noexcept;
	[[nodiscard]] bool trySetByte( size_type iIndex, char nValue ) noexcept;
	[[nodiscard]] bool tryReadBytes( size_type iOffset, char *pOutput, size_type nBytes ) const noexcept;
	[[nodiscard]] bool tryCopyTo( char *pOutput, size_type nCapacity ) const noexcept;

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
		return getScratchAllocator();
	}

	constexpr size_type size( void ) const noexcept
	{
		return m_nLength;
	}

	constexpr size_type length( void ) const noexcept
	{
		return m_nLength;
	}

	constexpr size_type getByteLength( void ) const noexcept
	{
		return m_nLength;
	}

	constexpr bool empty( void ) const noexcept
	{
		return m_nLength == 0;
	}

	// Usable character slots, excluding the terminating NUL.
	constexpr size_type capacity( void ) const noexcept
	{
		return m_nLimit == max_size() ? m_nLength : m_nLimit;
	}

	// Backward-compatible: physical byte capacity, including the NUL slot.
	constexpr size_type getCapacity( void ) const noexcept
	{
		return capacity() + 1;
	}

	static constexpr size_type max_size( void ) noexcept
	{
		return std::numeric_limits<uint32_t>::max() - 1;
	}

	const char *data( void ) const noexcept
	{
		SIRStringView view;
		SIR_CHECK( tryGetView( view ) && "SIRString: decoded cache unavailable" );
		return view.data();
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

	constexpr SIRContainerFootprint getFootprint( void ) const noexcept
	{
		return { 0, 0, 0, 0, static_cast<uint64_t>( m_nLength ) + 1 };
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

	const char& operator[]( size_type iIndex )
	{
		SIR_ASSERT( iIndex <= m_nLength );
		return data()[iIndex];
	}

	const char& operator[]( size_type iIndex ) const
	{
		SIR_ASSERT( iIndex <= m_nLength );
		return data()[iIndex];
	}

	bool tryGetByte( size_type iIndex, char *pResult ) const noexcept
	{
		return iIndex < m_nLength && pResult && tryReadBytes( iIndex, pResult, 1 );
	}

	bool tryGetByte( size_type iIndex, char& rByte ) const noexcept
	{
		return tryGetByte( iIndex, &rByte );
	}

	const char& at( size_type iIndex )
	{
		if ( iIndex >= m_nLength ) {
			SIR_CHECK( false && "SIRString::at: index out of range" );
		}
		return data()[iIndex];
	}

	const char& at( size_type iIndex ) const
	{
		if ( iIndex >= m_nLength ) {
			SIR_CHECK( false && "SIRString::at: index out of range" );
		}
		return data()[iIndex];
	}

	const char& front( void )
	{
		SIR_ASSERT( !empty() );
		return data()[0];
	}

	const char& front( void ) const
	{
		SIR_ASSERT( !empty() );
		return data()[0];
	}

	const char& back( void )
	{
		SIR_ASSERT( !empty() );
		return data()[m_nLength - 1];
	}

	const char& back( void ) const
	{
		SIR_ASSERT( !empty() );
		return data()[m_nLength - 1];
	}

	bool tryReserve( size_type nCharacters ) noexcept
	{
		// Interned values have no independently reserved mutable capacity.
		return nCharacters <= capacity();
	}

	void reserve( size_type nCharacters )
	{
		checkResult( tryReserve( nCharacters ) );
	}

	bool tryShrinkToFit( void ) noexcept
	{
		return true;
	}

	void shrink_to_fit( void )
	{
		checkResult( tryShrinkToFit() );
	}

	void clear( void ) noexcept
	{
		release();
	}

	bool tryResize( size_type nCharacters, char nValue = '\0' ) noexcept
	{
		if ( nCharacters <= size() ) {
			return tryErase( nCharacters );
		}
		return tryAppend( nCharacters - size(), nValue );
	}

	void resize( size_type nCharacters, char nValue = '\0' )
	{
		checkResult( tryResize( nCharacters, nValue ) );
	}

	bool tryAppendChar( char nValue ) noexcept
	{
		return tryAppendBytes( &nValue, 1 );
	}

	bool tryAppendBytes( const char *pBytes, size_type nBytes ) noexcept
	{
		return tryReplaceBytes( m_nLength, 0, pBytes, nBytes );
	}

	bool tryAssignBytes( const char *pBytes, size_type nBytes ) noexcept;

	bool tryAppend( char nValue ) noexcept
	{
		return tryAppendChar( nValue );
	}

	bool tryAppend( const SIRString& other ) noexcept
	{
		return tryReplace( size(), 0, other );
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
		return tryInsert( size(), nCount, nValue );
	}

	bool tryAssign( const SIRString& other ) noexcept;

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
		return tryReplaceFill( 0, size(), nCount, nValue );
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

	[[nodiscard]] bool try_pop_back( void ) noexcept
	{
		return !empty() && tryErase( size() - 1, 1 );
	}

	void pop_back( void )
	{
		SIR_CHECK( try_pop_back() && "SIRString::pop_back: empty string" );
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
		return tryReplaceBytes( iIndex, 0, pBytes, nBytes );
	}

	bool tryInsert( size_type iIndex, const SIRString& other ) noexcept
	{
		return tryReplace( iIndex, 0, other );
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
		return tryReplaceFill( iIndex, 0, nCount, nValue );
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
		return tryReplaceBytes( iIndex, nCount, nullptr, 0 );
	}

	SIRString& erase( size_type iIndex = 0, size_type nCount = npos )
	{
		SIR_CHECK( tryErase( iIndex, nCount ) && "SIRString::erase: index out of range" );
		return *this;
	}

	bool tryReplaceBytes( size_type iIndex, size_type nCount, const char *pBytes, size_type nBytes ) noexcept;

	bool tryReplace( size_type iIndex, char nValue ) noexcept
	{
		return trySetByte( iIndex, nValue );
	}

	bool tryReplace( size_type iIndex, size_type nCount, SIRStringView text ) noexcept
	{
		if ( text.getSize() > max_size() ) {
			return false;
		}
		return tryReplaceBytes( iIndex, nCount, text.getData(), static_cast<size_type>( text.getSize() ) );
	}

	bool tryReplace( size_type iIndex, size_type nCount, const SIRString& other ) noexcept;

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
		SIRString result( m_pAllocator );
		if ( m_pPool ) {
			SIR_CHECK( result.tryBindPool( *m_pPool ) );
		}
		SIR_CHECK( try_substr( iIndex, nCount, result ) );
		return result;
	}

	void swap( SIRString& other ) noexcept;

	int compare( SIRStringView text ) const noexcept;
	int compare( const SIRString& other ) const noexcept;

	int compare( const char *szText ) const
	{
		return compare( SIRStringView::fromCString( szText ) );
	}

	size_type find( SIRStringView needle, size_type iStart = 0 ) const noexcept;
	size_type find( const SIRString& needle, size_type iStart = 0 ) const noexcept;
	size_type find( char nValue, size_type iStart = 0 ) const noexcept;
	size_type find( const char *szNeedle, size_type iStart = 0 ) const noexcept
	{
		return szNeedle ? find( SIRStringView::fromCString( szNeedle ), iStart ) : npos;
	}

	size_type rfind( SIRStringView needle, size_type iStart = npos ) const noexcept;
	size_type rfind( const SIRString& needle, size_type iStart = npos ) const noexcept;
	size_type rfind( const char *szNeedle, size_type iStart = npos ) const noexcept
	{
		return szNeedle ? rfind( SIRStringView::fromCString( szNeedle ), iStart ) : npos;
	}

	size_type rfind( char nValue, size_type iStart = npos ) const noexcept;
	bool contains( SIRStringView needle ) const noexcept { return find( needle ) != npos; }
	bool contains( const SIRString& needle ) const noexcept { return find( needle ) != npos; }
	bool contains( const char *szNeedle ) const noexcept { return find( szNeedle ) != npos; }
	bool contains( char nValue ) const noexcept { return find( nValue ) != npos; }
	bool starts_with( SIRStringView prefix ) const noexcept;
	bool ends_with( SIRStringView suffix ) const noexcept;
	bool starts_with( const char *szPrefix ) const noexcept { return szPrefix && starts_with( SIRStringView::fromCString( szPrefix ) ); }
	bool ends_with( const char *szSuffix ) const noexcept { return szSuffix && ends_with( SIRStringView::fromCString( szSuffix ) ); }
	bool starts_with( char nValue ) const noexcept
	{
		char nFirst = 0;
		return tryGetByte( 0, nFirst ) && nFirst == nValue;
	}
	bool ends_with( char nValue ) const noexcept
	{
		char nLast = 0;
		return !empty() && tryGetByte( size() - 1, nLast ) && nLast == nValue;
	}

	friend bool operator==( const SIRString& left, const SIRString& right ) noexcept
	{
		return left.m_pPool == right.m_pPool ? ( left.m_Atom == right.m_Atom || ( left.empty() && right.empty() ) ) : left.compare( right ) == 0;
	}

	friend bool operator!=( const SIRString& left, const SIRString& right ) noexcept
	{
		return !( left == right );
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

	friend bool operator==( const SIRString& left, const char *szRight ) noexcept
	{
		return left.compare( szRight ) == 0;
	}

	friend bool operator==( const char *szLeft, const SIRString& right ) noexcept
	{
		return right.compare( szLeft ) == 0;
	}

	friend bool operator!=( const SIRString& left, const char *szRight ) noexcept
	{
		return left.compare( szRight ) != 0;
	}

	friend bool operator!=( const char *szLeft, const SIRString& right ) noexcept
	{
		return right.compare( szLeft ) != 0;
	}

	friend bool operator<( const SIRString& left, const char *szRight ) noexcept
	{
		return left.compare( szRight ) < 0;
	}

	friend bool operator<( const char *szLeft, const SIRString& right ) noexcept
	{
		return right.compare( szLeft ) > 0;
	}

	friend bool operator<=( const SIRString& left, const char *szRight ) noexcept
	{
		return left.compare( szRight ) <= 0;
	}

	friend bool operator<=( const char *szLeft, const SIRString& right ) noexcept
	{
		return right.compare( szLeft ) >= 0;
	}

	friend bool operator>( const SIRString& left, const char *szRight ) noexcept
	{
		return left.compare( szRight ) > 0;
	}

	friend bool operator>( const char *szLeft, const SIRString& right ) noexcept
	{
		return right.compare( szLeft ) < 0;
	}

	friend bool operator>=( const SIRString& left, const char *szRight ) noexcept
	{
		return left.compare( szRight ) >= 0;
	}

	friend bool operator>=( const char *szLeft, const SIRString& right ) noexcept
	{
		return right.compare( szLeft ) <= 0;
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
		if ( right.m_pPool ) {
			SIR_CHECK( result.tryBindPool( *right.m_pPool ) );
		}
		result.append( left );
		result.append( right );
		return result;
	}

	friend SIRString operator+( SIRString left, const char *szRight )
	{
		left.append( szRight );
		return left;
	}

	friend SIRString operator+( const char *szLeft, const SIRString& right )
	{
		return SIRStringView::fromCString( szLeft ) + right;
	}

	friend SIRString operator+( SIRString left, char nValue )
	{
		left.push_back( nValue );
		return left;
	}


	[[nodiscard]] const SIRContainerAllocator *get_allocator( void ) const noexcept
	{
		return getAllocator();
	}

	bool try_at( size_type, char *& ) noexcept = delete;

	[[nodiscard]] bool try_at( size_type iIndex, const char *& rpByte ) const noexcept
	{
		SIRStringView view;
		if ( iIndex >= size() || !tryGetView( view ) ) {
			rpByte = nullptr;
			return false;
		}
		rpByte = view.data() + iIndex;
		return true;
	}

	[[nodiscard]] bool try_push_back( char nValue ) noexcept
	{
		return tryAppendChar( nValue );
	}

	[[nodiscard]] bool try_append( const char *pBytes, size_type nBytes ) noexcept
	{
		return tryAppendBytes( pBytes, nBytes );
	}

	[[nodiscard]] bool try_assign( const char *pBytes, size_type nBytes ) noexcept
	{
		return tryAssignBytes( pBytes, nBytes );
	}

	[[nodiscard]] bool try_insert( size_type iIndex, const char *pBytes, size_type nBytes ) noexcept
	{
		return tryInsertBytes( iIndex, pBytes, nBytes );
	}

	[[nodiscard]] bool try_replace( size_type iIndex, size_type nCount, const char *pBytes, size_type nBytes ) noexcept
	{
		return tryReplaceBytes( iIndex, nCount, pBytes, nBytes );
	}

	// Like vector range insertion, the batch and all fragments must be disjoint
	// from the string allocation. Validate the complete batch before growth.
	[[nodiscard]] bool try_append_batch( const SIRStringView *pViews, uint32_t nCount ) noexcept;
	[[nodiscard]] bool try_reserve_rounded( size_type nCharacters ) noexcept;

	[[nodiscard]] bool try_substr( size_type iIndex, size_type nCount, SIRString& rOutput ) const noexcept;

	// Fallible STL-style aliases; legacy names remain source-compatible.
	[[nodiscard]] bool try_get_byte( size_type iIndex, char *pResult ) const noexcept
	{
		return tryGetByte( iIndex, pResult );
	}

	[[nodiscard]] bool try_get_byte( size_type iIndex, char& rByte ) const noexcept
	{
		return tryGetByte( iIndex, &rByte );
	}

	[[nodiscard]] bool try_set_byte( size_type iIndex, char nValue ) noexcept
	{
		return trySetByte( iIndex, nValue );
	}

	[[nodiscard]] bool try_get_view( SIRStringView& rView ) const noexcept
	{
		return tryGetView( rView );
	}

	[[nodiscard]] bool try_read_bytes( size_type iOffset, char *pOutput, size_type nBytes ) const noexcept
	{
		return tryReadBytes( iOffset, pOutput, nBytes );
	}

	[[nodiscard]] bool try_copy_to( char *pOutput, size_type nCapacity ) const noexcept
	{
		return tryCopyTo( pOutput, nCapacity );
	}

	[[nodiscard]] bool try_reserve( size_type nCharacters ) noexcept
	{
		return tryReserve( nCharacters );
	}

	[[nodiscard]] bool try_shrink_to_fit( void ) noexcept
	{
		return tryShrinkToFit();
	}

	[[nodiscard]] bool try_resize( size_type nCharacters, char nValue = '\0' ) noexcept
	{
		return tryResize( nCharacters, nValue );
	}

	[[nodiscard]] bool try_append_char( char nValue ) noexcept
	{
		return tryAppendChar( nValue );
	}

	[[nodiscard]] bool try_append_bytes( const char *pBytes, size_type nBytes ) noexcept
	{
		return tryAppendBytes( pBytes, nBytes );
	}

	[[nodiscard]] bool try_assign_bytes( const char *pBytes, size_type nBytes ) noexcept
	{
		return tryAssignBytes( pBytes, nBytes );
	}

	[[nodiscard]] bool try_append( char nValue ) noexcept
	{
		return tryAppendChar( nValue );
	}

	[[nodiscard]] bool try_append( const SIRString& other ) noexcept
	{
		return tryAppend( other );
	}

	[[nodiscard]] bool try_append( SIRStringView text ) noexcept
	{
		return tryAppend( text );
	}

	[[nodiscard]] bool try_append( const char *szText ) noexcept
	{
		return tryAppend( szText );
	}

	[[nodiscard]] bool try_append( size_type nCount, char nValue ) noexcept
	{
		return tryAppend( nCount, nValue );
	}

	[[nodiscard]] bool try_assign( const SIRString& other ) noexcept
	{
		return tryAssign( other );
	}

	[[nodiscard]] bool try_assign( SIRStringView text ) noexcept
	{
		return tryAssign( text );
	}

	[[nodiscard]] bool try_assign( const char *szText ) noexcept
	{
		return tryAssign( szText );
	}

	[[nodiscard]] bool try_assign( size_type nCount, char nValue ) noexcept
	{
		return tryAssign( nCount, nValue );
	}

	[[nodiscard]] bool try_insert_bytes( size_type iIndex, const char *pBytes, size_type nBytes ) noexcept
	{
		return tryInsertBytes( iIndex, pBytes, nBytes );
	}

	[[nodiscard]] bool try_insert( size_type iIndex, const SIRString& other ) noexcept
	{
		return tryInsert( iIndex, other );
	}

	[[nodiscard]] bool try_insert( size_type iIndex, SIRStringView text ) noexcept
	{
		return tryInsert( iIndex, text );
	}

	[[nodiscard]] bool try_insert( size_type iIndex, const char *szText ) noexcept
	{
		return tryInsert( iIndex, szText );
	}

	[[nodiscard]] bool try_insert( size_type iIndex, size_type nCount, char nValue ) noexcept
	{
		return tryInsert( iIndex, nCount, nValue );
	}

	[[nodiscard]] bool try_erase( size_type iIndex = 0, size_type nCount = npos ) noexcept
	{
		return tryErase( iIndex, nCount );
	}

	[[nodiscard]] bool try_replace_bytes( size_type iIndex, size_type nCount, const char *pBytes, size_type nBytes ) noexcept
	{
		return tryReplaceBytes( iIndex, nCount, pBytes, nBytes );
	}

	[[nodiscard]] bool try_replace( size_type iIndex, char nValue ) noexcept
	{
		return trySetByte( iIndex, nValue );
	}

	[[nodiscard]] bool try_replace( size_type iIndex, size_type nCount, SIRStringView text ) noexcept
	{
		return tryReplace( iIndex, nCount, text );
	}

	[[nodiscard]] bool try_replace( size_type iIndex, size_type nCount, const SIRString& other ) noexcept
	{
		return tryReplace( iIndex, nCount, other );
	}

	[[nodiscard]] bool try_replace( size_type iIndex, size_type nCount, const char *szText ) noexcept
	{
		return tryReplace( iIndex, nCount, szText );
	}

protected:
	// All owning representations store their policy in the common base.
	// Construct the exact derived type before publishing the retained value.
	template <typename T>
	static bool tryCloneOwner( T *pDestination, const T& rSource ) noexcept
	{
		if ( rSource.m_Atom && !rSource.m_pPool->tryRetain( rSource.m_Atom ) ) {
			return false;
		}
		::new ( static_cast<void *>( pDestination ) ) T();
		SIRString& rDestination = *pDestination;
		rDestination.m_pAllocator = rSource.m_pAllocator;
		rDestination.m_pPool = rSource.m_pPool;
		rDestination.m_Atom = rSource.m_Atom;
		rDestination.m_nLength = rSource.m_nLength;
		rDestination.m_nLimit = rSource.m_nLimit;
		rDestination.m_eEncoding = rSource.m_eEncoding;
		rDestination.m_nWordBits = rSource.m_nWordBits;
		rDestination.m_bBlobOnly = rSource.m_bBlobOnly;
		rDestination.m_nSegmentLimit = rSource.m_nSegmentLimit;
		return true;
	}

	// Used by runtime fixed-capacity storage policies. Base-reference mutation also obeys this limit.
	explicit SIRString( size_type nLimit, const SIRContainerAllocator *pScratch, SIRStringEncoding eEncoding = SIRStringEncoding::Raw, uint8_t nWordBits = 64, bool bBlobOnly = false, uint32_t nSegmentLimit = 0 ) noexcept;
	bool tryAssignExisting( SIRStringView view ) noexcept;
	bool tryAssignEncodedExternal( SIRStringView view, SIRStringExternalStorage& rStorage, bool& rAdopted ) noexcept;
	const SIRStringExternalStorage *getEncodedExternal( void ) const noexcept;
	uint32_t getSegmentLimit( void ) const noexcept { return m_nSegmentLimit; }
	bool tryAssignExternal( SIRStringExternalStorage& rStorage, size_type nBytes, bool& rAdopted ) noexcept;

private:
	friend class SIRSegmentedText;
	const SIRContainerAllocator *m_pAllocator = nullptr;
	SIRStringPool *m_pPool = nullptr;
	SIRStringAtom m_Atom;
	size_type m_nLength = 0;
	size_type m_nLimit = max_size();
	SIRStringEncoding m_eEncoding = SIRStringEncoding::Raw;
	uint8_t m_nWordBits = 64;
	bool m_bBlobOnly = false;
	uint32_t m_nSegmentLimit = 0;
	mutable uint32_t m_nDecodedSlot = 0;
	mutable const char *m_pData = nullptr;

	static constexpr size_type minCount( size_type nLeft, size_type nRight ) noexcept
	{
		return nLeft < nRight ? nLeft : nRight;
	}
	static bool tryTextLength( const char *szText, size_type *pnBytes ) noexcept;
	bool tryReplaceFill( size_type iIndex, size_type nCount, size_type nBytes, char nValue ) noexcept;
	const SIRContainerAllocator *getScratchAllocator( void ) const noexcept;
	bool tryReplaceInternal( size_type iIndex, size_type nCount, const char *pBytes, size_type nBytes, const char *pFill ) noexcept;
	bool matchesAt( size_type iOffset, SIRStringView view ) const noexcept;
	bool matchesAt( size_type iOffset, const SIRString& rNeedle ) const noexcept;
	bool acceptsPool( const SIRStringPool& rPool ) const noexcept;
	bool acceptsValue( const SIRString& rOther ) const noexcept;
	void release( void ) noexcept;
	void adopt( SIRStringPool& rPool, SIRStringAtom atom, size_type nLength ) noexcept;
	static void checkResult( bool bResult )
	{
		SIR_CHECK( bResult && "SIRString: operation failed" );
	}
	void checkInsertResult( size_type, bool bResult ) const
	{
		checkResult( bResult );
	}
};

#endif // __SIR_STRING_H__
