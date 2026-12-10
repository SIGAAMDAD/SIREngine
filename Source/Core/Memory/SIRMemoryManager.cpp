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

#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Algorithms/SIRArithmeticOps.h>
#include <Core/Memory/SIRMemoryColdPageStager.h>
#include <Core/Memory/SIRMemorySegment.h>

#include <Core/Platform/Shared/Memory/SIRVirtualMemory.h>

#include <cstring>
#include <mutex>
#include <new>

SIRMemoryManager *SIRMemoryManager::getExclusiveSegmentManager( SIRMemorySegment *const *ppSegments, uint32_t nCount ) noexcept
{
	if ( ppSegments == nullptr || nCount == 0 || ppSegments[0] == nullptr ) {
		return nullptr;
	}
	SIRMemoryManager *pManager = ppSegments[0]->getManager();
	if ( pManager == nullptr ) {
		return nullptr;
	}
	for ( uint32_t i = 0; i < nCount; ++i ) {
		if ( ppSegments[i] == nullptr || ppSegments[i]->getManager() != pManager ) {
			return nullptr;
		}
		for ( uint32_t j = 0; j < i; ++j ) {
			if ( ppSegments[i] == ppSegments[j] ) {
				return nullptr;
			}
		}
	}
	return pManager;
}

SIRMemoryManager::SIRMemoryManager( void )
	: m_pBase( nullptr ),
	  m_pSegments( nullptr ),
	  m_nPageSize( 0 ),
	  m_nPageShift( 0 ),
	  m_nReservedBytes( 0 ),
	  m_nCommitBudgetBytes( 0 ),
	  m_nMaximumCommitBudgetBytes( 0 ),
	  m_nCommitDeniedCount( 0 ),
	  m_nCommitCallCount( 0 ),
	  m_nDecommitCallCount( 0 ),
	  m_nDecommittedBytes( 0 ),
	  m_nPendingDecommitBytes( 0 ),
	  m_nRetainedReuseBytes( 0 ),
	  m_nFailedCommitCalls( 0 ),
	  m_nFailedDecommitCalls( 0 ),
	  m_nNoopCommitRequests( 0 ),
	  m_nNoopDecommitRequests( 0 ),
	  m_nNoopCommitBytes( 0 ),
	  m_nNoopDecommitBytes( 0 ),
	  m_nTraceDroppedCount( 0 ),
	  m_nTraceSequence( 0 ),
	  m_pTrace( nullptr ),
	  m_nTraceCapacity( 0 ),
	  m_nTraceCount( 0 ),
	  m_nDomainCommittedBytes{},
	  m_nDomainMetadataCommittedBytes{},
	  m_nDomainPeakCommittedBytes{},
	  m_nDomainCommitLimits{},
	  m_nCommittedBytes( 0 ),
	  m_nPeakCommittedBytes( 0 ),
	  m_nMetadataBytes( 0 ),
	  m_nMetadataCommittedBytes( 0 ),
	  m_nMetadataOffset( 0 ),
	  m_nRecyclableFloor( 0 ),
	  m_nRecyclableCommittedBytes( 0 ),
	  m_nRecyclableUsedBytes( 0 ),
	  m_pRecyclableStates( nullptr ),
	  m_nSegmentCursor( 0 ),
	  m_nMaxSegments( 0 ),
	  m_nSegmentCount( 0 )
{
}

SIRMemoryManager::SIRMemoryManager( const SIRMemoryConfig& config )
	: SIRMemoryManager()
{
	init( config );
}

SIRMemoryManager::SIRMemoryManager( const SIRMemoryConfig& config, const SIRMemoryBudgetProfile& budget )
	: SIRMemoryManager()
{
	initBudgeted( config, budget );
}

bool SIRMemoryManager::isInitialized( void ) const
{
	std::lock_guard<SIRMutex> lock( m_Mutex );
	return m_pBase != nullptr;
}

SIRMemoryManager::~SIRMemoryManager( void )
{
	shutdown();
}

bool SIRMemoryManager::init( const SIRMemoryConfig& config )
{
	const SIRMemoryBudgetProfile budget = { config.nCommitBudgetBytes, config.nCommitBudgetBytes };
	return initBudgeted( config, budget );
}

bool SIRMemoryManager::initBudgeted( const SIRMemoryConfig& config, const SIRMemoryBudgetProfile& budget )
{
	std::lock_guard<SIRMutex> lock( m_Mutex );
	if ( m_pBase != nullptr || config.nMaxSegments == 0 ) {
		return false;
	}

	const uint64_t nPageSize = SIRVirtualMemory::getPageSize();
	if ( !SIRArithmeticOps::isPowerOfTwo( nPageSize ) ) {
		return false;
	}

	uint64_t nReserve = 0;
	uint64_t nMetadata = 0;
	if ( !SIRArithmeticOps::alignAddress( config.nReserveBytes, nPageSize, &nReserve ) ||
		 !SIRArithmeticOps::alignAddress( config.nMetadataBytes, nPageSize, &nMetadata ) ) {
		return false;
	}
	if ( nMetadata == 0 || nReserve <= nMetadata || budget.nInitialCommitBudgetBytes == 0 ||
		 budget.nInitialCommitBudgetBytes > budget.nMaximumCommitBudgetBytes || budget.nMaximumCommitBudgetBytes > nReserve ||
		 ( budget.nInitialCommitBudgetBytes != budget.nMaximumCommitBudgetBytes &&
			 ( ( budget.nInitialCommitBudgetBytes % nPageSize ) != 0 || ( budget.nMaximumCommitBudgetBytes % nPageSize ) != 0 ) ) ||
		 static_cast<uint64_t>( config.nMaxSegments ) > ( nMetadata / sizeof( SIRMemorySegment ) ) ) {
		return false;
	}

	uint8_t *pBase = static_cast<uint8_t *>( SIRVirtualMemory::reserve( nReserve ) );
	if ( pBase == nullptr ) {
		return false;
	}

	// Metadata is reserved with the rest of the address space, but individual
	// pages are only committed when allocateMetadataLocked() reaches them.
	m_pBase = pBase;
	m_nPageSize = nPageSize;
	m_nPageShift = 0;
	for ( uint64_t nSize = nPageSize; nSize > 1; nSize >>= 1 ) {
		++m_nPageShift;
	}
	m_nReservedBytes = nReserve;
	m_nCommitBudgetBytes = budget.nInitialCommitBudgetBytes;
	m_nCommitCredits = 0;
	m_nMaximumCommitBudgetBytes = budget.nMaximumCommitBudgetBytes;
	m_nCommitDeniedCount = 0;
	m_nCommitCallCount = 0;
	m_nDecommitCallCount = 0;
	m_nDecommittedBytes = 0;
	m_nPendingDecommitBytes = 0;
	m_nRetainedReuseBytes = 0;
	m_nFailedCommitCalls = 0;
	m_nFailedDecommitCalls = 0;
	m_nNoopCommitRequests = 0;
	m_nNoopDecommitRequests = 0;
	m_nNoopCommitBytes = 0;
	m_nNoopDecommitBytes = 0;
	m_nTraceDroppedCount = 0;
	m_nTraceSequence = 0;
	m_pTrace = nullptr;
	m_nTraceCapacity = 0;
	m_nTraceCount = 0;
	m_nMetadataBytes = nMetadata;
	m_nMetadataCommittedBytes = 0;
	m_nMetadataOffset = 0;
	m_nRecyclableFloor = nMetadata;
	m_nRecyclableCommittedBytes = 0;
	m_nRecyclableUsedBytes = 0;
	m_pRecyclableStates = nullptr;
	m_nSegmentCursor = nMetadata;
	m_nCommittedBytes = 0;
	m_nPeakCommittedBytes = 0;
	for ( uint32_t i = 0; i < static_cast<uint32_t>( SIRMemoryDomain::MemoryDomainCount ); ++i ) {
		m_nDomainCommittedBytes[i] = 0;
		m_nDomainMetadataCommittedBytes[i] = 0;
		m_nDomainPeakCommittedBytes[i] = 0;
		m_nDomainCommitLimits[i] = 0; // Unrestricted until explicitly configured.
		m_nDomainCommitCredits[i] = 0;
	}
	m_nMaxSegments = config.nMaxSegments;
	m_nSegmentCount = 0;

	const uint64_t nDescriptorBytes = static_cast<uint64_t>( config.nMaxSegments ) * sizeof( SIRMemorySegment );
	m_pSegments =
		( static_cast<SIRMemorySegment *>( allocateMetadataLocked( nDescriptorBytes, alignof( SIRMemorySegment ), SIRMemoryDomain::MemoryDomainCore ) ) );
	m_pRecyclableStates = static_cast<uint8_t *>( allocateMetadataLocked( nMetadata / nPageSize, alignof( uint8_t ), SIRMemoryDomain::MemoryDomainCore ) );

	if ( m_pSegments == nullptr || m_pRecyclableStates == nullptr ) {
		SIRVirtualMemory::release( m_pBase, m_nReservedBytes );
		m_pBase = nullptr;
		m_pSegments = nullptr;
		m_nSegmentCount = 0;
		for ( uint32_t iDomain = 0; iDomain < static_cast<uint32_t>( SIRMemoryDomain::MemoryDomainCount ); ++iDomain ) {
			m_nDomainCommittedBytes[iDomain] = 0;
			m_nDomainMetadataCommittedBytes[iDomain] = 0;
			m_nDomainPeakCommittedBytes[iDomain] = 0;
			m_nDomainCommitLimits[iDomain] = 0;
			m_nDomainCommitCredits[iDomain] = 0;
		}
		m_nReservedBytes = 0;
		m_nCommittedBytes = 0;
		m_nPeakCommittedBytes = 0;
		m_nSegmentCursor = 0;
		m_nMetadataOffset = 0;
		m_nRecyclableFloor = 0;
		m_nRecyclableCommittedBytes = 0;
		m_nRecyclableUsedBytes = 0;
		m_pRecyclableStates = nullptr;
		m_nMetadataBytes = 0;
		m_nMetadataCommittedBytes = 0;
		m_nCommitBudgetBytes = 0;
		m_nCommitCredits = 0;
		m_nMaximumCommitBudgetBytes = 0;
		m_nPageSize = 0;
		m_nPageShift = 0;
		m_nMaxSegments = 0;
		return false;
	}

	for ( uint32_t i = 0; i < m_nMaxSegments; ++i ) {
		new ( m_pSegments + i ) SIRMemorySegment();
	}
	return true;
}

