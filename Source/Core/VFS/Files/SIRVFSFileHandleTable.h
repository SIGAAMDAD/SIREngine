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

#ifndef __SIR_VFS_FILE_HANDLE_TABLE_H__
#define __SIR_VFS_FILE_HANDLE_TABLE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/VFS/Mounts/SIRVFSMountTable.h>

#include <Core/Containers/Views/SIRSpan.h>

struct SIRVFSFileHandle
{
	uint32_t nSlot;
	uint32_t nGeneration;
};

struct SIRVFSFileBorrow
{
	uint32_t nSlot;
	uint32_t nGeneration;
	uint64_t nToken;
};

struct SIRVFSFileView
{
	SIRVFSMountDescriptor descriptor;
	SIRVFSPath path;
	SIRVFSFileBorrow borrow;
	SIRVFSMountHandle sourceMount;
};

struct SIRVFSFileSlot
{
	SIRVFSMountDescriptor descriptor;
	SIRVFSMountLease mountLease;
	SIRVFSPath path;
	uint32_t nGeneration;
	uint32_t nBorrows;
	bool bOpen;
	bool bClosing;
};

struct SIRVFSFileBorrowSlot
{
	uint64_t nToken;
	uint32_t nFileSlot;
	bool bActive;
};

// Logical source identity only: native file descriptors and I/O requests belong
// to Core/Platform and Core/IO. Every borrowed view pins the immutable source
// generation even after close or remount, until releaseBorrow acknowledges it.
class SIRVFSFileHandleTable final
{
public:
	explicit SIRVFSFileHandleTable( SIRVFSMountTable& table ) noexcept;
	// Caller-owned, exclusive metadata must outlive this table. Initialize once.
	SIRVFSResult initialize( SIRSpan<SIRVFSFileSlot> files, SIRSpan<SIRVFSFileBorrowSlot> borrows ) noexcept;
	~SIRVFSFileHandleTable( void ) noexcept;

	SIRVFSFileHandleTable( const SIRVFSFileHandleTable& ) = delete;
	SIRVFSFileHandleTable& operator=( const SIRVFSFileHandleTable& ) = delete;

	bool usesMountTable( const SIRVFSMountTable& table ) const noexcept;

	SIRVFSResult openResolved( const SIRVFSPath& path, SIRVFSMountLease sourceLease, SIRVFSFileHandle *pHandle ) noexcept;
	SIRVFSResult borrow( SIRVFSFileHandle handle, SIRVFSFileView *pView ) noexcept;
	SIRVFSResult retainBorrow( SIRVFSFileBorrow borrow, SIRVFSFileView *pView ) noexcept;
	SIRVFSResult releaseBorrow( SIRVFSFileBorrow borrow ) noexcept;
	SIRVFSResult close( SIRVFSFileHandle handle ) noexcept;
	SIRVFSResult shutdown( void ) noexcept;

protected:
private:
	uint32_t findFreeFile( void ) const noexcept;
	uint32_t findFreeBorrow( void ) const noexcept;
	void retireFile( uint32_t nIndex ) noexcept;

	SIRVFSMountTable& m_Table;
	mutable SIRMutex m_Mutex;
	SIRVFSFileSlot *m_pFiles;
	SIRVFSFileBorrowSlot *m_pBorrows;
	uint32_t m_nFileCapacity;
	uint32_t m_nBorrowCapacity;
	uint64_t m_nNextToken;
	bool m_bStopped;
};

#endif // __SIR_VFS_FILE_HANDLE_TABLE_H__
