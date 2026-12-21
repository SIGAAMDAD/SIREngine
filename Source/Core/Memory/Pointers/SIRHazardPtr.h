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

#ifndef __SIR_HAZARDPTR_H__
#define __SIR_HAZARDPTR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Pointers/SIRReaderPointer.h>
#include <Core/Memory/Pointers/SIRWriterRetireList.h>

#include <Core/Base/SIRAssertCore.h>

#include <atomic>
#include <stdint.h>
#include <stdlib.h>

// Fixed-capacity storage is supplied by the caller. Every concurrent reader
// needs a distinct claimed record until its hazard guard is destroyed.
class SIRHazardRecord
{
public:
	constexpr SIRHazardRecord( void ) noexcept
		: m_pProtected( nullptr ),
		  m_nClaimed( 0 )
	{
	}

	SIRHazardRecord( const SIRHazardRecord& ) = delete;
	SIRHazardRecord& operator=( const SIRHazardRecord& ) = delete;

	std::atomic<void *> m_pProtected;
	std::atomic<uint32_t> m_nClaimed;
};

class SIRHazardDomain
{
public:
	constexpr SIRHazardDomain( SIRHazardRecord *pRecords, uint32_t nCapacity ) noexcept
		: m_pRecords( pRecords ),
		  m_nCapacity( pRecords != nullptr ? nCapacity : 0 ),
		  m_nClaimCursor( 0 )
	{
	}

	~SIRHazardDomain( void );

	SIRHazardDomain( const SIRHazardDomain& ) = delete;
	SIRHazardDomain& operator=( const SIRHazardDomain& ) = delete;

	SIRHazardRecord *claim( void ) noexcept;

	bool isProtected( const void *pObject ) const noexcept;

private:
	SIRHazardRecord *m_pRecords;
	uint32_t m_nCapacity;
	std::atomic<uint32_t> m_nClaimCursor;
};

inline SIRHazardDomain::~SIRHazardDomain( void )
{
	for ( uint32_t iRecord = 0; iRecord < m_nCapacity; ++iRecord ) {
		if ( m_pRecords[iRecord].m_nClaimed.load() != 0 ) {
			SIR_CHECK( false && "SIRHazardDomain: invalid lifetime or epoch" );
		}
	}
}

inline SIRHazardRecord *SIRHazardDomain::claim( void ) noexcept
{
	if ( m_nCapacity == 0 ) {
		return nullptr;
	}

	const uint32_t nNext = m_nClaimCursor.fetch_add( 1, std::memory_order_relaxed );
	const uint32_t nMask = m_nCapacity - 1;
	const uint32_t iRecordStart = ( ( m_nCapacity & nMask ) == 0 ) ? ( nNext & nMask ) : ( nNext % m_nCapacity );
	uint32_t iRecord = iRecordStart;
	for ( uint32_t nAttempt = 0; nAttempt < m_nCapacity; ++nAttempt ) {
		uint32_t nVacant = 0;
		if ( m_pRecords[iRecord].m_nClaimed.compare_exchange_strong( nVacant, 1 ) ) {
			return &m_pRecords[iRecord];
		}
		++iRecord;
		if ( iRecord == m_nCapacity ) {
			iRecord = 0;
		}
	}
	return nullptr;
}

inline bool SIRHazardDomain::isProtected( const void *pObject ) const noexcept
{
	if ( pObject == nullptr ) {
		return false;
	}
	for ( uint32_t iRecord = 0; iRecord < m_nCapacity; ++iRecord ) {
		if ( m_pRecords[iRecord].m_pProtected.load() == pObject ) {
			return true;
		}
	}
	return false;
}

template <typename T>
class SIRHazardPtr : public SIRReaderPointer<T, SIRHazardRecord, SIRHazardPtr<T>>
{
public:
	constexpr SIRHazardPtr( void ) noexcept
	{
	}

	bool protect( SIRHazardDomain& rDomain, const std::atomic<T *>& rSource ) noexcept;

	bool try_protect( SIRHazardDomain& rDomain, const std::atomic<T *>& rSource ) noexcept
	{
		return protect( rDomain, rSource );
	}

	void protect_checked( SIRHazardDomain& rDomain, const std::atomic<T *>& rSource )
	{
		SIR_CHECK( try_protect( rDomain, rSource ) && "SIRHazardPtr: no reader record available" );
	}

private:
	friend SIRReaderPointer<T, SIRHazardRecord, SIRHazardPtr<T>>;

	static void releaseRecord( SIRHazardRecord *pRecord ) noexcept
	{
		pRecord->m_pProtected.store( nullptr );
		pRecord->m_nClaimed.store( 0 );
	}
};

template <typename T>
inline bool SIRHazardPtr<T>::protect( SIRHazardDomain& rDomain, const std::atomic<T *>& rSource ) noexcept
{
	this->reset();
	SIRHazardRecord *pRecord = rDomain.claim();
	if ( pRecord == nullptr ) {
		return false;
	}
	T *pObject = nullptr;
	do {
		pObject = rSource.load();
		pRecord->m_pProtected.store( pObject );
	} while ( pObject != rSource.load() );
	this->m_pRecord = pRecord;
	this->m_pObject = pObject;
	return true;
}

struct SIRHazardRetiredEntry
{
	void *pObject;
	void *pContext;
	void ( *pDestroy )( void *pContext, void *pObject ) noexcept;
};

// Single-writer retirement list. Reclamation checks every hazard record;
// the caller controls when retired objects are submitted for reclamation.
class SIRHazardRetireList : public SIRWriterRetireList<SIRHazardRetiredEntry, SIRHazardDomain, SIRHazardRetireList>
{
public:
	constexpr SIRHazardRetireList( SIRHazardDomain& rDomain, SIRHazardRetiredEntry *pEntries, uint32_t nCapacity ) noexcept
		: SIRWriterRetireList<SIRHazardRetiredEntry, SIRHazardDomain, SIRHazardRetireList>( rDomain, pEntries, nCapacity )
	{
	}

private:
	friend SIRWriterRetireList<SIRHazardRetiredEntry, SIRHazardDomain, SIRHazardRetireList>;

	static constexpr bool validEntry( const SIRHazardRetiredEntry& rEntry ) noexcept
	{
		return rEntry.pObject != nullptr;
	}

	static bool eligible( SIRHazardDomain& rDomain, const SIRHazardRetiredEntry& rEntry ) noexcept
	{
		return !rDomain.isProtected( rEntry.pObject );
	}

	static constexpr void *object( const SIRHazardRetiredEntry& rEntry ) noexcept
	{
		return rEntry.pObject;
	}
};

#endif // __SIR_HAZARDPTR_H__