void SIRMemoryManager::shutdown( void )
{
	std::lock_guard<SIRMutex> lock( m_Mutex );
	m_bShuttingDown = true;
	while ( m_nInFlightCommits != 0 ) {
		m_CommitComplete.wait( m_Mutex );
	}
	if ( m_pBase != nullptr ) {
		SIRVirtualMemory::release( m_pBase, m_nReservedBytes );
	}

	m_pBase = nullptr;
	m_pSegments = nullptr;
	m_nPageSize = 0;
	m_nPageShift = 0;
	m_nReservedBytes = 0;
	m_nCommitBudgetBytes = 0;
	m_nCommitCredits = 0;
	m_nMaximumCommitBudgetBytes = 0;
	m_nCommitDeniedCount = 0;
	m_nCommitCallCount = 0;
	m_nDecommitCallCount = 0;
	m_nDecommittedBytes = 0;
	m_nPendingDecommitBytes = 0;
	m_nRetainedReuseBytes = 0;
	m_nFailedCommitCalls = 0;
	m_nFailedDecommitCalls = 0;
	m_nNoopCommitRequests = 0;
	m_nNoopDecommitRequests = 0;
	m_nNoopCommitBytes = 0;
	m_nNoopDecommitBytes = 0;
	m_nTraceDroppedCount = 0;
	m_nTraceSequence = 0;
	m_pTrace = nullptr;
	m_nTraceCapacity = 0;
	m_nTraceCount = 0;
	m_nCommittedBytes = 0;
	m_nPeakCommittedBytes = 0;
	for ( uint32_t i = 0; i < static_cast<uint32_t>( SIRMemoryDomain::MemoryDomainCount ); ++i ) {
		m_nDomainCommittedBytes[i] = 0;
		m_nDomainMetadataCommittedBytes[i] = 0;
		m_nDomainPeakCommittedBytes[i] = 0;
		m_nDomainCommitLimits[i] = 0;
		m_nDomainCommitCredits[i] = 0;
	}
	m_nMetadataBytes = 0;
	m_nMetadataCommittedBytes = 0;
	m_nMetadataOffset = 0;
	m_nRecyclableFloor = 0;
	m_nRecyclableCommittedBytes = 0;
	m_nRecyclableUsedBytes = 0;
	m_pRecyclableStates = nullptr;
	m_nSegmentCursor = 0;
	m_nMaxSegments = 0;
	m_nSegmentCount = 0;
	m_bShuttingDown = false;
}

SIRMemorySegment *SIRMemoryManager::createSegment( SIRStringView name, uint64_t nBytes, uint64_t nCommitLimitBytes, SIRMemoryDomain eDomain )
{
	return createSegment( SIRMemorySegmentConfig{ name, nBytes, nCommitLimitBytes, eDomain } );
}

SIRMemorySegment *SIRMemoryManager::createSegment( const SIRMemorySegmentConfig& config )
{
	std::lock_guard<SIRMutex> lock( m_Mutex );
	SIRStringView name = config.name;
	const uint64_t nBytes = config.nBytes;
	const uint64_t nCommitLimitBytes = config.nCommitLimitBytes;
	const SIRMemoryDomain eDomain = config.eDomain;
	if ( m_pBase == nullptr || name.getData() == nullptr || static_cast<uint32_t>( eDomain ) >= static_cast<uint32_t>( SIRMemoryDomain::MemoryDomainCount ) ||
		 m_nSegmentCount == m_nMaxSegments ) {
		return nullptr;
	}

	uint64_t nCapacity = 0;
	if ( !SIRArithmeticOps::alignAddress( nBytes, m_nPageSize, &nCapacity ) ) {
		return nullptr;
	}
	uint64_t nAlignment = config.nPlacementAlignment == 0 ? m_nPageSize : config.nPlacementAlignment;
	if ( !SIRArithmeticOps::isPowerOfTwo( nAlignment ) || nAlignment < m_nPageSize ) {
		return nullptr;
	}
	if ( config.nPreferredPageBytes != 0 ) {
		if ( !SIRArithmeticOps::isPowerOfTwo( config.nPreferredPageBytes ) || config.nPreferredPageBytes < m_nPageSize ) {
			return nullptr;
		}
		if ( config.nPreferredPageBytes > nAlignment ) {
			nAlignment = config.nPreferredPageBytes;
		}
	}
	uint64_t nAddress = 0;
	if ( !SIRArithmeticOps::alignAddress( reinterpret_cast<uintptr_t>( m_pBase ) + m_nSegmentCursor, nAlignment, &nAddress ) ) {
		return nullptr;
	}
	const uint64_t nStart = nAddress - reinterpret_cast<uintptr_t>( m_pBase );
	if ( nCapacity == 0 || nStart > m_nReservedBytes || nCapacity > m_nReservedBytes - nStart ) {
		return nullptr;
	}

	uint64_t nLimit = nCapacity;
	if ( nCommitLimitBytes != 0 ) {
		if ( !SIRArithmeticOps::alignAddress( nCommitLimitBytes, m_nPageSize, &nLimit ) ) {
			return nullptr;
		}
		if ( nLimit > nCapacity ) {
			return nullptr;
		}
	}

	const uint64_t nPages = nCapacity / m_nPageSize;
	const uint64_t nWords = ( nPages / 64 ) + ( ( nPages % 64 ) != 0 ? 1 : 0 );
	if ( nWords > UINT64_MAX / ( 2 * sizeof( uint64_t ) ) ) {
		return nullptr;
	}

	// Both bitmaps are allocated atomically from the metadata bump allocator.
	// A second allocation failure must not strand the first bitmap's storage.
	uint64_t *pBits = static_cast<uint64_t *>( allocateMetadataLocked( nWords * 2 * sizeof( uint64_t ), alignof( uint64_t ), eDomain ) );
	if ( pBits == nullptr ) {
		return nullptr;
	}
	uint64_t *pPendingBits = pBits + nWords;

	SIRMemorySegment *pSegment = m_pSegments + m_nSegmentCount;
	pSegment->m_pManager = this;
	pSegment->m_pBase = m_pBase + nStart;
	pSegment->m_pCommittedBits = pBits;
	pSegment->m_pPendingDecommitBits = pPendingBits;
	pSegment->m_nRetirementOwnerId = 0;
	pSegment->m_nRetirementOwnerGeneration = 0;
	pSegment->m_nReservedBytes = nCapacity;
	pSegment->m_nCommittedBytes = 0;
	pSegment->m_nCommitLimitBytes = nLimit;
	pSegment->m_nPageCount = nPages;
	pSegment->m_nPreferredPageBytes = config.nPreferredPageBytes;
	pSegment->m_nCommitCredit = 0;
	pSegment->m_bHugePageAdvice = config.nPreferredPageBytes > m_nPageSize && SIRVirtualMemory::adviseHugePages( pSegment->m_pBase, nCapacity );
	pSegment->m_eDomain = eDomain;
	const SIRStringView truncated = name.substr( 0, pSegment->m_Name.getCapacity() );
	static_cast<void>( pSegment->m_Name.tryAssign( truncated.substr( 0, SIRStringOps::findByte( truncated, '\0' ) ) ) );

	m_nSegmentCursor = nStart + nCapacity;
	++m_nSegmentCount;
	return pSegment;
}

