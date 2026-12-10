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

#ifndef __SIR_DEFERRED_PTR_H__
#define __SIR_DEFERRED_PTR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>

#include <Core/Platform/Shared/Threading/SIRScopedLock.h>
#include <Core/Platform/Shared/Threading/SIRSync.h>

struct SIRDeferredRetirementEntry
{
	void *pObject;
	void *pContext;
	void ( *pDestroy )( void *pContext, void *pObject ) noexcept;
};

// Caller-owned storage; selection is performed under the lock, destruction outside it.
template <typename Entry>
class SIRRetirementQueueStorage
{
public:
	SIRRetirementQueueStorage( Entry *pEntries, uint32_t nCapacity ) noexcept
		: m_pEntries( pEntries ),
		  m_nCapacity( nCapacity )
	{
	}

	~SIRRetirementQueueStorage( void ) noexcept
	{
		SIRScopedLock<SIRMutex> lock( m_Mutex );
		if ( m_nCount != 0 ) {
			SIR_CHECK( false );
		}
	}

	SIRRetirementQueueStorage( const SIRRetirementQueueStorage& ) = delete;
	SIRRetirementQueueStorage& operator=( const SIRRetirementQueueStorage& ) = delete;

	bool enqueue( const Entry& rEntry ) noexcept
	{
		if ( rEntry.pObject == nullptr || rEntry.pDestroy == nullptr ) {
			return false;
		}
		SIRScopedLock<SIRMutex> lock( m_Mutex );
		if ( m_nCount >= m_nCapacity ) {
			return false;
		}
		m_pEntries[m_nCount++] = rEntry;
		return true;
	}

	uint32_t pending( void ) noexcept
	{
		SIRScopedLock<SIRMutex> lock( m_Mutex );
		return m_nCount;
	}

protected:
	template <uint32_t BATCH, typename Selection>
	uint32_t collectSelected( uint32_t nMaximum, const Selection& rSelection ) noexcept
	{
		Entry entries[BATCH] = {};
		uint32_t nCollected = 0;
		while ( nCollected < nMaximum ) {
			uint32_t nSelected;
			{
				SIRScopedLock<SIRMutex> lock( m_Mutex );
				const uint32_t nLimit = nMaximum - nCollected < BATCH ? nMaximum - nCollected : BATCH;
				nSelected = rSelection.select( m_pEntries, m_nCount, entries, nLimit );
			}
			if ( nSelected == 0 ) {
				break;
			}
			for ( uint32_t i = 0; i < nSelected; ++i ) {
				entries[i].pDestroy( entries[i].pContext, entries[i].pObject );
			}
			nCollected += nSelected;
		}
		return nCollected;
	}

private:
	Entry *m_pEntries;
	uint32_t m_nCapacity;
	uint32_t m_nCount = 0;
	SIRMutex m_Mutex;
};

class SIRDeferredRetirementQueue : public SIRRetirementQueueStorage<SIRDeferredRetirementEntry>
{
	struct Selection
	{
		uint32_t select( SIRDeferredRetirementEntry *pEntries, uint32_t& nCount, SIRDeferredRetirementEntry *pBatch, uint32_t nLimit ) const noexcept
		{
			uint32_t nSelected = 0;
			while ( nSelected < nLimit && nCount != 0 ) {
				pBatch[nSelected++] = pEntries[--nCount];
			}
			return nSelected;
		}
	};

public:
	using SIRRetirementQueueStorage::SIRRetirementQueueStorage;

	uint32_t drain( uint32_t nMaximum ) noexcept
	{
		return collectSelected<32>( nMaximum, Selection{} );
	}
};

template <typename T, typename Queue, typename Entry>
class SIRRetiredPointer
{
public:
	SIRRetiredPointer( void ) noexcept = default;

	SIRRetiredPointer( Queue& rQueue, const Entry& rEntry ) noexcept
		: m_Entry( rEntry ),
		  m_pQueue( &rQueue )
	{
	}

	~SIRRetiredPointer( void ) noexcept
	{
		if ( !reset() ) {
			SIR_CHECK( false );
		}
	}

	SIRRetiredPointer( const SIRRetiredPointer& ) = delete;
	SIRRetiredPointer& operator=( const SIRRetiredPointer& ) = delete;

	SIRRetiredPointer( SIRRetiredPointer&& rOther ) noexcept
		: m_Entry( rOther.m_Entry ),
		  m_pQueue( rOther.m_pQueue )
	{
		rOther.m_Entry.pObject = nullptr;
	}

	SIRRetiredPointer& operator=( SIRRetiredPointer&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			if ( !reset() ) {
				SIR_CHECK( false );
			}
			m_Entry = rOther.m_Entry;
			m_pQueue = rOther.m_pQueue;
			rOther.m_Entry.pObject = nullptr;
		}
		return *this;
	}

	T *get( void ) const noexcept
	{
		return static_cast<T *>( m_Entry.pObject );
	}

	bool reset( void ) noexcept
	{
		if ( m_Entry.pObject == nullptr ) {
			return true;
		}
		if ( m_pQueue == nullptr || !m_pQueue->enqueue( m_Entry ) ) {
			return false;
		}
		m_Entry.pObject = nullptr;
		return true;
	}

private:
	Entry m_Entry{};
	Queue *m_pQueue = nullptr;
};

template <typename T>
class SIRDeferredPtr : public SIRRetiredPointer<T, SIRDeferredRetirementQueue, SIRDeferredRetirementEntry>
{
	using Base = SIRRetiredPointer<T, SIRDeferredRetirementQueue, SIRDeferredRetirementEntry>;

public:
	SIRDeferredPtr( void ) noexcept = default;

	SIRDeferredPtr( T *pObject, SIRDeferredRetirementQueue& rQueue, void *pContext, void ( *pDestroy )( void *, void * ) noexcept ) noexcept
		: Base( rQueue, { pObject, pContext, pDestroy } )
	{
	}
};

#endif // __SIR_DEFERRED_PTR_H__
