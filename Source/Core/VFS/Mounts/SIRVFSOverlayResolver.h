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

#ifndef __SIR_VFS_OVERLAY_RESOLVER_H__
#define __SIR_VFS_OVERLAY_RESOLVER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/VFS/Mounts/SIRVFSMountTable.h>

enum class SIRVFSProbeResult : uint8_t
{
	VfsProbePresent = 0,
	VfsProbeMissing,
	VfsProbeForbidden,
	VfsProbeError
};

// Must perform a bounded, synchronous metadata lookup, not blocking disk I/O.
// The descriptor and path are borrowed for the duration of this callback only.
// A PRESENT result must denote a resolvable file owned by that mount generation.
typedef SIRVFSProbeResult ( *sirVFSProbeCallback_t )( const SIRVFSMountDescriptor *pDescriptor, const SIRVFSPath *pPath, void *pContext ) noexcept;

// Resolves highest-priority visible entry while pinning its source generation.
// The caller owns the returned lease and must release it on the same table.
// The table must outlive this resolver and all acquired leases.
class SIRVFSOverlayResolver final
{
public:
	explicit SIRVFSOverlayResolver( SIRVFSMountTable& table ) noexcept;
	~SIRVFSOverlayResolver( void ) noexcept;

	struct SIRResolveRequest
	{
		sirVFSProbeCallback_t pfnProbe;
		void *pContext;
		SIRVFSCandidateList Workspace;
	};

	SIRVFSResult resolveRead( const SIRVFSPath& path, const SIRResolveRequest& rRequest, SIRVFSMountCandidate *pWinner ) noexcept;

protected:
private:
	SIRVFSMountTable& m_Table;
};

#endif // __SIR_VFS_OVERLAY_RESOLVER_H__