bool SIRMemoryManager::setDomainCommitLimit( SIRMemoryDomain eDomain, uint64_t nLimitBytes )
{
	std::lock_guard<SIRMutex> lock( m_Mutex );
	if ( m_pBase == nullptr || static_cast<uint32_t>( eDomain ) >= static_cast<uint32_t>( SIRMemoryDomain::MemoryDomainCount ) || nLimitBytes == 0 ||
		 ( nLimitBytes % m_nPageSize ) != 0 ) {
		return false;
	}
	const uint64_t nUsed = m_nDomainCommittedBytes[static_cast<size_t>( eDomain )] + m_nDomainMetadataCommittedBytes[static_cast<size_t>( eDomain )];
	if ( nLimitBytes < nUsed + m_nDomainCommitCredits[static_cast<size_t>( eDomain )] ) {
		return false;
	}
	m_nDomainCommitLimits[static_cast<size_t>( eDomain )] = nLimitBytes;
	if ( nUsed > m_nDomainPeakCommittedBytes[static_cast<size_t>( eDomain )] ) {
		m_nDomainPeakCommittedBytes[static_cast<size_t>( eDomain )] = nUsed;
	}
	return true;
}

SIRMemoryDomainStats SIRMemoryManager::getDomainStats( SIRMemoryDomain eDomain ) const
{
	std::lock_guard<SIRMutex> lock( m_Mutex );
	if ( static_cast<uint32_t>( eDomain ) >= static_cast<uint32_t>( SIRMemoryDomain::MemoryDomainCount ) || m_pBase == nullptr ) {
		return {};
	}
	return { m_nDomainCommittedBytes[static_cast<size_t>( eDomain )] + m_nDomainMetadataCommittedBytes[static_cast<size_t>( eDomain )],
		m_nDomainPeakCommittedBytes[static_cast<size_t>( eDomain )],
		m_nDomainCommitLimits[static_cast<size_t>( eDomain )],
		m_nDomainCommitCredits[static_cast<size_t>( eDomain )] };
}

void *SIRMemoryManager::allocateMetadata( uint64_t nBytes, uint64_t nAlignment, SIRMemoryDomain eDomain )
{
	std::lock_guard<SIRMutex> lock( m_Mutex );
	return allocateMetadataLocked( nBytes, nAlignment, eDomain );
}

void *SIRMemoryManager::allocateRecyclableMetadataPage( SIRMemoryDomain eDomain )
{
	std::lock_guard<SIRMutex> lock( m_Mutex );
	if ( m_pBase == nullptr || m_pRecyclableStates == nullptr ||
		 static_cast<uint32_t>( eDomain ) >= static_cast<uint32_t>( SIRMemoryDomain::MemoryDomainCount ) ) {
		return nullptr;
	}
	const uint64_t nPageCount = m_nMetadataBytes / m_nPageSize;
	uint64_t nIndex = nPageCount;
	for ( uint64_t i = nPageCount; i > m_nRecyclableFloor / m_nPageSize; --i ) {
		if ( m_pRecyclableStates[i - 1] == 1 ) {
			nIndex = i - 1;
			break;
		}
	}
	const bool bNewPage = nIndex == nPageCount;
	if ( bNewPage ) {
		if ( m_nRecyclableFloor < m_nPageSize || m_nRecyclableFloor - m_nPageSize < m_nMetadataOffset ) {
			return nullptr;
		}
		nIndex = ( m_nRecyclableFloor / m_nPageSize ) - 1;
		m_nRecyclableFloor -= m_nPageSize;
	}
	const uint64_t nDomainUsed = m_nDomainCommittedBytes[static_cast<size_t>( eDomain )] + m_nDomainMetadataCommittedBytes[static_cast<size_t>( eDomain )];
	if ( m_nPageSize > m_nCommitBudgetBytes - m_nCommittedBytes - m_nCommitCredits ||
		 ( m_nDomainCommitLimits[static_cast<size_t>( eDomain )] != 0 &&
			 m_nPageSize > m_nDomainCommitLimits[static_cast<size_t>( eDomain )] - nDomainUsed - m_nDomainCommitCredits[static_cast<size_t>( eDomain )] ) ) {
		++m_nCommitDeniedCount;
		recordTraceLocked( static_cast<uint32_t>( SIRMemoryTraceType::MemoryTraceDenied ), m_nPageSize, std::numeric_limits<uint32_t>::max() );
		if ( bNewPage ) {
			m_nRecyclableFloor += m_nPageSize;
		} else {
			m_pRecyclableStates[nIndex] = 1;
		}
		return nullptr;
	}
	void *pPage = m_pBase + nIndex * m_nPageSize;
	if ( !SIRVirtualMemory::commit( pPage, m_nPageSize ) ) {
		if ( bNewPage ) {
			m_nRecyclableFloor += m_nPageSize;
		} else {
			m_pRecyclableStates[nIndex] = 1;
		}
		return nullptr;
	}
	std::memset( pPage, 0, static_cast<size_t>( m_nPageSize ) );
	m_pRecyclableStates[nIndex] = static_cast<uint8_t>( 2 + static_cast<uint32_t>( eDomain ) );
	m_nRecyclableCommittedBytes += m_nPageSize;
	m_nRecyclableUsedBytes += m_nPageSize;
	m_nDomainMetadataCommittedBytes[static_cast<size_t>( eDomain )] += m_nPageSize;
	m_nCommittedBytes += m_nPageSize;
	if ( m_nCommittedBytes > m_nPeakCommittedBytes ) {
		m_nPeakCommittedBytes = m_nCommittedBytes;
	}
	const uint64_t nDomainPeak = m_nDomainCommittedBytes[static_cast<size_t>( eDomain )] + m_nDomainMetadataCommittedBytes[static_cast<size_t>( eDomain )];
	if ( nDomainPeak > m_nDomainPeakCommittedBytes[static_cast<size_t>( eDomain )] ) {
		m_nDomainPeakCommittedBytes[static_cast<size_t>( eDomain )] = nDomainPeak;
	}
	++m_nCommitCallCount;
	recordTraceLocked( static_cast<uint32_t>( SIRMemoryTraceType::MemoryTraceMetadata ), m_nPageSize, std::numeric_limits<uint32_t>::max() );
	return pPage;
}

