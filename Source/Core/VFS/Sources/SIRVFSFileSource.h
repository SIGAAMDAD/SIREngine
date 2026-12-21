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

#ifndef __SIR_VFSFILESOURCE_H__
#define __SIR_VFSFILESOURCE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/VFS/Files/SIRVFSFile.h>
#include <Core/VFS/Mounts/SIRVFSMountTable.h>
#include <Core/Memory/Allocators/SIRPoolAllocator.h>

// Internal Godot-derived source interface: lookup/open/query/enumeration.
// No external public mount mutation authority. Implementations are private
// backend sources: SIRVFSDirectorySource (native) and SIRVFSPackSource
// (SIRPack archive). The mount table owns source registration; sources only
// resolve within their own authenticated mount generation.
class SIRVFSFileSource
{
public:
	virtual ~SIRVFSFileSource( void ) noexcept = default;

	// Open one logical entry relative to this source's authorized root.
	// Granted flags are the local read/write/create/truncate/append/exclusive
	// equivalents. Invalid combinations are rejected before any side effect.
	// The VFS owns the preallocated slot. Construct exactly one file on success;
	// on failure leave the output null and no live object in the slot.
	[[nodiscard]] virtual bool supportsFileStorage( const SIRPoolAllocator& rPool ) const noexcept = 0;
	[[nodiscard]] virtual SIRFileResult open( const SIRVFSPath& rCanonicalPath,
		uint32_t nGrantedFlags,
		SIRSpan<uint8_t> storage,
		SIRVFSFile **ppFile ) noexcept = 0;

	// Read metadata using the same visible-source selection as open.
	[[nodiscard]] virtual SIRFileResult query( const SIRVFSPath& rCanonicalPath, SIRVFSFileInfo *pInfo ) noexcept = 0;

	// Enumerate the approved visible logical directory. Suppress shadowed
	// duplicates. Callback data remains valid through the synchronous
	// callback. Return false from the visitor to stop enumeration.
	[[nodiscard]] virtual SIRFileResult enumerate( const SIRVFSPath& rCanonicalDirectory, sirVFSVisitor_t pfnVisitor, void *pContext ) noexcept = 0;
	[[nodiscard]] virtual SIRVFSResult resolveLink( const SIRVFSPath&, SIRVFSLinkResolution *pResolution ) noexcept
	{
		if ( pResolution ) {
			*pResolution = {};
		}
		return SIRVFSResult::VfsUnsupported;
	}
	[[nodiscard]] virtual SIRVFSResult openResolved(
		const SIRVFSLinkResolution&,
		uint32_t,
		SIRSpan<uint8_t>,
		SIRVFSFile **ppFile
	) noexcept
	{
		if ( ppFile ) {
			*ppFile = nullptr;
		}
		return SIRVFSResult::VfsUnsupported;
	}
	[[nodiscard]] virtual SIRVFSResult enumerateResolved(
		const SIRVFSLinkResolution&,
		sirVFSVisitor_t,
		void *
	) noexcept
	{
		return SIRVFSResult::VfsUnsupported;
	}

	// All non-directory sources are read-only by default.
	[[nodiscard]] virtual SIRVFSResult createDirectory( const SIRVFSPath&, bool ) noexcept
	{
		return SIRVFSResult::VfsForbidden;
	}

	[[nodiscard]] virtual SIRVFSResult remove( const SIRVFSPath& ) noexcept
	{
		return SIRVFSResult::VfsForbidden;
	}
	[[nodiscard]] virtual SIRVFSResult removeLink( const SIRVFSPath& ) noexcept
	{
		return SIRVFSResult::VfsForbidden;
	}
	[[nodiscard]] virtual SIRVFSResult createLink( const SIRVFSPath&, const SIRVFSPath& ) noexcept
	{
		return SIRVFSResult::VfsUnsupported;
	}

	[[nodiscard]] virtual SIRVFSResult rename( const SIRVFSPath&, const SIRVFSPath& ) noexcept
	{
		return SIRVFSResult::VfsForbidden;
	}

	[[nodiscard]] virtual SIRVFSResult writeAtomically( const SIRVFSAtomicWriteRequest& ) noexcept
	{
		return SIRVFSResult::VfsForbidden;
	}

protected:
	SIRVFSFileSource( void ) noexcept = default;

	template <typename T>
	static bool fitsFileStorage( SIRSpan<uint8_t> storage ) noexcept
	{
		return storage.data() != nullptr && storage.size() >= sizeof( T ) && reinterpret_cast<uintptr_t>( storage.data() ) % alignof( T ) == 0;
	}

private:
};

#endif // __SIR_VFSFILESOURCE_H__
