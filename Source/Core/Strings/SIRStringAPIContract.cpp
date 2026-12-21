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

// This compile-only contract is built by SIRCore's recursive Strings source discovery.
// Type introspection is confined to this verification translation unit.
#include <Core/SIRPCH.h>
#include <Core/Strings/SIRFixedString.h>
#include <Core/Strings/Storage/SIRSharedString.h>
#include <Core/Strings/Storage/SIRArenaString.h>
#include <Core/Strings/Storage/SIRPackedString.h>
#include <Core/Strings/Storage/SIRCompressedString.h>
#include <Core/Strings/Storage/SIRCordString.h>
#include <Core/Strings/Editing/SIRRopeString.h>
#include <Core/Algorithms/SIRStringBuilder.h>
#include <Core/Strings/SIRFixedTextBuffer.h>
#include <Core/Strings/SIRStringSearchPattern.h>
#include <Core/Strings/SIRStringSequenceOps.h>
#include <Core/Strings/Interning/SIRCookedStringIndex.h>
#include <Core/Strings/Interning/SIROffsetIndex.h>
#include <Core/Strings/Interning/SIRStringEpoch.h>
#include <Core/Strings/Interning/SIRStringID.h>
#include <Core/Strings/Interning/SIRStringPoolInternal.h>
#include <Core/Strings/Storage/SIROffsetString.h>
#include <Core/Strings/Storage/SIRVirtualStringArena.h>
#include <Core/Strings/Formatting/SIRStringFormatProgram.h>
#include <Core/Strings/Formatting/SIRStringTwine.h>
#include <Core/Strings/Editing/SIRGapBuffer.h>
#include <Core/Strings/Editing/SIRPagedGapBuffer.h>
#include <Core/Strings/Editing/SIRPersistentRope.h>
#include <type_traits>
#include <utility>

template <typename TString>
struct SIRStringAPIContract
{
	using Size = SIRString::size_type;
	using Ref = SIRString&;
	using CRef = const SIRString&;
	using ConstChar = const char *;
	using CharRef = const char&;
	using Allocator = const SIRContainerAllocator *;
	// Unevaluated operands only; no definitions or runtime storage required.
	static TString& s_rValue;
	static const TString& s_rConst;
	static Ref s_rBase;
	static CRef s_rBaseConst;
	static SIRStringView& s_rView;
	static ConstChar s_szText;
	static char s_nByte;
	static ConstChar& s_pByte;
	static char *s_pOutput;