bool SIRMemoryManager::releaseRecyclableMetadataPage( void *pPage, SIRMemoryDomain eDomain )
{
	std::lock_guard<SIRMutex> lock( m_Mutex );
	if ( m_pBase == nullptr || pPage == nullptr || static_cast<uint32_t>( eDomain ) >= static_cast<uint32_t>( SIRMemoryDomain::MemoryDomainCount ) ) {
		return false;
	}
	const uintptr_t nAddress = reinterpret_cast<uintptr_t>( pPage );
	const uintptr_t nBase = reinterpret_cast<uintptr_t>( m_pBase );
	if ( nAddress < nBase || nAddress - nBase < m_nRecyclableFloor || nAddress - nBase >= m_nMetadataBytes || ( nAddress - nBase ) % m_nPageSize != 0 ) {
		return false;
	}
	const uint64_t nIndex = ( nAddress - nBase ) / m_nPageSize;
	if ( m_pRecyclableStates[nIndex] != 2 + static_cast<uint32_t>( eDomain ) || !SIRVirtualMemory::decommit( pPage, m_nPageSize ) ) {
		return false;
	}
	m_pRecyclableStates[nIndex] = 1;
	m_nRecyclableUsedBytes -= m_nPageSize;
	m_nRecyclableCommittedBytes -= m_nPageSize;
	m_nDomainMetadataCommittedBytes[static_cast<size_t>( eDomain )] -= m_nPageSize;
	m_nCommittedBytes -= m_nPageSize;
	m_nDecommittedBytes += m_nPageSize;
	++m_nDecommitCallCount;
	recordTraceLocked( static_cast<uint32_t>( SIRMemoryTraceType::MemoryTraceDecommit ), m_nPageSize, UINT32_MAX );
	return true;
}

void *SIRMemoryManager::allocateMetadataLocked( uint64_t nBytes, uint64_t nAlignment, SIRMemoryDomain eDomain )
{
	if ( m_pBase == nullptr || nBytes == 0 || static_cast<uint32_t>( eDomain ) >= static_cast<uint32_t>( SIRMemoryDomain::MemoryDomainCount ) ||
		 !SIRArithmeticOps::isPowerOfTwo( nAlignment ) ) {
		return nullptr;
	}

	const uintptr_t nCurrent = reinterpret_cast<uintptr_t>( m_pBase ) + m_nMetadataOffset;
	uint64_t nAlignedAddress = 0;
	if ( !SIRArithmeticOps::alignAddress( nCurrent, nAlignment, &nAlignedAddress ) ) {
		return nullptr;
	}
	if ( nAlignedAddress < reinterpret_cast<uintptr_t>( m_pBase ) ) {
		return nullptr;
	}

	const uint64_t nAlignedOffset = nAlignedAddress - reinterpret_cast<uintptr_t>( m_pBase );
	if ( nAlignedOffset > m_nRecyclableFloor || nBytes > m_nRecyclableFloor - nAlignedOffset ) {
		return nullptr;
	}

	const uint64_t nEndOffset = nAlignedOffset + nBytes;
	uint64_t nNewCommittedBytes = 0;
	if ( !SIRArithmeticOps::alignAddress( nEndOffset, m_nPageSize, &nNewCommittedBytes ) ) {
		return nullptr;
	}

	if ( nNewCommittedBytes > m_nMetadataCommittedBytes ) {
		const uint64_t nAdditionalBytes = nNewCommittedBytes - m_nMetadataCommittedBytes;
		if ( nAdditionalBytes > m_nCommitBudgetBytes - m_nCommittedBytes - m_nCommitCredits ||
			 ( m_nDomainCommitLimits[static_cast<size_t>( eDomain )] != 0 &&
				 nAdditionalBytes >
					 m_nDomainCommitLimits[static_cast<size_t>( eDomain )] -
						 ( m_nDomainCommittedBytes[static_cast<size_t>( eDomain )] + m_nDomainMetadataCommittedBytes[static_cast<size_t>( eDomain )] +
							 m_nDomainCommitCredits[static_cast<size_t>( eDomain )] ) ) ) {
			++m_nCommitDeniedCount;
			recordTraceLocked( static_cast<uint32_t>( SIRMemoryTraceType::MemoryTraceDenied ), nAdditionalBytes, std::numeric_limits<uint32_t>::max() );
			return nullptr;
		}
		if ( !SIRVirtualMemory::commit( m_pBase + m_nMetadataCommittedBytes, nAdditionalBytes ) ) {
			return nullptr;
		}
		++m_nCommitCallCount;
		m_nMetadataCommittedBytes = nNewCommittedBytes;
		m_nDomainMetadataCommittedBytes[static_cast<size_t>( eDomain )] += nAdditionalBytes;
		const uint64_t nUsed = m_nDomainMetadataCommittedBytes[static_cast<size_t>( eDomain )] + m_nDomainCommittedBytes[static_cast<size_t>( eDomain )];
		if ( nUsed > m_nDomainPeakCommittedBytes[static_cast<size_t>( eDomain )] ) {
			m_nDomainPeakCommittedBytes[static_cast<size_t>( eDomain )] = nUsed;
		}
		m_nCommittedBytes += nAdditionalBytes;
		if ( m_nCommittedBytes > m_nPeakCommittedBytes ) {
			m_nPeakCommittedBytes = m_nCommittedBytes;
		}
	}

	m_nMetadataOffset = nEndOffset;
	recordTraceLocked( static_cast<uint32_t>( SIRMemoryTraceType::MemoryTraceMetadata ), nBytes, std::numeric_limits<uint32_t>::max() );
	void *pMemory = m_pBase + nAlignedOffset;
	std::memset( pMemory, 0, static_cast<size_t>( nBytes ) );
	return pMemory;
}

uint64_t SIRMemoryManager::countCommittedPages( const SIRMemorySegment *pSegment, uint64_t nFirstPage, uint64_t nPageCount ) const
{
	return SIRMemorySegment::countPageBits( pSegment->m_pCommittedBits, nFirstPage, nPageCount );
}

static void sirWritePageBits( uint64_t *pWord, uint64_t nMask, bool bCommitted )
{
	if ( bCommitted ) {
		*pWord |= nMask;
	} else {
		*pWord &= ~nMask;
	}
}

static void sirMarkPageBits( uint64_t *pBits, uint64_t nFirstPage, uint64_t nPageCount, bool bCommitted )
{
	if ( nPageCount == 0 ) {
		return;
	}

	const uint64_t nFirstWord = nFirstPage >> 6;
	const uint64_t nEndPage = nFirstPage + nPageCount;
	const uint64_t nLastWord = ( nEndPage - 1 ) >> 6;
	const uint64_t nFirstMask = ~0ull << ( nFirstPage & 63 );
	const uint64_t nLastMask = UINT64_MAX >> ( ( 0ull - nEndPage ) & 63 );

	if ( nFirstWord == nLastWord ) {
		sirWritePageBits( &pBits[nFirstWord], nFirstMask & nLastMask, bCommitted );
		return;
	}

	sirWritePageBits( &pBits[nFirstWord], nFirstMask, bCommitted );
	for ( uint64_t i = nFirstWord + 1; i < nLastWord; ++i ) {
		pBits[i] = bCommitted ? ~0ull : 0ull;
	}
	sirWritePageBits( &pBits[nLastWord], nLastMask, bCommitted );
}

