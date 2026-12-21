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

#ifndef __SIR_VFSMOUNTTABLE_H__
#define __SIR_VFSMOUNTTABLE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Threading/SIRSync.h>
#include <Core/VFS/SIRVFSPath.h>
#include <Core/Strings/SIRFixedString.h>
#include <Core/Base/SIRSpan.h>

enum class SIRVFSResult : uint8_t
{
	VfsOk = 0,
	VfsInvalidArgument,
	VfsForbidden,
	VfsNotFound,
	VfsNoCapacity,
	VfsStaleHandle,
	VfsIoError,
	VfsBusy,
	VfsStopped,
	VfsCommittedNotDurable,
	VfsUnsupported
};

enum class SIRVFSBackendKind : uint8_t
{
	VfsBackendDirectory = 0,
	VfsBackendSirpack,
	VfsBackendMemory,
	VfsBackendGenerated
};

enum class SIRVFSAccess : uint32_t
{
	VfsAccessRead = 1u << 0,
	VfsAccessWrite = 1u << 1,
	VfsAccessEnumerate = 1u << 2
};

struct SIRVFSMountDescriptor
{
	SIRFixedString<SIR_VFS_MAX_NAMESPACE_BYTES> Name{};
	uint64_t nSourceId;
	uint64_t nSourceRevision;
	int32_t iPriority;
	uint32_t nAllowedOps;
	uint32_t nOwnerScope;
	SIRVFSBackendKind eKind;
	bool bTrusted;
};

struct SIRVFSMountHandle
{
	uint32_t nSlot;
	uint32_t nGeneration;
};

struct SIRVFSMountLease
{
	uint32_t nSlot;
	uint32_t nGeneration;
	uint64_t nToken;
};

struct SIRVFSMountCandidate
{
	SIRVFSMountDescriptor descriptor;
	SIRVFSMountLease lease;
};

struct SIRVFSCandidateList
{
	uint64_t nRevision;
	uint32_t nCount;
	SIRSpan<SIRVFSMountCandidate> szCandidates{};
	SIRSpan<uint32_t> Order{};
};

struct SIRVFSMountSlot
{
	SIRVFSMountDescriptor descriptor;
	uint64_t nSequence;
	uint32_t nGeneration;
	uint32_t nPins;
	bool bActive;
	bool bRetired;
};

struct SIRVFSLeaseSlot
{
	uint64_t nToken;
	uint32_t nMountSlot;
	bool bActive;
};

// Metadata-only registry: backend existence probes and physical I/O execute
// outside this lock. Acquired leases pin retired mount generations until release.
class SIRVFSMountTable final
{
public:
	SIRVFSMountTable( void ) noexcept;
	// Caller-owned lease slots must remain alive for the table lifetime.
	SIRVFSResult initialize( SIRSpan<SIRVFSMountSlot> mounts, SIRSpan<SIRVFSLeaseSlot> leases, bool bEditor = false ) noexcept;
	~SIRVFSMountTable( void ) noexcept;

	SIRVFSMountTable( const SIRVFSMountTable& ) = delete;
	SIRVFSMountTable& operator=( const SIRVFSMountTable& ) = delete;

	uint64_t getRevision( void ) const noexcept;

	SIRVFSResult mount( const SIRVFSMountDescriptor& descriptor, SIRVFSMountHandle *pHandle ) noexcept;
	SIRVFSResult unmount( SIRVFSMountHandle handle ) noexcept;
	SIRVFSResult acquireCandidates( const SIRVFSPath& path, uint32_t nOperation, SIRVFSCandidateList *pCandidates ) noexcept;
	SIRVFSResult acquireMount( const SIRVFSPath& path, SIRVFSMountHandle handle, uint32_t nOperation, SIRVFSMountCandidate *pCandidate ) noexcept;
	SIRVFSResult acquireWriteTarget( const SIRVFSPath& path, SIRVFSMountHandle handle, SIRVFSMountCandidate *pCandidate ) noexcept;
	SIRVFSResult retain( SIRVFSMountLease lease, SIRVFSMountCandidate *pCandidate ) noexcept;
	SIRVFSResult release( SIRVFSMountLease lease ) noexcept;

protected:
private:
	uint32_t findFreeLease( void ) const noexcept;
	void retireSlot( uint32_t nIndex ) noexcept;

	mutable SIRMutex m_Mutex;
	SIRVFSMountSlot *m_szMounts;
	SIRVFSLeaseSlot *m_pLeases;
	uint32_t m_nMountCapacity;
	uint32_t m_nLeaseCapacity;
	uint64_t m_nRevision;
	uint64_t m_nSequence;
	uint64_t m_nNextToken;
	bool m_bEditor = false;
};

#endif // __SIR_VFSMOUNTTABLE_H__