	static_assert( std::is_base_of<SIRString, TString>::value, "Owning strings must derive from SIRString" );
	static_assert( std::is_same<decltype( s_rConst.size() ), Size>::value, "String API: rConst.size()" );
	static_assert( std::is_same<decltype( s_rConst.length() ), Size>::value, "String API: rConst.length()" );
	static_assert( std::is_same<decltype( s_rConst.capacity() ), Size>::value, "String API: rConst.capacity()" );
	static_assert( std::is_same<decltype( s_rConst.max_size() ), Size>::value, "String API: rConst.max_size()" );
	static_assert( std::is_same<decltype( s_rConst.getCapacity() ), Size>::value, "String API: rConst.getCapacity()" );
	static_assert( std::is_same<decltype( s_rConst.empty() ), bool>::value, "String API: rConst.empty()" );
	static_assert( std::is_same<decltype( s_rConst.data() ), ConstChar>::value, "String API: rConst.data()" );
	static_assert( std::is_same<decltype( s_rConst.c_str() ), ConstChar>::value, "String API: rConst.c_str()" );
	static_assert( std::is_same<decltype( s_rConst.begin() ), ConstChar>::value, "String API: rConst.begin()" );
	static_assert( std::is_same<decltype( s_rConst.end() ), ConstChar>::value, "String API: rConst.end()" );
	static_assert( std::is_same<decltype( s_rConst.cbegin() ), ConstChar>::value, "String API: rConst.cbegin()" );
	static_assert( std::is_same<decltype( s_rConst.cend() ), ConstChar>::value, "String API: rConst.cend()" );
	static_assert( std::is_same<decltype( s_rConst.front() ), CharRef>::value, "String API: rConst.front()" );
	static_assert( std::is_same<decltype( s_rConst.back() ), CharRef>::value, "String API: rConst.back()" );
	static_assert( std::is_same<decltype( s_rConst.get_allocator() ), Allocator>::value, "String API: rConst.get_allocator()" );
	static_assert( std::is_same<decltype( s_rConst.getView() ), SIRStringView>::value, "String API: rConst.getView()" );
	static_assert( std::is_same<decltype( s_rValue.data() ), ConstChar>::value, "String API: rValue.data()" );
	static_assert( std::is_same<decltype( s_rValue.c_str() ), ConstChar>::value, "String API: rValue.c_str()" );
	static_assert( std::is_same<decltype( s_rValue.begin() ), ConstChar>::value, "String API: rValue.begin()" );
	static_assert( std::is_same<decltype( s_rValue.end() ), ConstChar>::value, "String API: rValue.end()" );
	static_assert( std::is_same<decltype( s_rValue.cbegin() ), ConstChar>::value, "String API: rValue.cbegin()" );
	static_assert( std::is_same<decltype( s_rValue.cend() ), ConstChar>::value, "String API: rValue.cend()" );
	static_assert( std::is_same<decltype( s_rConst.at( 0u ) ), CharRef>::value, "String API: rConst.at( 0u )" );
	static_assert( std::is_same<decltype( s_rConst.operator[]( 0u ) ), CharRef>::value, "String API: rConst.operator[]( 0u )" );
	static_assert( std::is_same<decltype( s_rConst.front() ), CharRef>::value, "String API: rConst.front()" );
	static_assert( std::is_same<decltype( s_rConst.back() ), CharRef>::value, "String API: rConst.back()" );
	static_assert( std::is_same<decltype( s_rValue.at( 0u ) ), CharRef>::value, "String API: rValue.at( 0u )" );
	static_assert( std::is_same<decltype( s_rValue.operator[]( 0u ) ), CharRef>::value, "String API: rValue.operator[]( 0u )" );
	static_assert( std::is_same<decltype( s_rValue.front() ), CharRef>::value, "String API: rValue.front()" );
	static_assert( std::is_same<decltype( s_rValue.back() ), CharRef>::value, "String API: rValue.back()" );
	static_assert( std::is_same<decltype( s_rValue.clear() ), void>::value, "String API: rValue.clear()" );
	static_assert( std::is_same<decltype( s_rValue.reserve( 0u ) ), void>::value, "String API: rValue.reserve( 0u )" );
	static_assert( std::is_same<decltype( s_rValue.shrink_to_fit() ), void>::value, "String API: rValue.shrink_to_fit()" );
	static_assert( std::is_same<decltype( s_rValue.resize( 0u ) ), void>::value, "String API: rValue.resize( 0u )" );
	static_assert( std::is_same<decltype( s_rValue.resize( 0u, s_nByte ) ), void>::value, "String API: rValue.resize( 0u, nByte )" );
	static_assert( std::is_same<decltype( s_rValue.push_back( s_nByte ) ), void>::value, "String API: rValue.push_back( nByte )" );
	static_assert( std::is_same<decltype( s_rValue.pop_back() ), void>::value, "String API: rValue.pop_back()" );
	static_assert( std::is_same<decltype( s_rValue.swap( s_rBase ) ), void>::value, "String API: rValue.swap( rBase )" );
	static_assert( std::is_same<decltype( s_rValue.assign( s_rBaseConst ) ), Ref>::value, "String API: rValue.assign( rBaseConst )" );
	static_assert( std::is_same<decltype( s_rValue.assign( s_rView ) ), Ref>::value, "String API: rValue.assign( view )" );
	static_assert( std::is_same<decltype( s_rValue.assign( s_szText ) ), Ref>::value, "String API: rValue.assign( szText )" );
	static_assert( std::is_same<decltype( s_rValue.assign( "A" ) ), Ref>::value, "String API: rValue.assign( 'A' )" );
	static_assert( std::is_same<decltype( s_rValue.assign( 1u, s_nByte ) ), Ref>::value, "String API: rValue.assign( 1u, nByte )" );
	static_assert( std::is_same<decltype( s_rValue.assign( s_szText, 1u ) ), Ref>::value, "String API: rValue.assign( szText, 1u )" );
	static_assert( std::is_same<decltype( s_rValue.append( s_rBaseConst ) ), Ref>::value, "String API: rValue.append( rBaseConst )" );
	static_assert( std::is_same<decltype( s_rValue.append( s_rView ) ), Ref>::value, "String API: rValue.append( view )" );
	static_assert( std::is_same<decltype( s_rValue.append( s_szText ) ), Ref>::value, "String API: rValue.append( szText )" );
	static_assert( std::is_same<decltype( s_rValue.append( "A" ) ), Ref>::value, "String API: rValue.append( 'A' )" );
	static_assert( std::is_same<decltype( s_rValue.append( 1u, s_nByte ) ), Ref>::value, "String API: rValue.append( 1u, nByte )" );
	static_assert( std::is_same<decltype( s_rValue.append( s_szText, 1u ) ), Ref>::value, "String API: rValue.append( szText, 1u )" );
	static_assert( std::is_same<decltype( s_rValue.try_assign( s_rBaseConst ) ), bool>::value, "String API: rValue.try_assign( rBaseConst )" );
	static_assert( std::is_same<decltype( s_rValue.try_assign( s_rView ) ), bool>::value, "String API: rValue.try_assign( view )" );
	static_assert( std::is_same<decltype( s_rValue.try_assign( s_szText ) ), bool>::value, "String API: rValue.try_assign( szText )" );
	static_assert( std::is_same<decltype( s_rValue.try_assign( "A" ) ), bool>::value, "String API: rValue.try_assign( 'A' )" );
	static_assert( std::is_same<decltype( s_rValue.try_assign( 1u, s_nByte ) ), bool>::value, "String API: rValue.try_assign( 1u, nByte )" );
	static_assert( std::is_same<decltype( s_rValue.try_assign( s_szText, 1u ) ), bool>::value, "String API: rValue.try_assign( szText, 1u )" );
	static_assert( std::is_same<decltype( s_rValue.try_append( s_rBaseConst ) ), bool>::value, "String API: rValue.try_append( rBaseConst )" );
	static_assert( std::is_same<decltype( s_rValue.try_append( s_rView ) ), bool>::value, "String API: rValue.try_append( view )" );
	static_assert( std::is_same<decltype( s_rValue.try_append( s_szText ) ), bool>::value, "String API: rValue.try_append( szText )" );
	static_assert( std::is_same<decltype( s_rValue.try_append( "A" ) ), bool>::value, "String API: rValue.try_append( 'A' )" );
	static_assert( std::is_same<decltype( s_rValue.try_append( 1u, s_nByte ) ), bool>::value, "String API: rValue.try_append( 1u, nByte )" );
	static_assert( std::is_same<decltype( s_rValue.try_append( s_szText, 1u ) ), bool>::value, "String API: rValue.try_append( szText, 1u )" );
	static_assert( std::is_same<decltype( s_rValue.try_append( s_nByte ) ), bool>::value, "String API: rValue.try_append( nByte )" );
	static_assert( std::is_same<decltype( s_rValue.tryAssign( s_rBaseConst ) ), bool>::value, "String API: rValue.tryAssign( rBaseConst )" );
	static_assert( std::is_same<decltype( s_rValue.tryAssign( s_rView ) ), bool>::value, "String API: rValue.tryAssign( view )" );
	static_assert( std::is_same<decltype( s_rValue.tryAssign( s_szText ) ), bool>::value, "String API: rValue.tryAssign( szText )" );
	static_assert( std::is_same<decltype( s_rValue.tryAssign( "A" ) ), bool>::value, "String API: rValue.tryAssign( 'A' )" );
	static_assert( std::is_same<decltype( s_rValue.tryAssign( 1u, s_nByte ) ), bool>::value, "String API: rValue.tryAssign( 1u, nByte )" );
	static_assert( std::is_same<decltype( s_rValue.tryAppend( s_rBaseConst ) ), bool>::value, "String API: rValue.tryAppend( rBaseConst )" );
	static_assert( std::is_same<decltype( s_rValue.tryAppend( s_rView ) ), bool>::value, "String API: rValue.tryAppend( view )" );
	static_assert( std::is_same<decltype( s_rValue.tryAppend( s_szText ) ), bool>::value, "String API: rValue.tryAppend( szText )" );
	static_assert( std::is_same<decltype( s_rValue.tryAppend( "A" ) ), bool>::value, "String API: rValue.tryAppend( 'A' )" );
	static_assert( std::is_same<decltype( s_rValue.tryAppend( 1u, s_nByte ) ), bool>::value, "String API: rValue.tryAppend( 1u, nByte )" );
	static_assert( std::is_same<decltype( s_rValue.tryAppend( s_nByte ) ), bool>::value, "String API: rValue.tryAppend( nByte )" );
	static_assert( std::is_same<decltype( s_rValue.insert( 0u, s_rBaseConst ) ), Ref>::value, "String API: rValue.insert( 0u, rBaseConst )" );
	static_assert( std::is_same<decltype( s_rValue.insert( 0u, s_rView ) ), Ref>::value, "String API: rValue.insert( 0u, view )" );
	static_assert( std::is_same<decltype( s_rValue.insert( 0u, s_szText ) ), Ref>::value, "String API: rValue.insert( 0u, szText )" );
	static_assert( std::is_same<decltype( s_rValue.insert( 0u, "A" ) ), Ref>::value, "String API: rValue.insert( 0u, 'A' )" );
	static_assert( std::is_same<decltype( s_rValue.insert( 0u, 1u, s_nByte ) ), Ref>::value, "String API: rValue.insert( 0u, 1u, nByte )" );
	static_assert( std::is_same<decltype( s_rValue.insert( 0u, s_szText, 1u ) ), Ref>::value, "String API: rValue.insert( 0u, szText, 1u )" );
	static_assert( std::is_same<decltype( s_rValue.try_insert( 0u, s_rBaseConst ) ), bool>::value, "String API: rValue.try_insert( 0u, rBaseConst )" );
	static_assert( std::is_same<decltype( s_rValue.try_insert( 0u, s_rView ) ), bool>::value, "String API: rValue.try_insert( 0u, view )" );
	static_assert( std::is_same<decltype( s_rValue.try_insert( 0u, s_szText ) ), bool>::value, "String API: rValue.try_insert( 0u, szText )" );
	static_assert( std::is_same<decltype( s_rValue.try_insert( 0u, "A" ) ), bool>::value, "String API: rValue.try_insert( 0u, 'A' )" );
	static_assert( std::is_same<decltype( s_rValue.try_insert( 0u, 1u, s_nByte ) ), bool>::value, "String API: rValue.try_insert( 0u, 1u, nByte )" );
	static_assert( std::is_same<decltype( s_rValue.try_insert( 0u, s_szText, 1u ) ), bool>::value, "String API: rValue.try_insert( 0u, szText, 1u )" );
	static_assert( std::is_same<decltype( s_rValue.tryInsert( 0u, s_rBaseConst ) ), bool>::value, "String API: rValue.tryInsert( 0u, rBaseConst )" );
	static_assert( std::is_same<decltype( s_rValue.tryInsert( 0u, s_rView ) ), bool>::value, "String API: rValue.tryInsert( 0u, view )" );
	static_assert( std::is_same<decltype( s_rValue.tryInsert( 0u, s_szText ) ), bool>::value, "String API: rValue.tryInsert( 0u, szText )" );
	static_assert( std::is_same<decltype( s_rValue.tryInsert( 0u, "A" ) ), bool>::value, "String API: rValue.tryInsert( 0u, 'A' )" );
	static_assert( std::is_same<decltype( s_rValue.tryInsert( 0u, 1u, s_nByte ) ), bool>::value, "String API: rValue.tryInsert( 0u, 1u, nByte )" );
	static_assert( std::is_same<decltype( s_rValue.replace( 0u, 1u, s_rBaseConst ) ), Ref>::value, "String API: rValue.replace( 0u, 1u, rBaseConst )" );
	static_assert( std::is_same<decltype( s_rValue.replace( 0u, 1u, s_rView ) ), Ref>::value, "String API: rValue.replace( 0u, 1u, view )" );
	static_assert( std::is_same<decltype( s_rValue.replace( 0u, 1u, s_szText ) ), Ref>::value, "String API: rValue.replace( 0u, 1u, szText )" );
	static_assert( std::is_same<decltype( s_rValue.replace( 0u, 1u, "A" ) ), Ref>::value, "String API: rValue.replace( 0u, 1u, 'A' )" );
	static_assert( std::is_same<decltype( s_rValue.replace( 0u, 1u, s_szText, 1u ) ), Ref>::value, "String API: rValue.replace( 0u, 1u, szText, 1u )" );
	static_assert( std::is_same<decltype( s_rValue.try_replace( 0u, 1u, s_rBaseConst ) ), bool>::value, "String API: rValue.try_replace( 0u, 1u, rBaseConst )" );
	static_assert( std::is_same<decltype( s_rValue.try_replace( 0u, 1u, s_rView ) ), bool>::value, "String API: rValue.try_replace( 0u, 1u, view )" );
	static_assert( std::is_same<decltype( s_rValue.try_replace( 0u, 1u, s_szText ) ), bool>::value, "String API: rValue.try_replace( 0u, 1u, szText )" );
	static_assert( std::is_same<decltype( s_rValue.try_replace( 0u, 1u, "A" ) ), bool>::value, "String API: rValue.try_replace( 0u, 1u, 'A' )" );
	static_assert( std::is_same<decltype( s_rValue.try_replace( 0u, 1u, s_szText, 1u ) ), bool>::value, "String API: rValue.try_replace( 0u, 1u, szText, 1u )" );
	static_assert( std::is_same<decltype( s_rValue.try_replace( 0u, s_nByte ) ), bool>::value, "String API: rValue.try_replace( 0u, nByte )" );
	static_assert( std::is_same<decltype( s_rValue.tryReplace( 0u, 1u, s_rBaseConst ) ), bool>::value, "String API: rValue.tryReplace( 0u, 1u, rBaseConst )" );
	static_assert( std::is_same<decltype( s_rValue.tryReplace( 0u, 1u, s_rView ) ), bool>::value, "String API: rValue.tryReplace( 0u, 1u, view )" );
	static_assert( std::is_same<decltype( s_rValue.tryReplace( 0u, 1u, s_szText ) ), bool>::value, "String API: rValue.tryReplace( 0u, 1u, szText )" );
	static_assert( std::is_same<decltype( s_rValue.tryReplace( 0u, 1u, "A" ) ), bool>::value, "String API: rValue.tryReplace( 0u, 1u, 'A' )" );
	static_assert( std::is_same<decltype( s_rValue.tryReplace( 0u, s_nByte ) ), bool>::value, "String API: rValue.tryReplace( 0u, nByte )" );
	static_assert( std::is_same<decltype( s_rValue.erase(  ) ), Ref>::value, "String API: rValue.erase(  )" );
	static_assert( std::is_same<decltype( s_rValue.try_erase(  ) ), bool>::value, "String API: rValue.try_erase(  )" );
	static_assert( std::is_same<decltype( s_rConst.substr(  ) ), SIRString>::value, "String API: rConst.substr(  )" );
	static_assert( std::is_same<decltype( s_rValue.erase( 0u ) ), Ref>::value, "String API: rValue.erase( 0u )" );
	static_assert( std::is_same<decltype( s_rValue.try_erase( 0u ) ), bool>::value, "String API: rValue.try_erase( 0u )" );
	static_assert( std::is_same<decltype( s_rConst.substr( 0u ) ), SIRString>::value, "String API: rConst.substr( 0u )" );
	static_assert( std::is_same<decltype( s_rValue.erase( 0u, 1u ) ), Ref>::value, "String API: rValue.erase( 0u, 1u )" );
	static_assert( std::is_same<decltype( s_rValue.try_erase( 0u, 1u ) ), bool>::value, "String API: rValue.try_erase( 0u, 1u )" );
	static_assert( std::is_same<decltype( s_rConst.substr( 0u, 1u ) ), SIRString>::value, "String API: rConst.substr( 0u, 1u )" );
	static_assert( std::is_same<decltype( s_rConst.try_get_byte( 0u, &s_nByte ) ), bool>::value, "String API: rConst.try_get_byte( 0u, &nByte )" );
	static_assert( std::is_same<decltype( s_rConst.try_get_byte( 0u, s_nByte ) ), bool>::value, "String API: rConst.try_get_byte( 0u, nByte )" );
	static_assert( std::is_same<decltype( s_rConst.tryGetByte( 0u, &s_nByte ) ), bool>::value, "String API: rConst.tryGetByte( 0u, &nByte )" );
	static_assert( std::is_same<decltype( s_rConst.tryGetByte( 0u, s_nByte ) ), bool>::value, "String API: rConst.tryGetByte( 0u, nByte )" );
	static_assert( std::is_same<decltype( s_rConst.try_at( 0u, s_pByte ) ), bool>::value, "String API: rConst.try_at( 0u, pByte )" );
	static_assert( std::is_same<decltype( s_rConst.try_get_view( s_rView ) ), bool>::value, "String API: rConst.try_get_view( view )" );
	static_assert( std::is_same<decltype( s_rConst.try_read_bytes( 0u, s_pOutput, 1u ) ), bool>::value, "String API: rConst.try_read_bytes( 0u, pOutput, 1u )" );
	static_assert( std::is_same<decltype( s_rConst.try_copy_to( s_pOutput, 2u ) ), bool>::value, "String API: rConst.try_copy_to( pOutput, 2u )" );
	static_assert( std::is_same<decltype( s_rConst.try_substr( 0u, 1u, s_rBase ) ), bool>::value, "String API: rConst.try_substr( 0u, 1u, rBase )" );
	static_assert( std::is_same<decltype( s_rValue.try_set_byte( 0u, s_nByte ) ), bool>::value, "String API: rValue.try_set_byte( 0u, nByte )" );
	static_assert( std::is_same<decltype( s_rValue.try_reserve( 0u ) ), bool>::value, "String API: rValue.try_reserve( 0u )" );
	static_assert( std::is_same<decltype( s_rValue.try_reserve_rounded( 0u ) ), bool>::value, "String API: rValue.try_reserve_rounded( 0u )" );
	static_assert( std::is_same<decltype( s_rValue.try_shrink_to_fit() ), bool>::value, "String API: rValue.try_shrink_to_fit()" );
	static_assert( std::is_same<decltype( s_rValue.try_resize( 0u ) ), bool>::value, "String API: rValue.try_resize( 0u )" );
	static_assert( std::is_same<decltype( s_rValue.try_resize( 0u, s_nByte ) ), bool>::value, "String API: rValue.try_resize( 0u, nByte )" );
	static_assert( std::is_same<decltype( s_rValue.try_push_back( s_nByte ) ), bool>::value, "String API: rValue.try_push_back( nByte )" );
	static_assert( std::is_same<decltype( s_rValue.try_pop_back() ), bool>::value, "String API: rValue.try_pop_back()" );
	static_assert( std::is_same<decltype( s_rValue.try_append_char( s_nByte ) ), bool>::value, "String API: rValue.try_append_char( nByte )" );
	static_assert( std::is_same<decltype( s_rValue.try_append_bytes( s_szText, 1u ) ), bool>::value, "String API: rValue.try_append_bytes( szText, 1u )" );
	static_assert( std::is_same<decltype( s_rValue.try_assign_bytes( s_szText, 1u ) ), bool>::value, "String API: rValue.try_assign_bytes( szText, 1u )" );
	static_assert( std::is_same<decltype( s_rValue.try_insert_bytes( 0u, s_szText, 1u ) ), bool>::value, "String API: rValue.try_insert_bytes( 0u, szText, 1u )" );
	static_assert( std::is_same<decltype( s_rValue.try_replace_bytes( 0u, 1u, s_szText, 1u ) ), bool>::value, "String API: rValue.try_replace_bytes( 0u, 1u, szText, 1u )" );
	static_assert( std::is_same<decltype( s_rValue.try_append_batch( &s_rView, 1u ) ), bool>::value, "String API: rValue.try_append_batch( &view, 1u )" );
	static_assert( std::is_same<decltype( s_rConst.find( s_rBaseConst ) ), Size>::value, "String API: rConst.find( rBaseConst )" );
	static_assert( std::is_same<decltype( s_rConst.find( s_rBaseConst, 0u ) ), Size>::value, "String API: rConst.find( rBaseConst, 0u )" );
	static_assert( std::is_same<decltype( s_rConst.find( s_rView ) ), Size>::value, "String API: rConst.find( view )" );
	static_assert( std::is_same<decltype( s_rConst.find( s_rView, 0u ) ), Size>::value, "String API: rConst.find( view, 0u )" );
	static_assert( std::is_same<decltype( s_rConst.find( s_szText ) ), Size>::value, "String API: rConst.find( szText )" );
	static_assert( std::is_same<decltype( s_rConst.find( s_szText, 0u ) ), Size>::value, "String API: rConst.find( szText, 0u )" );
	static_assert( std::is_same<decltype( s_rConst.find( "A" ) ), Size>::value, "String API: rConst.find( 'A' )" );
	static_assert( std::is_same<decltype( s_rConst.find( "A", 0u ) ), Size>::value, "String API: rConst.find( 'A', 0u )" );
	static_assert( std::is_same<decltype( s_rConst.find( s_nByte ) ), Size>::value, "String API: rConst.find( nByte )" );
	static_assert( std::is_same<decltype( s_rConst.find( s_nByte, 0u ) ), Size>::value, "String API: rConst.find( nByte, 0u )" );
	static_assert( std::is_same<decltype( s_rConst.rfind( s_rBaseConst ) ), Size>::value, "String API: rConst.rfind( rBaseConst )" );
	static_assert( std::is_same<decltype( s_rConst.rfind( s_rBaseConst, 0u ) ), Size>::value, "String API: rConst.rfind( rBaseConst, 0u )" );
	static_assert( std::is_same<decltype( s_rConst.rfind( s_rView ) ), Size>::value, "String API: rConst.rfind( view )" );
	static_assert( std::is_same<decltype( s_rConst.rfind( s_rView, 0u ) ), Size>::value, "String API: rConst.rfind( view, 0u )" );
	static_assert( std::is_same<decltype( s_rConst.rfind( s_szText ) ), Size>::value, "String API: rConst.rfind( szText )" );
	static_assert( std::is_same<decltype( s_rConst.rfind( s_szText, 0u ) ), Size>::value, "String API: rConst.rfind( szText, 0u )" );
	static_assert( std::is_same<decltype( s_rConst.rfind( "A" ) ), Size>::value, "String API: rConst.rfind( 'A' )" );
	static_assert( std::is_same<decltype( s_rConst.rfind( "A", 0u ) ), Size>::value, "String API: rConst.rfind( 'A', 0u )" );
	static_assert( std::is_same<decltype( s_rConst.rfind( s_nByte ) ), Size>::value, "String API: rConst.rfind( nByte )" );
	static_assert( std::is_same<decltype( s_rConst.rfind( s_nByte, 0u ) ), Size>::value, "String API: rConst.rfind( nByte, 0u )" );
	static_assert( std::is_same<decltype( s_rConst.contains( s_rBaseConst ) ), bool>::value, "String API: rConst.contains( rBaseConst )" );
	static_assert( std::is_same<decltype( s_rConst.contains( s_rView ) ), bool>::value, "String API: rConst.contains( view )" );
	static_assert( std::is_same<decltype( s_rConst.contains( s_szText ) ), bool>::value, "String API: rConst.contains( szText )" );
	static_assert( std::is_same<decltype( s_rConst.contains( "A" ) ), bool>::value, "String API: rConst.contains( 'A' )" );
	static_assert( std::is_same<decltype( s_rConst.contains( s_nByte ) ), bool>::value, "String API: rConst.contains( nByte )" );
	static_assert( std::is_same<decltype( s_rConst.starts_with( s_rView ) ), bool>::value, "String API: rConst.starts_with( view )" );
	static_assert( std::is_same<decltype( s_rConst.starts_with( s_szText ) ), bool>::value, "String API: rConst.starts_with( szText )" );
	static_assert( std::is_same<decltype( s_rConst.starts_with( "A" ) ), bool>::value, "String API: rConst.starts_with( 'A' )" );
	static_assert( std::is_same<decltype( s_rConst.starts_with( s_nByte ) ), bool>::value, "String API: rConst.starts_with( nByte )" );
	static_assert( std::is_same<decltype( s_rConst.ends_with( s_rView ) ), bool>::value, "String API: rConst.ends_with( view )" );
	static_assert( std::is_same<decltype( s_rConst.ends_with( s_szText ) ), bool>::value, "String API: rConst.ends_with( szText )" );
	static_assert( std::is_same<decltype( s_rConst.ends_with( "A" ) ), bool>::value, "String API: rConst.ends_with( 'A' )" );
	static_assert( std::is_same<decltype( s_rConst.ends_with( s_nByte ) ), bool>::value, "String API: rConst.ends_with( nByte )" );
	static_assert( std::is_same<decltype( s_rConst.compare( s_rView ) ), int>::value, "String API: rConst.compare( view )" );
	static_assert( std::is_same<decltype( s_rConst.compare( s_szText ) ), int>::value, "String API: rConst.compare( szText )" );
	static_assert( std::is_same<decltype( s_rConst.compare( "A" ) ), int>::value, "String API: rConst.compare( 'A' )" );
	static_assert( std::is_same<decltype( s_rConst.compare( s_rBaseConst ) ), int>::value, "String API: rConst.compare( rBaseConst )" );
	static_assert( std::is_same<decltype( s_rValue = s_rBaseConst ), Ref>::value, "String API: rValue = rBaseConst" );
	static_assert( std::is_same<decltype( s_rValue += s_rBaseConst ), Ref>::value, "String API: rValue += rBaseConst" );
	static_assert( std::is_same<decltype( s_rValue = s_rView ), Ref>::value, "String API: rValue = view" );
	static_assert( std::is_same<decltype( s_rValue += s_rView ), Ref>::value, "String API: rValue += view" );
	static_assert( std::is_same<decltype( s_rValue = s_szText ), Ref>::value, "String API: rValue = szText" );
	static_assert( std::is_same<decltype( s_rValue += s_szText ), Ref>::value, "String API: rValue += szText" );
	static_assert( std::is_same<decltype( s_rValue = "A" ), Ref>::value, "String API: rValue = 'A'" );
	static_assert( std::is_same<decltype( s_rValue += "A" ), Ref>::value, "String API: rValue += 'A'" );
	static_assert( std::is_same<decltype( s_rValue = s_nByte ), Ref>::value, "String API: rValue = nByte" );
	static_assert( std::is_same<decltype( s_rValue += s_nByte ), Ref>::value, "String API: rValue += nByte" );
	static_assert( std::is_same<decltype( s_rConst == s_rBaseConst ), bool>::value, "String API: rConst == rBaseConst" );
	static_assert( std::is_same<decltype( s_rBaseConst == s_rConst ), bool>::value, "String API: rBaseConst == rConst" );
	static_assert( std::is_same<decltype( s_rConst == s_rView ), bool>::value, "String API: rConst == view" );
	static_assert( std::is_same<decltype( s_rView == s_rConst ), bool>::value, "String API: view == rConst" );
	static_assert( std::is_same<decltype( s_rConst == s_szText ), bool>::value, "String API: rConst == szText" );
	static_assert( std::is_same<decltype( s_szText == s_rConst ), bool>::value, "String API: szText == rConst" );
	static_assert( std::is_same<decltype( s_rConst == "A" ), bool>::value, "String API: rConst == 'A'" );
	static_assert( std::is_same<decltype( "A" == s_rConst ), bool>::value, "String API: 'A' == rConst" );
	static_assert( std::is_same<decltype( s_rConst != s_rBaseConst ), bool>::value, "String API: rConst != rBaseConst" );
	static_assert( std::is_same<decltype( s_rBaseConst != s_rConst ), bool>::value, "String API: rBaseConst != rConst" );
	static_assert( std::is_same<decltype( s_rConst != s_rView ), bool>::value, "String API: rConst != view" );
	static_assert( std::is_same<decltype( s_rView != s_rConst ), bool>::value, "String API: view != rConst" );
	static_assert( std::is_same<decltype( s_rConst != s_szText ), bool>::value, "String API: rConst != szText" );
	static_assert( std::is_same<decltype( s_szText != s_rConst ), bool>::value, "String API: szText != rConst" );
	static_assert( std::is_same<decltype( s_rConst != "A" ), bool>::value, "String API: rConst != 'A'" );
	static_assert( std::is_same<decltype( "A" != s_rConst ), bool>::value, "String API: 'A' != rConst" );
	static_assert( std::is_same<decltype( s_rConst < s_rBaseConst ), bool>::value, "String API: rConst < rBaseConst" );
	static_assert( std::is_same<decltype( s_rBaseConst < s_rConst ), bool>::value, "String API: rBaseConst < rConst" );
	static_assert( std::is_same<decltype( s_rConst < s_rView ), bool>::value, "String API: rConst < view" );
	static_assert( std::is_same<decltype( s_rView < s_rConst ), bool>::value, "String API: view < rConst" );
	static_assert( std::is_same<decltype( s_rConst < s_szText ), bool>::value, "String API: rConst < szText" );
	static_assert( std::is_same<decltype( s_szText < s_rConst ), bool>::value, "String API: szText < rConst" );
	static_assert( std::is_same<decltype( s_rConst < "A" ), bool>::value, "String API: rConst < 'A'" );
	static_assert( std::is_same<decltype( "A" < s_rConst ), bool>::value, "String API: 'A' < rConst" );
	static_assert( std::is_same<decltype( s_rConst <= s_rBaseConst ), bool>::value, "String API: rConst <= rBaseConst" );
	static_assert( std::is_same<decltype( s_rBaseConst <= s_rConst ), bool>::value, "String API: rBaseConst <= rConst" );
	static_assert( std::is_same<decltype( s_rConst <= s_rView ), bool>::value, "String API: rConst <= view" );
	static_assert( std::is_same<decltype( s_rView <= s_rConst ), bool>::value, "String API: view <= rConst" );
	static_assert( std::is_same<decltype( s_rConst <= s_szText ), bool>::value, "String API: rConst <= szText" );
	static_assert( std::is_same<decltype( s_szText <= s_rConst ), bool>::value, "String API: szText <= rConst" );
	static_assert( std::is_same<decltype( s_rConst <= "A" ), bool>::value, "String API: rConst <= 'A'" );
	static_assert( std::is_same<decltype( "A" <= s_rConst ), bool>::value, "String API: 'A' <= rConst" );
	static_assert( std::is_same<decltype( s_rConst > s_rBaseConst ), bool>::value, "String API: rConst > rBaseConst" );
	static_assert( std::is_same<decltype( s_rBaseConst > s_rConst ), bool>::value, "String API: rBaseConst > rConst" );
	static_assert( std::is_same<decltype( s_rConst > s_rView ), bool>::value, "String API: rConst > view" );
	static_assert( std::is_same<decltype( s_rView > s_rConst ), bool>::value, "String API: view > rConst" );
	static_assert( std::is_same<decltype( s_rConst > s_szText ), bool>::value, "String API: rConst > szText" );
	static_assert( std::is_same<decltype( s_szText > s_rConst ), bool>::value, "String API: szText > rConst" );
	static_assert( std::is_same<decltype( s_rConst > "A" ), bool>::value, "String API: rConst > 'A'" );
	static_assert( std::is_same<decltype( "A" > s_rConst ), bool>::value, "String API: 'A' > rConst" );
	static_assert( std::is_same<decltype( s_rConst >= s_rBaseConst ), bool>::value, "String API: rConst >= rBaseConst" );
	static_assert( std::is_same<decltype( s_rBaseConst >= s_rConst ), bool>::value, "String API: rBaseConst >= rConst" );
	static_assert( std::is_same<decltype( s_rConst >= s_rView ), bool>::value, "String API: rConst >= view" );
	static_assert( std::is_same<decltype( s_rView >= s_rConst ), bool>::value, "String API: view >= rConst" );
	static_assert( std::is_same<decltype( s_rConst >= s_szText ), bool>::value, "String API: rConst >= szText" );
	static_assert( std::is_same<decltype( s_szText >= s_rConst ), bool>::value, "String API: szText >= rConst" );
	static_assert( std::is_same<decltype( s_rConst >= "A" ), bool>::value, "String API: rConst >= 'A'" );
	static_assert( std::is_same<decltype( "A" >= s_rConst ), bool>::value, "String API: 'A' >= rConst" );
	static_assert( std::is_same<decltype( s_rConst + s_rBaseConst ), SIRString>::value, "String API: rConst + rBaseConst" );
	static_assert( std::is_same<decltype( s_rConst + s_rView ), SIRString>::value, "String API: rConst + view" );
	static_assert( std::is_same<decltype( s_rConst + s_szText ), SIRString>::value, "String API: rConst + szText" );
	static_assert( std::is_same<decltype( s_rConst + "A" ), SIRString>::value, "String API: rConst + 'A'" );
	static_assert( std::is_same<decltype( s_rConst + s_nByte ), SIRString>::value, "String API: rConst + nByte" );
	static_assert( std::is_same<decltype( s_rBaseConst + s_rConst ), SIRString>::value, "String API: rBaseConst + rConst" );
	static_assert( std::is_same<decltype( s_rView + s_rConst ), SIRString>::value, "String API: view + rConst" );
	static_assert( std::is_same<decltype( s_szText + s_rConst ), SIRString>::value, "String API: szText + rConst" );
	static_assert( std::is_same<decltype( "A" + s_rConst ), SIRString>::value, "String API: 'A' + rConst" );
	static_assert( std::is_copy_constructible<TString>::value, "String copy construction" );
	static_assert( std::is_move_constructible<TString>::value && std::is_nothrow_move_constructible<TString>::value, "String move construction" );
	static_assert( std::is_copy_assignable<TString>::value && std::is_move_assignable<TString>::value, "String assignment" );
	static_assert( std::is_nothrow_move_assignable<TString>::value && std::is_nothrow_destructible<TString>::value, "String nonthrowing lifecycle" );
};