void SIRMemoryManager::markCommittedPages( SIRMemorySegment *pSegment, uint64_t nFirstPage, uint64_t nPageCount, bool bCommitted )
{
	sirMarkPageBits( pSegment->m_pCommittedBits, nFirstPage, nPageCount, bCommitted );
}

bool SIRMemoryManager::commit( SIRMemorySegment *pSegment, uint64_t nOffset, uint64_t nBytes )
{
	std::lock_guard<SIRMutex> lock( m_Mutex );
	return commitLocked( pSegment, nOffset, nBytes );
}

bool SIRMemoryManager::commitLocked( SIRMemorySegment *pSegment, uint64_t nOffset, uint64_t nBytes )
{
	if ( m_pBase == nullptr || pSegment == nullptr || m_bShuttingDown || pSegment->m_bCommitInFlight || nBytes == 0 ||
		 ( ( nOffset | nBytes ) & ( m_nPageSize - 1 ) ) != 0 || nOffset > pSegment->m_nReservedBytes || nBytes > pSegment->m_nReservedBytes - nOffset ) {
		return false;
	}

	const uint64_t nFirst = nOffset >> m_nPageShift;
	const uint64_t nPages = nBytes >> m_nPageShift;
	const uint64_t nPreviouslyCommitted = countCommittedPages( pSegment, nFirst, nPages );
	const uint64_t nAdditionalBytes = ( nPages - nPreviouslyCommitted ) * m_nPageSize;
	if ( nAdditionalBytes == 0 ) {
		clearPendingPages( pSegment, nFirst, nPages, true );
		++m_nNoopCommitRequests;
		m_nNoopCommitBytes += nBytes;
		return true;
	}

	const uint32_t nDomain = static_cast<uint32_t>( pSegment->m_eDomain );
	const uint64_t nDomainUsage = m_nDomainCommittedBytes[nDomain] + m_nDomainMetadataCommittedBytes[nDomain];
	const uint64_t nCredit = nAdditionalBytes < pSegment->m_nCommitCredit ? nAdditionalBytes : pSegment->m_nCommitCredit;
	const uint64_t nUnreserved = nAdditionalBytes - nCredit;
	if ( nUnreserved > m_nCommitBudgetBytes - m_nCommittedBytes - m_nCommitCredits ||
		 nAdditionalBytes > pSegment->m_nCommitLimitBytes - pSegment->m_nCommittedBytes ||
		 ( m_nDomainCommitLimits[nDomain] != 0 && nUnreserved > m_nDomainCommitLimits[nDomain] - nDomainUsage - m_nDomainCommitCredits[nDomain] ) ) {
		++m_nCommitDeniedCount;
		recordTraceLocked(
			static_cast<uint32_t>( SIRMemoryTraceType::MemoryTraceDenied ), nAdditionalBytes, ( static_cast<uint32_t>( pSegment - m_pSegments ) )
		);
		return false;
	}

	if ( !SIRVirtualMemory::commit( pSegment->m_pBase + nOffset, nBytes ) ) {
		++m_nFailedCommitCalls;
		return false;
	}

	publishCommitLocked( pSegment, nFirst, nPages, nAdditionalBytes );
	return true;
}

void SIRMemoryManager::publishCommitLocked( SIRMemorySegment *pSegment, uint64_t nFirst, uint64_t nPages, uint64_t nAdditionalBytes )
{
	const uint32_t nDomain = static_cast<uint32_t>( pSegment->m_eDomain );
	const uint64_t nCredit = nAdditionalBytes < pSegment->m_nCommitCredit ? nAdditionalBytes : pSegment->m_nCommitCredit;
	pSegment->m_nCommitCredit -= nCredit;
	m_nCommitCredits -= nCredit;
	m_nDomainCommitCredits[nDomain] -= nCredit;
	clearPendingPages( pSegment, nFirst, nPages, true );
	++m_nCommitCallCount;
	recordTraceLocked( static_cast<uint32_t>( SIRMemoryTraceType::MemoryTraceCommit ), nAdditionalBytes, ( static_cast<uint32_t>( pSegment - m_pSegments ) ) );
	markCommittedPages( pSegment, nFirst, nPages, true );
	pSegment->m_nCommittedBytes += nAdditionalBytes;
	m_nDomainCommittedBytes[nDomain] += nAdditionalBytes;
	const uint64_t nEffectiveDomainUsage = m_nDomainCommittedBytes[nDomain] + m_nDomainMetadataCommittedBytes[nDomain];
	if ( nEffectiveDomainUsage > m_nDomainPeakCommittedBytes[nDomain] ) {
		m_nDomainPeakCommittedBytes[nDomain] = nEffectiveDomainUsage;
	}
	m_nCommittedBytes += nAdditionalBytes;
	if ( m_nCommittedBytes > m_nPeakCommittedBytes ) {
		m_nPeakCommittedBytes = m_nCommittedBytes;
	}
}

bool SIRMemoryManager::commitDisjoint( SIRMemorySegment *pSegment, uint64_t nOffset, uint64_t nBytes )
{
	std::unique_lock<SIRMutex> lock( m_Mutex );
	if ( m_pBase == nullptr || pSegment == nullptr || m_bShuttingDown || pSegment->m_pManager != this || pSegment->m_bCommitInFlight || nBytes == 0 ||
		 ( ( nOffset | nBytes ) & ( m_nPageSize - 1 ) ) != 0 || nOffset > pSegment->m_nReservedBytes || nBytes > pSegment->m_nReservedBytes - nOffset ) {
		return false;
	}
	const uint64_t nFirst = nOffset >> m_nPageShift;
	const uint64_t nPages = nBytes >> m_nPageShift;
	const uint64_t nAdditionalBytes = ( nPages - countCommittedPages( pSegment, nFirst, nPages ) ) * m_nPageSize;
	if ( nAdditionalBytes == 0 ) {
		clearPendingPages( pSegment, nFirst, nPages, true );
		++m_nNoopCommitRequests;
		m_nNoopCommitBytes += nBytes;
		return true;
	}
	const uint32_t nDomain = static_cast<uint32_t>( pSegment->m_eDomain );
	const uint64_t nCredit = nAdditionalBytes < pSegment->m_nCommitCredit ? nAdditionalBytes : pSegment->m_nCommitCredit;
	const uint64_t nUnreserved = nAdditionalBytes - nCredit;
	const uint64_t nDomainUsage = m_nDomainCommittedBytes[nDomain] + m_nDomainMetadataCommittedBytes[nDomain];
	if ( nUnreserved > m_nCommitBudgetBytes - m_nCommittedBytes - m_nCommitCredits ||
		 nAdditionalBytes > pSegment->m_nCommitLimitBytes - pSegment->m_nCommittedBytes ||
		 ( m_nDomainCommitLimits[nDomain] != 0 && nUnreserved > m_nDomainCommitLimits[nDomain] - nDomainUsage - m_nDomainCommitCredits[nDomain] ) ) {
		++m_nCommitDeniedCount;
		recordTraceLocked( static_cast<uint32_t>( SIRMemoryTraceType::MemoryTraceDenied ), nAdditionalBytes, static_cast<uint32_t>( pSegment - m_pSegments ) );
		return false;
	}
	// The original credit remains pinned to this segment until completion.
	// Temporary unreserved bytes are charged to global and domain credits.
	m_nCommitCredits += nUnreserved;
	m_nDomainCommitCredits[nDomain] += nUnreserved;
	pSegment->m_bCommitInFlight = true;
	++m_nInFlightCommits;
	uint8_t *pAddress = pSegment->m_pBase + nOffset;
	lock.unlock();
	const bool bCommitted = SIRVirtualMemory::commit( pAddress, nBytes );
	lock.lock();
	m_nCommitCredits -= nUnreserved;
	m_nDomainCommitCredits[nDomain] -= nUnreserved;
	if ( bCommitted ) {
		publishCommitLocked( pSegment, nFirst, nPages, nAdditionalBytes );
	} else {
		++m_nFailedCommitCalls;
	}
	pSegment->m_bCommitInFlight = false;
	--m_nInFlightCommits;
	if ( m_bShuttingDown && m_nInFlightCommits == 0 ) {
		m_CommitComplete.notifyAll();
	}
	return bCommitted;
}

