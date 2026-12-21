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

#ifndef __SIR_SHAREDSTRING_H__
#define __SIR_SHAREDSTRING_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Strings/SIRString.h>

struct SIRSharedStringHeader;
struct SIRSharedStringSlabHeader;

// One explicit allocator-domain slab. Retiring the owner stops allocations;
// live immutable strings keep the slab resident until the last release.
// Initialization/reset of the same owner require external exclusion.
class SIRSharedStringSlab final
{
public:
	explicit SIRSharedStringSlab() noexcept = default;
	explicit SIRSharedStringSlab( const SIRSharedStringSlab& ) = delete;
	explicit SIRSharedStringSlab( SIRSharedStringSlab&& ) = delete;
	~SIRSharedStringSlab() noexcept;
	SIRSharedStringSlab& operator=( const SIRSharedStringSlab& ) = delete;
	SIRSharedStringSlab& operator=( SIRSharedStringSlab&& ) = delete;
	[[nodiscard]] bool tryInitialize( const SIRContainerAllocator *pAllocator, uint32_t nPayloadCapacity ) noexcept;
	[[nodiscard]] uint32_t getPayloadCapacity( void ) const noexcept;
	[[nodiscard]] bool try_initialize( uint32_t nPayloadCapacity ) noexcept
	{
		return tryInitialize( getDefaultAllocator(), nPayloadCapacity );
	}
	void reset( void ) noexcept;


	// Fallible STL-style aliases; legacy names remain source-compatible.
	[[nodiscard]] bool try_initialize( const SIRContainerAllocator *pAllocator, uint32_t nPayloadCapacity ) noexcept
	{
		return tryInitialize( pAllocator, nPayloadCapacity );
	}

private:
	friend class SIRSharedString;
	static constexpr uint32_t SLAB_BYTES = 65536;
	[[nodiscard]] bool allocate( SIRStringView view, SIRSharedStringHeader *& pHeader ) noexcept;
	[[nodiscard]] static SIRSharedStringSlabHeader *ownerOf( const SIRSharedStringHeader *pHeader ) noexcept;
	static void release( SIRSharedStringHeader *pHeader ) noexcept;
	static void releaseStorage( SIRStringExternalStorage *pStorage ) noexcept;
	static void destroy( SIRSharedStringSlabHeader *pSlab ) noexcept;
	SIRSharedStringSlabHeader *m_pSlab{};
};

// Common pooled ownership; a slab is an optional physical storage provider.
class SIRSharedString final : public SIRString
{
public:
	SIRSharedString( const SIRSharedString& rOther ) = default;
	SIRSharedString( SIRSharedString&& rOther ) noexcept = default;
	SIRSharedString& operator=( const SIRSharedString& rOther ) = default;
	SIRSharedString& operator=( SIRSharedString&& rOther ) noexcept = default;
	~SIRSharedString( void ) noexcept = default;

	static bool try_clone_construct( SIRSharedString *pDestination, const SIRSharedString& rSource ) noexcept
	{
		return tryCloneOwner( pDestination, rSource );
	}

	using SIRString::operator=;
	explicit SIRSharedString( void ) noexcept = default;
	explicit SIRSharedString( SIRStringPool& rPool ) noexcept : SIRString( rPool ) {}
	using SIRString::tryAssign;
	using SIRString::try_assign;
	[[nodiscard]] bool tryAssign( const SIRContainerAllocator *pAllocator, SIRStringView view ) noexcept;
	[[nodiscard]] bool tryAssign( SIRSharedStringSlab& rSlab, SIRStringView view ) noexcept;
	[[nodiscard]] bool try_assign_with_fallback( SIRSharedStringSlab& rSlab, SIRStringView view ) noexcept;
	[[nodiscard]] bool tryBindStatic( const SIRStringView& rView ) noexcept;
	bool tryBindStatic( const SIRStringView&& ) = delete;
	[[nodiscard]] bool tryShare( const SIRSharedString& rOther ) noexcept;
	void reset( void ) noexcept;
	[[nodiscard]] bool try_assign( const SIRContainerAllocator *pAllocator, SIRStringView view ) noexcept { return tryAssign( pAllocator, view ); }
	[[nodiscard]] bool try_assign( SIRSharedStringSlab& rSlab, SIRStringView view ) noexcept { return tryAssign( rSlab, view ); }
	[[nodiscard]] bool try_bind_static( const SIRStringView& rView ) noexcept { return tryBindStatic( rView ); }
	bool try_bind_static( const SIRStringView&& ) = delete;
	[[nodiscard]] bool try_share( const SIRSharedString& rOther ) noexcept { return tryShare( rOther ); }
};

#endif // __SIR_SHAREDSTRING_H__