static_assert( sizeof( SIRStringAPIContract<SIRString> ) > 0, "SIRString violates the common string API" );
static_assert( sizeof( SIRStringAPIContract<SIRSharedString> ) > 0, "SIRSharedString violates the common string API" );
static_assert( sizeof( SIRStringAPIContract<SIRArenaString> ) > 0, "SIRArenaString violates the common string API" );
static_assert( sizeof( SIRStringAPIContract<SIRCompressedString> ) > 0, "SIRCompressedString violates the common string API" );
static_assert( sizeof( SIRStringAPIContract<SIRCordString> ) > 0, "SIRCordString violates the common string API" );
static_assert( sizeof( SIRStringAPIContract<SIRRopeString> ) > 0, "SIRRopeString violates the common string API" );
static_assert( sizeof( SIRStringAPIContract<SIRFixedString<0>> ) > 0, "SIRFixedString<0> violates the common string API" );
static_assert( sizeof( SIRStringAPIContract<SIRFixedString<32>> ) > 0, "SIRFixedString<32> violates the common string API" );
static_assert( sizeof( SIRStringAPIContract<SIRFixedString<300>> ) > 0, "SIRFixedString<300> violates the common string API" );
static_assert( sizeof( SIRStringAPIContract<SIRPackedString<uint16_t>> ) > 0, "SIRPackedString<uint16_t> violates the common string API" );
static_assert( sizeof( SIRStringAPIContract<SIRPackedString<uint32_t>> ) > 0, "SIRPackedString<uint32_t> violates the common string API" );
static_assert( sizeof( SIRStringAPIContract<SIRPackedString<uint64_t>> ) > 0, "SIRPackedString<uint64_t> violates the common string API" );
static_assert( sizeof( SIRStringAPIContract<SIRRadixString<uint16_t, 36>> ) > 0, "SIRRadixString<uint16_t, 36> violates the common string API" );
static_assert( sizeof( SIRStringAPIContract<SIRRadixString<uint16_t, 64>> ) > 0, "SIRRadixString<uint16_t, 64> violates the common string API" );
static_assert( sizeof( SIRStringAPIContract<SIRRadixString<uint32_t, 36>> ) > 0, "SIRRadixString<uint32_t, 36> violates the common string API" );
static_assert( sizeof( SIRStringAPIContract<SIRRadixString<uint32_t, 64>> ) > 0, "SIRRadixString<uint32_t, 64> violates the common string API" );
static_assert( sizeof( SIRStringAPIContract<SIRRadixString<uint64_t, 36>> ) > 0, "SIRRadixString<uint64_t, 36> violates the common string API" );
static_assert( sizeof( SIRStringAPIContract<SIRRadixString<uint64_t, 64>> ) > 0, "SIRRadixString<uint64_t, 64> violates the common string API" );