bool SIRMemoryManager::decommit( SIRMemorySegment *pSegment, uint64_t nOffset, uint64_t nBytes )
{
	std::lock_guard<SIRMutex> lock( m_Mutex );
	return decommitLocked( pSegment, nOffset, nBytes );
}

bool SIRMemoryManager::decommitLocked( SIRMemorySegment *pSegment, uint64_t nOffset, uint64_t nBytes )
{
	if ( m_pBase == nullptr || pSegment == nullptr || m_bShuttingDown || pSegment->m_bCommitInFlight || nBytes == 0 ||
		 ( ( nOffset | nBytes ) & ( m_nPageSize - 1 ) ) != 0 || nOffset > pSegment->m_nReservedBytes || nBytes > pSegment->m_nReservedBytes - nOffset ) {
		return false;
	}

	const uint64_t nFirst = nOffset >> m_nPageShift;
	const uint64_t nPages = nBytes >> m_nPageShift;
	const uint64_t nCommittedPages = countCommittedPages( pSegment, nFirst, nPages );
	if ( nCommittedPages == 0 ) {
		++m_nNoopDecommitRequests;
		m_nNoopDecommitBytes += nBytes;
		return true;
	}

	if ( !SIRVirtualMemory::decommit( pSegment->m_pBase + nOffset, nBytes ) ) {
		++m_nFailedDecommitCalls;
		return false;
	}

	clearPendingPages( pSegment, nFirst, nPages, false );
	const uint64_t nFreedBytes = nCommittedPages * m_nPageSize;
	++m_nDecommitCallCount;
	m_nDecommittedBytes += nFreedBytes;
	recordTraceLocked( static_cast<uint32_t>( SIRMemoryTraceType::MemoryTraceDecommit ), nFreedBytes, ( static_cast<uint32_t>( pSegment - m_pSegments ) ) );
	markCommittedPages( pSegment, nFirst, nPages, false );
	pSegment->m_nCommittedBytes -= nFreedBytes;
	m_nDomainCommittedBytes[static_cast<size_t>( pSegment->m_eDomain )] -= nFreedBytes;
	m_nCommittedBytes -= nFreedBytes;
	return true;
}

uint64_t SIRMemoryManager::getSegmentCommittedBytes( const SIRMemorySegment *pSegment ) const
{
	std::lock_guard<SIRMutex> lock( m_Mutex );
	return m_pBase != nullptr ? pSegment->m_nCommittedBytes : 0;
}

SIRMemoryStats SIRMemoryManager::getStats( void ) const
{
	std::lock_guard<SIRMutex> lock( m_Mutex );
	return { m_nReservedBytes,
		m_nCommittedBytes,
		m_nPeakCommittedBytes,
		m_nCommitBudgetBytes,
		m_nMetadataCommittedBytes + m_nRecyclableCommittedBytes,
		m_nSegmentCount,
		m_nMaximumCommitBudgetBytes,
		m_nCommitDeniedCount,
		m_nCommitCallCount,
		m_nDecommitCallCount,
		m_nDecommittedBytes,
		m_nMetadataOffset + m_nRecyclableUsedBytes,
		m_nTraceDroppedCount,
		m_nCommitCredits };
}

SIRPageBackingStats SIRMemoryManager::getPageBackingStats( void ) const
{
	std::lock_guard<SIRMutex> lock( m_Mutex );
	return { m_nCommittedBytes,
		m_nPendingDecommitBytes,
		m_nRetainedReuseBytes,
		m_nCommitCallCount,
		m_nDecommitCallCount,
		m_nFailedCommitCalls,
		m_nFailedDecommitCalls,
		m_nNoopCommitRequests,
		m_nNoopDecommitRequests,
		m_nNoopCommitBytes,
		m_nNoopDecommitBytes,
		m_nCommitDeniedCount };
}

uint64_t SIRMemoryManager::getPageSize( void ) const
{
	std::lock_guard<SIRMutex> lock( m_Mutex );
	return m_nPageSize;
}

SIRMemorySegment::SIRMemorySegment( void )
	: m_pManager( nullptr ),
	  m_pBase( nullptr ),
	  m_pCommittedBits( nullptr ),
	  m_pPendingDecommitBits( nullptr ),
	  m_nRetirementOwnerId( 0 ),
	  m_nRetirementOwnerGeneration( 0 ),
	  m_nReservedBytes( 0 ),
	  m_nCommittedBytes( 0 ),
	  m_nCommitLimitBytes( 0 ),
	  m_nPageCount( 0 ),
	  m_eDomain( SIRMemoryDomain::MemoryDomainGodot ),
	  m_Name{}
{
}

SIRStringView SIRMemorySegment::getName( void ) const
{
	return m_Name.getView();
}

uint64_t SIRMemorySegment::getPageSize( void ) const
{
	return m_pManager != nullptr ? m_pManager->getPageSize() : 0;
}

uint64_t SIRMemorySegment::getCommittedBytes( void ) const
{
	return m_pManager != nullptr ? m_pManager->getSegmentCommittedBytes( this ) : 0;
}

uint64_t SIRMemorySegment::getCommitLimitBytes( void ) const
{
	return m_nCommitLimitBytes;
}

SIRMemoryDomain SIRMemorySegment::getDomain( void ) const
{
	return m_eDomain;
}

bool SIRMemorySegment::commit( uint64_t nOffset, uint64_t nBytes )
{
	return m_pManager != nullptr && m_pManager->commit( this, nOffset, nBytes );
}

bool SIRMemorySegment::commitDisjoint( uint64_t nOffset, uint64_t nBytes )
{
	return m_pManager != nullptr && m_pManager->commitDisjoint( this, nOffset, nBytes );
}

bool SIRMemorySegment::decommit( uint64_t nOffset, uint64_t nBytes )
{
	return m_pManager != nullptr && m_pManager->decommit( this, nOffset, nBytes );
}

bool SIRMemoryManager::setCommitCredit( SIRMemorySegment *pSegment, uint64_t nBytes )
{
	std::lock_guard<SIRMutex> lock( m_Mutex );
	if ( m_pBase == nullptr || pSegment == nullptr || pSegment->m_bCommitInFlight || pSegment->m_pManager != this ) {
		return false;
	}
	if ( ( nBytes & ( m_nPageSize - 1 ) ) != 0 || nBytes > pSegment->m_nCommitLimitBytes - pSegment->m_nCommittedBytes ) {
		return false;
	}
	const uint32_t nDomain = static_cast<uint32_t>( pSegment->m_eDomain );
	const uint64_t nOld = pSegment->m_nCommitCredit;
	if ( nBytes > nOld ) {
		const uint64_t nExtra = nBytes - nOld;
		const uint64_t nDomainUsed = m_nDomainCommittedBytes[nDomain] + m_nDomainMetadataCommittedBytes[nDomain] + m_nDomainCommitCredits[nDomain];
		if ( nExtra > m_nCommitBudgetBytes - m_nCommittedBytes - m_nCommitCredits ||
			 ( m_nDomainCommitLimits[nDomain] != 0 && nExtra > m_nDomainCommitLimits[nDomain] - nDomainUsed ) ) {
			return false;
		}
	}
	m_nCommitCredits = m_nCommitCredits - nOld + nBytes;
	m_nDomainCommitCredits[nDomain] = m_nDomainCommitCredits[nDomain] - nOld + nBytes;
	pSegment->m_nCommitCredit = nBytes;
	return true;
}

