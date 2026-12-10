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

#include <Core/VFS/Files/SIRVFSFileHandleTable.h>

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>

#include <stdlib.h>
#include <string.h>

SIRVFSFileHandleTable::SIRVFSFileHandleTable( SIRVFSMountTable& table ) noexcept
	: m_Table( table ),
	  m_pFiles( nullptr ),
	  m_pBorrows( nullptr ),
	  m_nFileCapacity( 0 ),
	  m_nBorrowCapacity( 0 ),
	  m_nNextToken( 1 ),
	  m_bStopped( true )
{
}

SIRVFSResult SIRVFSFileHandleTable::initialize( SIRSpan<SIRVFSFileSlot> files, SIRSpan<SIRVFSFileBorrowSlot> borrows ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( m_pFiles != nullptr ) {
		return SIRVFSResult::VfsBusy;
	}
	if ( files.empty() || borrows.empty() || files.size() > UINT32_MAX || borrows.size() > UINT32_MAX || !files.data() || !borrows.data() ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	for ( SIRVFSFileSlot& slot : files ) {
		slot = {};
	}
	for ( SIRVFSFileBorrowSlot& slot : borrows ) {
		slot = {};
	}
	m_pFiles = files.data();
	m_pBorrows = borrows.data();
	m_nFileCapacity = static_cast<uint32_t>( files.size() );
	m_nBorrowCapacity = static_cast<uint32_t>( borrows.size() );
	m_bStopped = false;
	return SIRVFSResult::VfsOk;
}

SIRVFSFileHandleTable::~SIRVFSFileHandleTable( void ) noexcept
{
	if ( shutdown() == SIRVFSResult::VfsBusy ) {
		SIR_CHECK( false );
	}
}

bool SIRVFSFileHandleTable::usesMountTable( const SIRVFSMountTable& table ) const noexcept
{
	return &m_Table == &table;
}

uint32_t SIRVFSFileHandleTable::findFreeFile( void ) const noexcept
{
	for ( uint32_t i = 0; i < m_nFileCapacity; ++i ) {
		if ( !m_pFiles[i].bOpen && !m_pFiles[i].bClosing && m_pFiles[i].nGeneration != UINT32_MAX ) {
			return i;
		}
	}
	return m_nFileCapacity;
}

uint32_t SIRVFSFileHandleTable::findFreeBorrow( void ) const noexcept
{
	for ( uint32_t i = 0; i < m_nBorrowCapacity; ++i ) {
		if ( !m_pBorrows[i].bActive ) {
			return i;
		}
	}
	return m_nBorrowCapacity;
}

void SIRVFSFileHandleTable::retireFile( uint32_t nIndex ) noexcept
{
	SIRVFSFileSlot& slot = m_pFiles[nIndex];
	const SIRVFSMountLease lease = slot.mountLease;
	const uint32_t nGeneration = slot.nGeneration;
	slot = {};
	slot.nGeneration = nGeneration;
	static_cast<void>( m_Table.release( lease ) );
}

SIRVFSResult SIRVFSFileHandleTable::openResolved( const SIRVFSPath& path, SIRVFSMountLease sourceLease, SIRVFSFileHandle *pHandle ) noexcept
{
	if ( pHandle == nullptr || !path.isValid() ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( m_bStopped ) {
		return SIRVFSResult::VfsStopped;
	}
	const uint32_t nIndex = findFreeFile();
	if ( nIndex == m_nFileCapacity ) {
		return SIRVFSResult::VfsNoCapacity;
	}
	SIRVFSMountCandidate retained{};
	const SIRVFSResult eRetain = m_Table.retain( sourceLease, &retained );
	if ( eRetain != SIRVFSResult::VfsOk ) {
		return eRetain;
	}
	if ( ( retained.descriptor.nAllowedOps & static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ) ) == 0 ||
		 !retained.descriptor.Name.getView().equals( path.getNamespace() ) ) {
		static_cast<void>( m_Table.release( retained.lease ) );
		return SIRVFSResult::VfsForbidden;
	}
	SIRVFSFileSlot& slot = m_pFiles[nIndex];
	slot.nGeneration++;
	slot.descriptor = retained.descriptor;
	slot.mountLease = retained.lease;
	slot.path = path;
	slot.nBorrows = 0;
	slot.bOpen = true;
	slot.bClosing = false;
	*pHandle = { nIndex + 1, slot.nGeneration };
	return SIRVFSResult::VfsOk;
}

SIRVFSResult SIRVFSFileHandleTable::borrow( SIRVFSFileHandle handle, SIRVFSFileView *pView ) noexcept
{
	if ( pView == nullptr || handle.nSlot == 0 || handle.nSlot > m_nFileCapacity ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( m_bStopped ) {
		return SIRVFSResult::VfsStopped;
	}
	SIRVFSFileSlot& slot = m_pFiles[handle.nSlot - 1];
	if ( !slot.bOpen || slot.nGeneration != handle.nGeneration ) {
		return SIRVFSResult::VfsStaleHandle;
	}
	if ( m_nNextToken == UINT64_MAX ) {
		return SIRVFSResult::VfsNoCapacity;
	}
	const uint32_t nBorrow = findFreeBorrow();
	if ( nBorrow == m_nBorrowCapacity ) {
		return SIRVFSResult::VfsNoCapacity;
	}
	SIRVFSFileBorrowSlot& ticket = m_pBorrows[nBorrow];
	ticket.nToken = m_nNextToken++;
	ticket.nFileSlot = handle.nSlot - 1;
	ticket.bActive = true;
	++slot.nBorrows;
	*pView = { slot.descriptor, slot.path, { handle.nSlot, handle.nGeneration, ticket.nToken }, { slot.mountLease.nSlot, slot.mountLease.nGeneration } };
	return SIRVFSResult::VfsOk;
}

SIRVFSResult SIRVFSFileHandleTable::retainBorrow( SIRVFSFileBorrow borrow, SIRVFSFileView *pView ) noexcept
{
	if ( pView == nullptr ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	if ( borrow.nSlot == 0 || borrow.nSlot > m_nFileCapacity || borrow.nToken == 0 ) {
		return SIRVFSResult::VfsStaleHandle;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( m_bStopped ) {
		return SIRVFSResult::VfsStopped;
	}
	SIRVFSFileSlot& slot = m_pFiles[borrow.nSlot - 1];
	if ( slot.nGeneration != borrow.nGeneration || slot.nBorrows == 0 || ( !slot.bOpen && !slot.bClosing ) ) {
		return SIRVFSResult::VfsStaleHandle;
	}
	bool bFound = false;
	for ( uint32_t i = 0; i < m_nBorrowCapacity; ++i ) {
		const SIRVFSFileBorrowSlot& record = m_pBorrows[i];
		if ( record.bActive && record.nFileSlot == borrow.nSlot - 1 && record.nToken == borrow.nToken ) {
			bFound = true;
			break;
		}
	}
	if ( !bFound ) {
		return SIRVFSResult::VfsStaleHandle;
	}
	if ( m_nNextToken == UINT64_MAX ) {
		return SIRVFSResult::VfsNoCapacity;
	}
	const uint32_t nBorrow = findFreeBorrow();
	if ( nBorrow == m_nBorrowCapacity ) {
		return SIRVFSResult::VfsNoCapacity;
	}
	SIRVFSFileBorrowSlot& retained = m_pBorrows[nBorrow];
	retained.nToken = m_nNextToken++;
	retained.nFileSlot = borrow.nSlot - 1;
	retained.bActive = true;
	++slot.nBorrows;
	*pView = { slot.descriptor, slot.path, { borrow.nSlot, borrow.nGeneration, retained.nToken }, { slot.mountLease.nSlot, slot.mountLease.nGeneration } };
	return SIRVFSResult::VfsOk;
}

SIRVFSResult SIRVFSFileHandleTable::close( SIRVFSFileHandle handle ) noexcept
{
	if ( handle.nSlot == 0 || handle.nSlot > m_nFileCapacity ) {
		return SIRVFSResult::VfsStaleHandle;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	SIRVFSFileSlot& slot = m_pFiles[handle.nSlot - 1];
	if ( !slot.bOpen || slot.nGeneration != handle.nGeneration ) {
		return SIRVFSResult::VfsStaleHandle;
	}
	slot.bOpen = false;
	slot.bClosing = true;
	if ( slot.nBorrows == 0 ) {
		retireFile( handle.nSlot - 1 );
	}
	return SIRVFSResult::VfsOk;
}

SIRVFSResult SIRVFSFileHandleTable::releaseBorrow( SIRVFSFileBorrow borrow ) noexcept
{
	if ( borrow.nSlot == 0 || borrow.nSlot > m_nFileCapacity || borrow.nToken == 0 ) {
		return SIRVFSResult::VfsStaleHandle;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	SIRVFSFileSlot& slot = m_pFiles[borrow.nSlot - 1];
	if ( slot.nGeneration != borrow.nGeneration || slot.nBorrows == 0 ) {
		return SIRVFSResult::VfsStaleHandle;
	}
	for ( uint32_t i = 0; i < m_nBorrowCapacity; ++i ) {
		SIRVFSFileBorrowSlot& ticket = m_pBorrows[i];
		if ( ticket.bActive && ticket.nToken == borrow.nToken && ticket.nFileSlot == borrow.nSlot - 1 ) {
			ticket.bActive = false;
			--slot.nBorrows;
			if ( slot.bClosing && slot.nBorrows == 0 ) {
				retireFile( borrow.nSlot - 1 );
			}
			return SIRVFSResult::VfsOk;
		}
	}
	return SIRVFSResult::VfsStaleHandle;
}

SIRVFSResult SIRVFSFileHandleTable::shutdown( void ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( m_bStopped ) {
		return SIRVFSResult::VfsStopped;
	}
	for ( uint32_t i = 0; i < m_nBorrowCapacity; ++i ) {
		if ( m_pBorrows[i].bActive ) {
			return SIRVFSResult::VfsBusy;
		}
	}
	for ( uint32_t i = 0; i < m_nFileCapacity; ++i ) {
		if ( m_pFiles[i].bOpen || m_pFiles[i].bClosing ) {
			retireFile( i );
		}
	}
	m_bStopped = true;
	return SIRVFSResult::VfsOk;
}