namespace
{
template <typename T>
void string_lifetime( T& rValue )
{
	T copy( rValue );
	rValue = copy;
	T moved( std::move( copy ) );
	rValue = std::move( moved );
}
[[maybe_unused]] void string_lifetime_0( SIRString& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void string_lifetime_1( SIRSharedString& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void string_lifetime_2( SIRArenaString& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void string_lifetime_3( SIRCompressedString& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void string_lifetime_4( SIRCordString& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void string_lifetime_5( SIRRopeString& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void string_lifetime_6( SIRFixedString<0>& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void string_lifetime_7( SIRFixedString<32>& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void string_lifetime_8( SIRFixedString<300>& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void string_lifetime_9( SIRPackedString<uint16_t>& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void string_lifetime_10( SIRPackedString<uint32_t>& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void string_lifetime_11( SIRPackedString<uint64_t>& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void string_lifetime_12( SIRRadixString<uint16_t, 36>& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void string_lifetime_13( SIRRadixString<uint16_t, 64>& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void string_lifetime_14( SIRRadixString<uint32_t, 36>& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void string_lifetime_15( SIRRadixString<uint32_t, 64>& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void string_lifetime_16( SIRRadixString<uint64_t, 36>& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void string_lifetime_17( SIRRadixString<uint64_t, 64>& rValue ) { string_lifetime( rValue ); }

template <typename T, bool Copy, bool Move>
constexpr bool string_policy( void ) noexcept
{
	static_assert( std::is_copy_constructible<T>::value == Copy, "String support copy construction" );
	static_assert( std::is_copy_assignable<T>::value == Copy, "String support copy assignment" );
	static_assert( std::is_move_constructible<T>::value == Move, "String support move construction" );
	static_assert( std::is_move_assignable<T>::value == Move, "String support move assignment" );
	static_assert( std::is_nothrow_destructible<T>::value, "String support destruction" );
	return true;
}

template <typename T>
void string_move( T& rValue )
{
	T moved( std::move( rValue ) );
	rValue = std::move( moved );
}
static_assert( string_policy<SIRStringView, true, true>(), "SIRStringView" );
static_assert( string_policy<SIRStringAtom, true, true>(), "SIRStringAtom" );
static_assert( string_policy<SIRStringID, true, true>(), "SIRStringID" );
static_assert( string_policy<SIROffsetString, true, true>(), "SIROffsetString" );
static_assert( string_policy<SIRPackedOffsetString<8>, true, true>(), "SIRPackedOffsetString<8>" );
static_assert( string_policy<SIROffsetIndex, true, true>(), "SIROffsetIndex" );
static_assert( string_policy<SIRCompressedTextCodec, true, true>(), "SIRCompressedTextCodec" );
static_assert( string_policy<SIRStringSearchPattern, true, true>(), "SIRStringSearchPattern" );
static_assert( string_policy<SIRStringFormatProgram<64>, true, true>(), "SIRStringFormatProgram<64>" );
static_assert( string_policy<SIRFixedTextBuffer<32>, true, true>(), "SIRFixedTextBuffer<32>" );
static_assert( string_policy<SIRStringTwine<8>, true, true>(), "SIRStringTwine<8>" );
static_assert( string_policy<SIRStringByteIterator<SIRString>, true, true>(), "SIRStringByteIterator<SIRString>" );
static_assert( string_policy<SIRStringTextRef, true, true>(), "SIRStringTextRef" );
static_assert( string_policy<SIRStringLease, false, true>(), "SIRStringLease" );
static_assert( string_policy<SIRStringEpochLease, false, true>(), "SIRStringEpochLease" );
static_assert( string_policy<SIRStringPool, false, false>(), "SIRStringPool" );
static_assert( string_policy<SIRStringEpoch, false, false>(), "SIRStringEpoch" );
static_assert( string_policy<SIRBiasedString, false, false>(), "SIRBiasedString" );
static_assert( string_policy<SIRBiasedStringLease, false, false>(), "SIRBiasedStringLease" );
static_assert( string_policy<SIRStringDictionary, false, false>(), "SIRStringDictionary" );
static_assert( string_policy<SIRSharedStringSlab, false, false>(), "SIRSharedStringSlab" );
static_assert( string_policy<SIRStringArena, false, false>(), "SIRStringArena" );
static_assert( string_policy<SIRStringArenaSlabSource, false, false>(), "SIRStringArenaSlabSource" );
static_assert( string_policy<SIRVirtualStringArena, false, false>(), "SIRVirtualStringArena" );
static_assert( string_policy<SIRGapBuffer, false, false>(), "SIRGapBuffer" );
static_assert( string_policy<SIRPagedGapBuffer, false, false>(), "SIRPagedGapBuffer" );
static_assert( string_policy<SIRPersistentRope, false, false>(), "SIRPersistentRope" );
static_assert( string_policy<SIRRopeEditor, false, false>(), "SIRRopeEditor" );
static_assert( string_policy<SIRCordEditor, false, false>(), "SIRCordEditor" );
static_assert( string_policy<SIRStringBuilder, false, false>(), "SIRStringBuilder" );
static_assert( string_policy<SIRStringRegistryGuard, false, false>(), "SIRStringRegistryGuard" );
static_assert( string_policy<SIRStringPoolCacheSlot, false, false>(), "Pinned pool cache slot" );
static_assert( !std::is_destructible<SIRCookedStringIndex>::value && !std::is_default_constructible<SIRCookedStringIndex>::value, "Static cooked-index utility" );
[[maybe_unused]] void support_string_lifetime_0( SIRStringView& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void support_string_lifetime_1( SIRStringAtom& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void support_string_lifetime_2( SIRStringID& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void support_string_lifetime_3( SIROffsetString& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void support_string_lifetime_4( SIRPackedOffsetString<8>& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void support_string_lifetime_5( SIROffsetIndex& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void support_string_lifetime_6( SIRCompressedTextCodec& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void support_string_lifetime_7( SIRStringSearchPattern& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void support_string_lifetime_8( SIRStringFormatProgram<64>& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void support_string_lifetime_9( SIRFixedTextBuffer<32>& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void support_string_lifetime_10( SIRStringTwine<8>& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void support_string_lifetime_11( SIRStringByteIterator<SIRString>& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void support_string_lifetime_12( SIRStringTextRef& rValue ) { string_lifetime( rValue ); }
[[maybe_unused]] void support_string_move_0( SIRStringLease& rValue ) { string_move( rValue ); }
[[maybe_unused]] void support_string_move_1( SIRStringEpochLease& rValue ) { string_move( rValue ); }
}