uint64_t SIRMemoryManager::getCommitCredit( const SIRMemorySegment *pSegment ) const
{
	std::lock_guard<SIRMutex> lock( m_Mutex );
	return m_pBase != nullptr && pSegment->m_pManager == this ? pSegment->m_nCommitCredit : 0;
}

bool SIRMemorySegment::setCommitCredit( uint64_t nBytes )
{
	return m_pManager != nullptr && m_pManager->setCommitCredit( this, nBytes );
}

uint64_t SIRMemorySegment::getCommitCredit( void ) const
{
	return m_pManager != nullptr ? m_pManager->getCommitCredit( this ) : 0;
}

uint32_t SIRMemoryManager::changeBackingBatch( SIRMemorySegment *pSegment, const SIRPageRange *pRanges, uint32_t nCount, bool bCommit )
{
	std::lock_guard<SIRMutex> lock( m_Mutex );
	if ( pRanges == nullptr || pSegment == nullptr || pSegment->m_pManager != this ) {
		return 0;
	}
	uint32_t nDone = 0;
	while ( nDone < nCount ) {
		const SIRPageRange& range = pRanges[nDone];
		const bool bSuccess = bCommit ? commitLocked( pSegment, range.nOffset, range.nBytes ) : decommitLocked( pSegment, range.nOffset, range.nBytes );
		if ( !bSuccess ) {
			break;
		}
		++nDone;
	}
	return nDone;
}

uint32_t SIRMemorySegment::commitBatch( const SIRPageRange *pRanges, uint32_t nCount )
{
	return m_pManager != nullptr ? m_pManager->changeBackingBatch( this, pRanges, nCount, true ) : 0;
}

uint32_t SIRMemorySegment::decommitBatch( const SIRPageRange *pRanges, uint32_t nCount )
{
	return m_pManager != nullptr ? m_pManager->changeBackingBatch( this, pRanges, nCount, false ) : 0;
}

SIRColdStageReport SIRMemoryManager::commitStagedLocked( const SIRStageRange *pRanges, uint32_t nCount )
{
	std::lock_guard<SIRMutex> lock( m_Mutex );
	SIRColdStageReport result = { 0, 0, 0, std::numeric_limits<uint32_t>::max() };
	uint32_t i = 0;
	while ( i < nCount ) {
		SIRMemorySegment *pSegment = pRanges[i].pSegment;
		const uint64_t nFirst = pRanges[i].nOffset;
		uint64_t nEnd = nFirst + pRanges[i].nBytes;
		++i;
		while ( i < nCount && pRanges[i].pSegment == pSegment && pRanges[i].nOffset <= nEnd ) {
			const uint64_t nNextEnd = pRanges[i].nOffset + pRanges[i].nBytes;
			if ( nNextEnd > nEnd ) {
				nEnd = nNextEnd;
			}
			++i;
		}
		const uint64_t nBefore = pSegment->m_nCommittedBytes;
		result.nRequestedBytes += nEnd - nFirst;
		if ( !commitLocked( pSegment, nFirst, nEnd - nFirst ) ) {
			result.nFailedRange = i - 1;
			break;
		}
		result.nNewCommittedBytes += pSegment->m_nCommittedBytes - nBefore;
		++result.nCompletedRanges;
	}
	return result;
}

bool SIRMemorySegment::bindRetirementOwner( uint32_t nOwnerId, uint32_t nOwnerGeneration )
{
	return m_pManager != nullptr && m_pManager->bindRetirementOwner( this, nOwnerId, nOwnerGeneration );
}

bool SIRMemorySegment::retireIdleRange( uint64_t nOffset, uint64_t nBytes, uint32_t nOwnerId, uint32_t nOwnerGeneration )
{
	return m_pManager != nullptr && m_pManager->retireIdleRange( this, nOffset, nBytes, nOwnerId, nOwnerGeneration );
}

bool SIRMemorySegment::cancelRetiredRange( uint64_t nOffset, uint64_t nBytes, uint32_t nOwnerId, uint32_t nOwnerGeneration )
{
	return m_pManager != nullptr && m_pManager->cancelRetiredRange( this, nOffset, nBytes, nOwnerId, nOwnerGeneration );
}

uint64_t SIRMemoryManager::countPendingPages( const SIRMemorySegment *pSegment, uint64_t nFirstPage, uint64_t nPageCount ) const
{
	return SIRMemorySegment::countPageBits( pSegment->m_pPendingDecommitBits, nFirstPage, nPageCount );
}

void SIRMemoryManager::markPendingPages( SIRMemorySegment *pSegment, uint64_t nFirstPage, uint64_t nPageCount, bool bPending )
{
	sirMarkPageBits( pSegment->m_pPendingDecommitBits, nFirstPage, nPageCount, bPending );
}

void SIRMemoryManager::clearPendingPages( SIRMemorySegment *pSegment, uint64_t nFirstPage, uint64_t nPageCount, bool bReused )
{
	if ( m_nPendingDecommitBytes == 0 ) {
		return;
	}
	const uint64_t nCount = countPendingPages( pSegment, nFirstPage, nPageCount );
	if ( nCount == 0 ) {
		return;
	}
	markPendingPages( pSegment, nFirstPage, nPageCount, false );
	const uint64_t nBytes = nCount * m_nPageSize;
	m_nPendingDecommitBytes -= nBytes;
	if ( bReused ) {
		m_nRetainedReuseBytes += nBytes;
	}
}

bool SIRMemoryManager::bindRetirementOwner( SIRMemorySegment *pSegment, uint32_t nOwnerId, uint32_t nOwnerGeneration )
{
	std::lock_guard<SIRMutex> lock( m_Mutex );
	if ( m_pBase == nullptr || pSegment == nullptr || pSegment->m_bCommitInFlight || pSegment->m_pManager != this || nOwnerId == 0 || nOwnerGeneration == 0 ||
		 pSegment->m_nRetirementOwnerId != 0 ) {
		return false;
	}
	pSegment->m_nRetirementOwnerId = nOwnerId;
	pSegment->m_nRetirementOwnerGeneration = nOwnerGeneration;
	return true;
}

bool SIRMemoryManager::retireIdleRange( SIRMemorySegment *pSegment, uint64_t nOffset, uint64_t nBytes, uint32_t nOwnerId, uint32_t nOwnerGeneration )
{
	std::lock_guard<SIRMutex> lock( m_Mutex );
	if ( m_pBase == nullptr || pSegment == nullptr || pSegment->m_bCommitInFlight || pSegment->m_pManager != this || nOwnerId == 0 ||
		 pSegment->m_nRetirementOwnerId != nOwnerId || pSegment->m_nRetirementOwnerGeneration != nOwnerGeneration || nBytes == 0 ||
		 ( ( nOffset | nBytes ) & ( m_nPageSize - 1 ) ) != 0 || nOffset > pSegment->m_nReservedBytes || nBytes > pSegment->m_nReservedBytes - nOffset ) {
		return false;
	}
	const uint64_t nFirst = nOffset >> m_nPageShift;
	const uint64_t nPages = nBytes >> m_nPageShift;
	if ( countCommittedPages( pSegment, nFirst, nPages ) != nPages || countPendingPages( pSegment, nFirst, nPages ) != 0 ) {
		return false;
	}
	markPendingPages( pSegment, nFirst, nPages, true );
	m_nPendingDecommitBytes += nBytes;
	return true;
}

