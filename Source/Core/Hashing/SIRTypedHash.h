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

#ifndef __SIR_TYPED_HASH_H__
#define __SIR_TYPED_HASH_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Hashing/SIRHashOps.h>
#include <type_traits>
#include <Core/Strings/SIRStringView.h>

template <typename T>
struct SIRTypedHash
{
	size_t operator()( const T& rKey ) const noexcept
	{
		if constexpr ( std::is_integral<T>::value || std::is_enum<T>::value ) {
			if constexpr ( sizeof( T ) > sizeof( size_t ) ) {
				return static_cast<size_t>( SIRHashOps::murmurFinal( static_cast<uint64_t>( rKey ) ) );
			}
			return static_cast<size_t>( rKey );
		} else if constexpr ( std::is_pointer<T>::value ) {
			return reinterpret_cast<size_t>( rKey );
		} else if constexpr ( std::is_floating_point<T>::value && ( sizeof( T ) == 4 || sizeof( T ) == 8 ) ) {
			if ( rKey == T( 0 ) ) {
				return 0;
			}
			using Bits = typename std::conditional<sizeof( T ) == 4, uint32_t, uint64_t>::type;
			Bits nBits;
			memcpy( &nBits, &rKey, sizeof( nBits ) );
			return SIRTypedHash<Bits>{}( nBits );
		} else {
			static_assert( std::is_integral<T>::value, "Provide a SIR hash policy for this key type" );
			return 0;
		}
	}
};

template <>
struct SIRTypedHash<SIRStringView>
{
	size_t operator()( const SIRStringView& rKey ) const noexcept
	{
		return static_cast<size_t>( SIRHashOps::fnv64( rKey.getData(), rKey.getSize() ) );
	}
};

// Mixing is a storage policy: the same choice must be used for probing,
// insertion, and rehashing. PreMixed requires caller-provided hash quality.
enum class SIRHashMixPolicy : uint8_t
{
	MurmurPrefix,
	SingleMultiply,
	FullAvalanche,
	PreMixed,
	WidthAdaptive
};

class SIRHashMix final
{
public:
	static size_t mixHash( size_t nHash ) noexcept
	{
#if SIZE_MAX > UINT32_MAX
		return static_cast<size_t>( SIRHashOps::murmurPrefix( nHash ) );
#else
		return SIRHashOps::murmurFinal32( static_cast<uint32_t>( nHash ) );
#endif
	}

	template <SIRHashMixPolicy MIX>
	static size_t mixWithPolicy( size_t nHash ) noexcept
	{
		if constexpr ( MIX == SIRHashMixPolicy::PreMixed ) {
			return nHash;
		} else if constexpr ( MIX == SIRHashMixPolicy::SingleMultiply && sizeof( size_t ) == 8 ) {
			return static_cast<size_t>( SIRHashOps::singleMultiply( nHash ) );
		} else if constexpr ( MIX == SIRHashMixPolicy::FullAvalanche && sizeof( size_t ) == 8 ) {
			return static_cast<size_t>( SIRHashOps::murmurFinal( nHash ) );
		} else {
			return mixHash( nHash );
		}
	}

	// Preserve explicit mixing policies and the supplied hash functor. Only
	// default narrow-integer hashing selects the shorter multiplication path.
	template <SIRHashMixPolicy MIX, typename Key, typename Hash>
	static size_t mixKey( const Hash& rHash, const Key& rKey )
	{
		const size_t nHash = rHash( rKey );
		if constexpr ( MIX == SIRHashMixPolicy::WidthAdaptive && sizeof( size_t ) == 8 ) {
			if constexpr ( std::is_integral<Key>::value && sizeof( Key ) <= 4 && std::is_same<Hash, SIRTypedHash<Key>>::value ) {
				return static_cast<size_t>( SIRHashOps::singleMultiply( static_cast<uint32_t>( nHash ) ) );
			}
		}
		return mixWithPolicy<MIX>( nHash );
	}

	static constexpr size_t narrowInteger( uint64_t nKey ) noexcept
	{
		return static_cast<size_t>( SIRHashOps::multiply( nKey ) >> 32 );
	}
};
#endif // __SIR_TYPED_HASH_H__