bool SIRMemoryManager::cancelRetiredRange( SIRMemorySegment *pSegment, uint64_t nOffset, uint64_t nBytes, uint32_t nOwnerId, uint32_t nOwnerGeneration )
{
	std::lock_guard<SIRMutex> lock( m_Mutex );
	if ( m_pBase == nullptr || pSegment == nullptr || pSegment->m_bCommitInFlight || pSegment->m_pManager != this || nOwnerId == 0 ||
		 pSegment->m_nRetirementOwnerId != nOwnerId || pSegment->m_nRetirementOwnerGeneration != nOwnerGeneration || nBytes == 0 ||
		 ( ( nOffset | nBytes ) & ( m_nPageSize - 1 ) ) != 0 || nOffset > pSegment->m_nReservedBytes || nBytes > pSegment->m_nReservedBytes - nOffset ) {
		return false;
	}
	const uint64_t nFirst = nOffset >> m_nPageShift;
	const uint64_t nPages = nBytes >> m_nPageShift;
	if ( countPendingPages( pSegment, nFirst, nPages ) != nPages ) {
		return false;
	}
	clearPendingPages( pSegment, nFirst, nPages, true );
	return true;
}

// Find the first matching page without walking individual pages. Both
// sparse pending ranges and long contiguous retired runs use this path.
static uint64_t sirFindPageBit( const uint64_t *pBits, uint64_t nFirst, uint64_t nEnd, bool bSet ) noexcept
{
	while ( nFirst < nEnd ) {
		const uint64_t iWord = nFirst >> 6;
		uint64_t nWord = bSet ? pBits[iWord] : ~pBits[iWord];
		nWord &= UINT64_MAX << ( nFirst & 63 );
		if ( nWord != 0 ) {
#if defined( __GNUC__ ) || defined( __clang__ )
			const uint32_t nBit = static_cast<uint32_t>( __builtin_ctzll( nWord ) );
#else
			uint32_t nBit = 0;
			while ( ( nWord & 1 ) == 0 ) {
				++nBit;
				nWord >>= 1;
			}
#endif
			const uint64_t nPage = ( iWord << 6 ) + nBit;
			return nPage < nEnd ? nPage : nEnd;
		}
		nFirst = ( iWord + 1 ) << 6;
	}
	return nEnd;
}

SIRPageDrainReport SIRMemoryManager::drainPendingDecommits( uint64_t nMaxBytes )
{
	std::lock_guard<SIRMutex> lock( m_Mutex );
	SIRPageDrainReport report{};
	if ( m_pBase == nullptr || nMaxBytes < m_nPageSize || m_nPendingDecommitBytes == 0 ) {
		report.nRemainingPendingBytes = m_nPendingDecommitBytes;
		return report;
	}
	uint64_t nRemaining = ( nMaxBytes / m_nPageSize ) * m_nPageSize;
	for ( uint32_t iSegment = 0; iSegment < m_nSegmentCount && nRemaining >= m_nPageSize && m_nPendingDecommitBytes != 0; ++iSegment ) {
		SIRMemorySegment *pSegment = m_pSegments + iSegment;
		if ( pSegment->m_bCommitInFlight ) {
			continue;
		}
		uint64_t nPage = 0;
		while ( nPage < pSegment->m_nPageCount && nRemaining >= m_nPageSize && m_nPendingDecommitBytes != 0 ) {
			nPage = sirFindPageBit( pSegment->m_pPendingDecommitBits, nPage, pSegment->m_nPageCount, true );
			if ( nPage == pSegment->m_nPageCount ) {
				break;
			}
			const uint64_t nFirst = nPage;
			const uint64_t nBudgetPages = nRemaining / m_nPageSize;
			const uint64_t nAvailable = pSegment->m_nPageCount - nFirst;
			const uint64_t nEnd = nFirst + ( nAvailable < nBudgetPages ? nAvailable : nBudgetPages );
			nPage = sirFindPageBit( pSegment->m_pPendingDecommitBits, nFirst, nEnd, false );
			const uint64_t nRunPages = nPage - nFirst;
			const uint64_t nBytes = nRunPages * m_nPageSize;
			if ( !SIRVirtualMemory::decommit( pSegment->m_pBase + nFirst * m_nPageSize, nBytes ) ) {
				++report.nFailedRuns;
				++m_nFailedDecommitCalls;
				continue;
			}
			markPendingPages( pSegment, nFirst, nRunPages, false );
			markCommittedPages( pSegment, nFirst, nRunPages, false );
			m_nPendingDecommitBytes -= nBytes;
			pSegment->m_nCommittedBytes -= nBytes;
			m_nDomainCommittedBytes[static_cast<size_t>( pSegment->m_eDomain )] -= nBytes;
			m_nCommittedBytes -= nBytes;
			m_nDecommittedBytes += nBytes;
			++m_nDecommitCallCount;
			recordTraceLocked( static_cast<uint32_t>( SIRMemoryTraceType::MemoryTraceDecommit ), nBytes, iSegment );
			report.nDecommittedBytes += nBytes;
			++report.nCompletedRuns;
			nRemaining -= nBytes;
		}
	}
	report.nRemainingPendingBytes = m_nPendingDecommitBytes;
	return report;
}

bool SIRMemoryManager::setCommitBudgetBytes( uint64_t nNewBudget )
{
	std::lock_guard<SIRMutex> lock( m_Mutex );
	if ( m_pBase == nullptr || ( nNewBudget % m_nPageSize ) != 0 || nNewBudget < m_nCommitBudgetBytes || nNewBudget > m_nMaximumCommitBudgetBytes ) {
		return false;
	}
	m_nCommitBudgetBytes = nNewBudget;
	return true;
}

void SIRMemoryManager::recordTraceLocked( uint32_t nType, uint64_t nBytes, uint32_t nSegment )
{
	if ( m_pTrace == nullptr ) {
		return;
	}
	// Overwrite the oldest entry while preserving monotonic sequence numbers.
	if ( m_nTraceCount < m_nTraceCapacity ) {
		++m_nTraceCount;
	} else {
		++m_nTraceDroppedCount;
	}
	SIRMemoryTraceEvent& event = m_pTrace[m_nTraceSequence % m_nTraceCapacity];
	event.nSequence = ++m_nTraceSequence;
	event.nBytes = nBytes;
	event.nType = nType;
	event.nSegment = nSegment;
}

bool SIRMemoryManager::initTraceBuffer( uint32_t nEntries )
{
	if ( nEntries == 0 ) {
		return false;
	}
	std::lock_guard<SIRMutex> lock( m_Mutex );
	if ( m_pTrace != nullptr || m_pBase == nullptr ) {
		return false;
	}
	m_pTrace = ( ( SIRMemoryTraceEvent * )( allocateMetadataLocked(
		static_cast<uint64_t>( nEntries ) * sizeof( SIRMemoryTraceEvent ), alignof( SIRMemoryTraceEvent ), SIRMemoryDomain::MemoryDomainCore
	) ) );
	if ( m_pTrace == nullptr ) {
		return false;
	}
	m_nTraceCapacity = nEntries;
	m_nTraceCount = 0;
	return true;
}

uint32_t SIRMemoryManager::copyTrace( SIRMemoryTraceEvent *pOutput, uint32_t nCapacity ) const
{
	std::lock_guard<SIRMutex> lock( m_Mutex );
	if ( pOutput == nullptr || nCapacity == 0 ) {
		return 0;
	}
	const uint32_t nCount = nCapacity < m_nTraceCount ? nCapacity : m_nTraceCount;
	if ( nCount == 0 ) {
		return 0;
	}
	const uint64_t nFirstSequence = m_nTraceSequence - nCount;
	for ( uint32_t i = 0; i < nCount; ++i ) {
		pOutput[i] = m_pTrace[( nFirstSequence + i ) % m_nTraceCapacity];
	}
	return nCount;
}
