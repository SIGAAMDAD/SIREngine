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

#include <Audio/SIRAudioResources.h>
#include <Resources/SIRResourceGraph.h>

#include <Core/Containers/Detail/SIRRawStorage.h>
#include <atomic>
#include <cmath>
#include <new>

static std::atomic<uint64_t> s_nAudioManifestEpoch = std::atomic<uint64_t>( 1 );

static bool advanceAudioTable( size_t& nOffset, uint32_t nCount, size_t nRecordBytes, size_t nLimit ) noexcept
{
	size_t nTableBytes = 0;
	if ( !SIRRawStorage::checkedMultiply( nCount, nRecordBytes, &nTableBytes ) || nOffset > nLimit || nTableBytes > nLimit - nOffset ) {
		return false;
	}
	nOffset += nTableBytes;
	return true;
}

static void readAudioPackage( const uint8_t *pBytes, size_t nOffset, uint32_t iIndex, SIRAudioPackageRecord& record ) noexcept
{
	memcpy( &record, pBytes + nOffset + static_cast<size_t>( iIndex * sizeof( record ) ), sizeof( record ) );
}

static void readAudioEvent( const uint8_t *pBytes, size_t nOffset, uint32_t iIndex, SIRAudioEventRecord& record ) noexcept
{
	memcpy( &record, pBytes + nOffset + static_cast<size_t>( iIndex * sizeof( record ) ), sizeof( record ) );
}

static void readAudioControl( const uint8_t *pBytes, size_t nOffset, uint32_t iIndex, SIRAudioControlRecord& record ) noexcept
{
	memcpy( &record, pBytes + nOffset + static_cast<size_t>( iIndex * sizeof( record ) ), sizeof( record ) );
}

static uint64_t readAudioDependency( const uint8_t *pBytes, size_t nOffset, uint32_t iIndex ) noexcept
{
	uint64_t nDependency = 0;
	memcpy( &nDependency, pBytes + nOffset + static_cast<size_t>( iIndex * sizeof( nDependency ) ), sizeof( nDependency ) );
	return nDependency;
}

static bool findAudioPackageIndex( const uint8_t *pBytes, size_t nPackageOffset, uint32_t nPackageCount, uint64_t nPackageId, uint32_t& iFound ) noexcept
{
	uint32_t iFirst = 0;
	uint32_t iEnd = nPackageCount;
	while ( iFirst < iEnd ) {
		const uint32_t iMiddle = iFirst + ( iEnd - iFirst ) / 2;
		SIRAudioPackageRecord package{};
		readAudioPackage( pBytes, nPackageOffset, iMiddle, package );
		if ( package.nPackageId < nPackageId ) {
			iFirst = iMiddle + 1;
		} else {
			iEnd = iMiddle;
		}
	}
	if ( iFirst == nPackageCount ) {
		return false;
	}
	SIRAudioPackageRecord package{};
	readAudioPackage( pBytes, nPackageOffset, iFirst, package );
	if ( package.nPackageId != nPackageId ) {
		return false;
	}
	iFound = iFirst;
	return true;
}

static int compareAudioProviderKeys( const void *pA, const void *pB ) noexcept
{
	const uint64_t a = *static_cast<const uint64_t *>( pA );
	const uint64_t b = *static_cast<const uint64_t *>( pB );
	return a < b ? -1 : ( a > b ? 1 : 0 );
}

static SIRAudioManifestResult validateAudioPackages(
	const uint8_t *pBytes,
	const SIRAudioManifestHeader& header,
	size_t nPackageOffset,
	size_t nDependencyOffset,
	uint64_t nAvailableCapabilities,
	const SIRContainerAllocator *pAllocator
) noexcept
{
	uint64_t nPreviousId = 0;
	uint32_t nConsumedDependencies = 0;
	for ( uint32_t iPackage = 0; iPackage < header.nPackageCount; ++iPackage ) {
		SIRAudioPackageRecord package{};
		readAudioPackage( pBytes, nPackageOffset, iPackage, package );
		if ( package.nPackageId == 0 || package.nProviderPackageKey == 0 || package.iDependencyStart != nConsumedDependencies ||
			 package.nDependencyCount > header.nDependencyCount - nConsumedDependencies ) {
			return SIRAudioManifestResult::AudioManifestInvalidRecord;
		}
		if ( iPackage != 0 && package.nPackageId <= nPreviousId ) {
			return SIRAudioManifestResult::AudioManifestDuplicateId;
		}
		if ( ( package.nRequiredCapabilities & ~nAvailableCapabilities ) != 0 ) {
			return SIRAudioManifestResult::AudioManifestMissingCapability;
		}
		nPreviousId = package.nPackageId;
		nConsumedDependencies += package.nDependencyCount;
	}
	if ( nConsumedDependencies != header.nDependencyCount ) {
		return SIRAudioManifestResult::AudioManifestInvalidRecord;
	}
	// Two logical package IDs may not cause the native audio provider to load the
	// same cooked bank twice. Build a bounded, temporary key index without copying
	// the source manifest or retaining any second authoritative payload.
	if ( header.nPackageCount > 1 ) {
		size_t nIndexBytes = 0;
		if ( !SIRRawStorage::checkedMultiply( header.nPackageCount, sizeof( uint64_t ), &nIndexBytes ) ) {
			return SIRAudioManifestResult::AudioManifestBadSchema;
		}
		void *pIndex = nullptr;
		if ( SIRRawStorage::tryAllocate( pAllocator, nIndexBytes, alignof( uint64_t ), &pIndex ) != SIRContainerResult::Ok ) {
			return SIRAudioManifestResult::AudioManifestOutOfMemory;
		}
		uint64_t *pKeys = static_cast<uint64_t *>( pIndex );
		for ( uint32_t iPackage = 0; iPackage < header.nPackageCount; ++iPackage ) {
			SIRAudioPackageRecord package{};
			readAudioPackage( pBytes, nPackageOffset, iPackage, package );
			pKeys[iPackage] = package.nProviderPackageKey;
		}
		qsort( pKeys, header.nPackageCount, sizeof( uint64_t ), compareAudioProviderKeys );
		bool bDuplicate = false;
		for ( uint32_t iPackage = 1; iPackage < header.nPackageCount; ++iPackage ) {
			bDuplicate |= pKeys[iPackage - 1] == pKeys[iPackage];
		}
		SIRRawStorage::deallocate( pAllocator, pIndex, nIndexBytes, alignof( uint64_t ) );
		if ( bDuplicate ) {
			return SIRAudioManifestResult::AudioManifestDuplicateId;
		}
	}
	for ( uint32_t iPackage = 0; iPackage < header.nPackageCount; ++iPackage ) {
		SIRAudioPackageRecord package{};
		readAudioPackage( pBytes, nPackageOffset, iPackage, package );
		uint64_t nPreviousDependency = 0;
		for ( uint32_t iDependency = 0; iDependency < package.nDependencyCount; ++iDependency ) {
			const uint64_t nDependencyId = readAudioDependency( pBytes, nDependencyOffset, package.iDependencyStart + iDependency );
			if ( nDependencyId == package.nPackageId || ( iDependency != 0 && nDependencyId <= nPreviousDependency ) ) {
				return SIRAudioManifestResult::AudioManifestInvalidRecord;
			}
			uint32_t iResolved = 0;
			if ( !findAudioPackageIndex( pBytes, nPackageOffset, header.nPackageCount, nDependencyId, iResolved ) ) {
				return SIRAudioManifestResult::AudioManifestMissingDependency;
			}
			nPreviousDependency = nDependencyId;
		}
	}
	return SIRAudioManifestResult::AudioManifestOk;
}

struct SIRAudioDependencyFrame
{
	uint32_t iPackage;
	uint32_t iNextDependency;
};

static SIRAudioManifestResult validateAudioDependencyGraph(
	const uint8_t *pBytes,
	const SIRAudioManifestHeader& header,
	size_t nPackageOffset,
	size_t nDependencyOffset,
	const SIRContainerAllocator *pAllocator
) noexcept
{
	if ( header.nPackageCount < 2 || header.nDependencyCount == 0 ) {
		return SIRAudioManifestResult::AudioManifestOk;
	}
	size_t nFrameBytes = 0;
	if ( !SIRRawStorage::checkedMultiply( header.nPackageCount, sizeof( SIRAudioDependencyFrame ), &nFrameBytes ) ) {
		return SIRAudioManifestResult::AudioManifestBadSchema;
	}
	const size_t nStateBytes = static_cast<size_t>( header.nPackageCount );
	if ( nStateBytes > SIZE_MAX - nFrameBytes - alignof( SIRAudioDependencyFrame ) ) {
		return SIRAudioManifestResult::AudioManifestBadSchema;
	}
	const size_t nAlignedStateBytes = ( nStateBytes + alignof( SIRAudioDependencyFrame ) - 1 ) & ~( size_t )( alignof( SIRAudioDependencyFrame ) - 1 );
	void *pScratch = nullptr;
	if ( SIRRawStorage::tryAllocate( pAllocator, nAlignedStateBytes + nFrameBytes, alignof( SIRAudioDependencyFrame ), &pScratch ) != SIRContainerResult::Ok ) {
		return SIRAudioManifestResult::AudioManifestOutOfMemory;
	}
	uint8_t *pStates = static_cast<uint8_t *>( pScratch );
	SIRAudioDependencyFrame *pFrames = reinterpret_cast<SIRAudioDependencyFrame *>( pStates + nAlignedStateBytes );
	memset( pStates, 0, nStateBytes );
	SIRAudioManifestResult eResult = SIRAudioManifestResult::AudioManifestOk;
	for ( uint32_t iRoot = 0; iRoot < header.nPackageCount && eResult == SIRAudioManifestResult::AudioManifestOk; ++iRoot ) {
		if ( pStates[iRoot] != 0 ) {
			continue;
		}
		pStates[iRoot] = 1;
		pFrames[0] = { iRoot, 0 };
		uint32_t nDepth = 1;
		while ( nDepth != 0 ) {
			SIRAudioDependencyFrame& frame = pFrames[nDepth - 1];
			SIRAudioPackageRecord package{};
			readAudioPackage( pBytes, nPackageOffset, frame.iPackage, package );
			if ( frame.iNextDependency == package.nDependencyCount ) {
				pStates[frame.iPackage] = 2;
				--nDepth;
				continue;
			}
			const uint64_t nDependencyId = readAudioDependency( pBytes, nDependencyOffset, package.iDependencyStart + frame.iNextDependency );
			++frame.iNextDependency;
			uint32_t iDependency = 0;
			if ( !findAudioPackageIndex( pBytes, nPackageOffset, header.nPackageCount, nDependencyId, iDependency ) ) {
				eResult = SIRAudioManifestResult::AudioManifestMissingDependency;
				break;
			}
			if ( pStates[iDependency] == 1 ) {
				eResult = SIRAudioManifestResult::AudioManifestCyclicDependency;
				break;
			}
			if ( pStates[iDependency] == 0 ) {
				pStates[iDependency] = 1;
				pFrames[nDepth] = { iDependency, 0 };
				++nDepth;
			}
		}
	}
	SIRRawStorage::deallocate( pAllocator, pScratch, nAlignedStateBytes + nFrameBytes, alignof( SIRAudioDependencyFrame ) );
	return eResult;
}

static SIRAudioManifestResult validateAudioEvents(
	const uint8_t *pBytes,
	const SIRAudioManifestHeader& header,
	size_t nPackageOffset,
	size_t nEventOffset,
	uint64_t nAvailableCapabilities
) noexcept
{
	uint64_t nPreviousId = 0;
	for ( uint32_t iEvent = 0; iEvent < header.nEventCount; ++iEvent ) {
		SIRAudioEventRecord event{};
		readAudioEvent( pBytes, nEventOffset, iEvent, event );
		if ( event.nEventId == 0 || event.nProviderEventKey == 0 ) {
			return SIRAudioManifestResult::AudioManifestInvalidRecord;
		}
		if ( iEvent != 0 && event.nEventId <= nPreviousId ) {
			return SIRAudioManifestResult::AudioManifestDuplicateId;
		}
		if ( ( event.nRequiredCapabilities & ~nAvailableCapabilities ) != 0 ) {
			return SIRAudioManifestResult::AudioManifestMissingCapability;
		}
		uint32_t iPackage = 0;
		if ( !findAudioPackageIndex( pBytes, nPackageOffset, header.nPackageCount, event.nPackageId, iPackage ) ) {
			return SIRAudioManifestResult::AudioManifestMissingDependency;
		}
		nPreviousId = event.nEventId;
	}
	return SIRAudioManifestResult::AudioManifestOk;
}

static SIRAudioManifestResult validateAudioControls(
	const uint8_t *pBytes,
	const SIRAudioManifestHeader& header,
	size_t nControlOffset,
	uint64_t nAvailableCapabilities
) noexcept
{
	uint64_t nPreviousId = 0;
	for ( uint32_t iControl = 0; iControl < header.nControlCount; ++iControl ) {
		SIRAudioControlRecord control{};
		readAudioControl( pBytes, nControlOffset, iControl, control );
		if ( control.nControlId == 0 || control.nReserved != 0 || control.eScope > SIRAudioControlScope::AudioControlPlaying ||
			 control.eType > SIRAudioControlType::AudioControlDiscrete || control.eBindingMode > SIRAudioBindingMode::AudioBindingEmulated ||
			 ( control.eBindingMode == SIRAudioBindingMode::AudioBindingNative && control.nProviderControlId == 0 ) || !std::isfinite( control.fDefault ) ||
			 !std::isfinite( control.fMinimum ) || !std::isfinite( control.fMaximum ) || control.fMinimum > control.fDefault ||
			 control.fDefault > control.fMaximum ) {
			return SIRAudioManifestResult::AudioManifestInvalidRecord;
		}
		if ( iControl != 0 && control.nControlId <= nPreviousId ) {
			return SIRAudioManifestResult::AudioManifestDuplicateId;
		}
		if ( ( control.nRequiredCapabilities & ~nAvailableCapabilities ) != 0 ) {
			return SIRAudioManifestResult::AudioManifestMissingCapability;
		}
		if ( control.eType == SIRAudioControlType::AudioControlBoolean ) {
			if ( control.fMinimum < 0.0f || control.fMaximum > 1.0f || ( control.fDefault != 0.0f && control.fDefault != 1.0f ) ) {
				return SIRAudioManifestResult::AudioManifestInvalidRecord;
			}
		} else if ( control.eType == SIRAudioControlType::AudioControlDiscrete ) {
			if ( std::trunc( control.fDefault ) != control.fDefault || std::trunc( control.fMinimum ) != control.fMinimum ||
				 std::trunc( control.fMaximum ) != control.fMaximum ) {
				return SIRAudioManifestResult::AudioManifestInvalidRecord;
			}
		}
		nPreviousId = control.nControlId;
	}
	return SIRAudioManifestResult::AudioManifestOk;
}

SIRAudioResourceStore::~SIRAudioResourceStore( void ) noexcept
{
	shutdown();
}

uint64_t SIRAudioResourceStore::hashPayload( const void *pBytes, size_t nBytes ) noexcept
{
	if ( pBytes == nullptr && nBytes != 0 ) {
		return 0;
	}
	const uint8_t *pData = static_cast<const uint8_t *>( pBytes );
	uint64_t nHash = UINT64_C( 14695981039346656037 );
	for ( size_t iByte = 0; iByte < nBytes; ++iByte ) {
		nHash ^= pData[iByte];
		nHash *= UINT64_C( 1099511628211 );
	}
	return nHash;
}

struct SIRAudioManifestParsedLayout
{
	SIRAudioManifestHeader header;
	size_t nPackageOffset;
	size_t nEventOffset;
	size_t nControlOffset;
	size_t nDependencyOffset;
};

static SIRAudioManifestResult validateAudioManifestBytes(
	const void *pBytes,
	size_t nBytes,
	const SIRAudioManifestLoadOptions& rOptions,
	SIRAudioManifestParsedLayout *pLayout
) noexcept
{
	const SIRAudioProvider eExpectedProvider = rOptions.eExpectedProvider;
	const uint64_t nAvailableCapabilities = rOptions.nAvailableCapabilities;
	const SIRContainerAllocator *pAllocator = rOptions.pAllocator;
	if ( pBytes == nullptr || ( pAllocator == nullptr || pAllocator->pfnAllocate == nullptr || pAllocator->pfnDeallocate == nullptr ) ||
		 nBytes < sizeof( SIRAudioManifestHeader ) || nBytes > std::numeric_limits<uint32_t>::max() ||
		 eExpectedProvider <= SIRAudioProvider::AudioProviderNone || eExpectedProvider > SIRAudioProvider::AudioProviderOpenal ) {
		return SIRAudioManifestResult::AudioManifestInvalidArgument;
	}
	const uint8_t *pSource = static_cast<const uint8_t *>( pBytes );
	SIRAudioManifestHeader header{};
	memcpy( &header, pSource, sizeof( header ) );
	const uint16_t nHostEndianProbe = 1;
	if ( *reinterpret_cast<const uint8_t *>( &nHostEndianProbe ) != 1 || header.nMagic != SIR_AUDIO_MANIFEST_MAGIC ||
		 header.nVersion != SIR_AUDIO_MANIFEST_VERSION || header.nHeaderBytes != sizeof( header ) || header.nEndianness != SIR_AUDIO_MANIFEST_LITTLE_ENDIAN ||
		 header.nFlags != 0 || header.nReserved != 0 || header.nTotalBytes != nBytes ) {
		return SIRAudioManifestResult::AudioManifestBadSchema;
	}
	if ( header.eProvider != eExpectedProvider ) {
		return SIRAudioManifestResult::AudioManifestProviderMismatch;
	}
	if ( ( header.nRequiredCapabilities & ~nAvailableCapabilities ) != 0 ) {
		return SIRAudioManifestResult::AudioManifestMissingCapability;
	}
	size_t nOffset = sizeof( header );
	const size_t nPackageOffset = nOffset;
	if ( !advanceAudioTable( nOffset, header.nPackageCount, sizeof( SIRAudioPackageRecord ), nBytes ) ) {
		return SIRAudioManifestResult::AudioManifestBadSchema;
	}
	const size_t nEventOffset = nOffset;
	if ( !advanceAudioTable( nOffset, header.nEventCount, sizeof( SIRAudioEventRecord ), nBytes ) ) {
		return SIRAudioManifestResult::AudioManifestBadSchema;
	}
	const size_t nControlOffset = nOffset;
	if ( !advanceAudioTable( nOffset, header.nControlCount, sizeof( SIRAudioControlRecord ), nBytes ) ) {
		return SIRAudioManifestResult::AudioManifestBadSchema;
	}
	const size_t nDependencyOffset = nOffset;
	if ( !advanceAudioTable( nOffset, header.nDependencyCount, sizeof( uint64_t ), nBytes ) || nOffset != nBytes ) {
		return SIRAudioManifestResult::AudioManifestBadSchema;
	}
	if ( SIRAudioResourceStore::hashPayload( pSource + sizeof( header.nContentHash ), nBytes - sizeof( header.nContentHash ) ) != header.nContentHash ) {
		return SIRAudioManifestResult::AudioManifestHashMismatch;
	}
	SIRAudioManifestResult eResult = validateAudioPackages( pSource, header, nPackageOffset, nDependencyOffset, nAvailableCapabilities, pAllocator );
	if ( eResult != SIRAudioManifestResult::AudioManifestOk ) {
		return eResult;
	}
	eResult = validateAudioDependencyGraph( pSource, header, nPackageOffset, nDependencyOffset, pAllocator );
	if ( eResult != SIRAudioManifestResult::AudioManifestOk ) {
		return eResult;
	}
	eResult = validateAudioEvents( pSource, header, nPackageOffset, nEventOffset, nAvailableCapabilities );
	if ( eResult != SIRAudioManifestResult::AudioManifestOk ) {
		return eResult;
	}
	eResult = validateAudioControls( pSource, header, nControlOffset, nAvailableCapabilities );
	if ( eResult != SIRAudioManifestResult::AudioManifestOk ) {
		return eResult;
	}

	if ( pLayout != nullptr ) {
		*pLayout = { header, nPackageOffset, nEventOffset, nControlOffset, nDependencyOffset };
	}
	return SIRAudioManifestResult::AudioManifestOk;
}

SIRAudioManifestResult SIRAudioResourceStore::load(
	SIRResourceGraph& rGraph,
	SIRResourceHandle hManifest,
	SIRResourceChunkId chunkId,
	const SIRAudioManifestLoadOptions& rOptions
) noexcept
{
	if ( rOptions.pAllocator == nullptr || rOptions.pAllocator->pfnAllocate == nullptr || rOptions.pAllocator->pfnDeallocate == nullptr ||
		 rOptions.nSourceProviderId == 0 ) {
		return SIRAudioManifestResult::AudioManifestInvalidArgument;
	}
	SIRResourceReadScope scope( rGraph );
	SIRResourceView view;
	SIRResourceConstBytes manifest{};
	SIRResourceInfo resource{};
	if ( !scope.isActive() || rGraph.resolve( scope, hManifest, &view ) != SIRResourceResult::ResourceResultSuccess ||
		 view.getInfo( &resource ) != SIRResourceResult::ResourceResultSuccess || resource.m_eKind != SIRResourceKind::ResourceKindBlob ||
		 resource.m_eState != SIRResourceState::ResourceStateResident || view.getChunk( chunkId, &manifest ) != SIRResourceResult::ResourceResultSuccess ||
		 manifest.m_nSize > SIZE_MAX ) {
		return SIRAudioManifestResult::AudioManifestInvalidArgument;
	}
	SIRAudioManifestParsedLayout parsed{};
	const SIRAudioManifestResult eValid = validateAudioManifestBytes( manifest.m_pData, static_cast<size_t>( manifest.m_nSize ), rOptions, &parsed );
	if ( eValid != SIRAudioManifestResult::AudioManifestOk ) {
		return eValid;
	}
	SIRResourcePinHandle pin{};
	if ( rGraph.pinForProvider( scope, view, rOptions.nSourceProviderId, &pin ) != SIRResourceResult::ResourceResultSuccess ) {
		return SIRAudioManifestResult::AudioManifestOutOfMemory;
	}
	uint64_t nNewEpoch = s_nAudioManifestEpoch.load( std::memory_order_relaxed );
	while ( nNewEpoch != 0 && nNewEpoch != UINT64_MAX ) {
		if ( s_nAudioManifestEpoch.compare_exchange_weak( nNewEpoch, nNewEpoch + 1, std::memory_order_relaxed ) ) {
			break;
		}
	}
	if ( nNewEpoch == 0 || nNewEpoch == UINT64_MAX ) {
		static_cast<void>( rGraph.releaseProviderPin( pin ) );
		return SIRAudioManifestResult::AudioManifestEpochExhausted;
	}
	shutdown();
	m_pBytes = manifest.m_pData;
	m_pSourceGraph = &rGraph;
	m_SourcePin = pin;
	m_pAllocator = rOptions.pAllocator;
	m_SourceHandle = hManifest;
	m_nSourceRevision = resource.m_nRevision;
	m_Header = parsed.header;
	m_nPackageOffset = parsed.nPackageOffset;
	m_nEventOffset = parsed.nEventOffset;
	m_nControlOffset = parsed.nControlOffset;
	m_nDependencyOffset = parsed.nDependencyOffset;
	m_nEpoch = nNewEpoch;
	return SIRAudioManifestResult::AudioManifestOk;
}

const uint8_t *SIRAudioResourceStore::getBorrowedManifestBytes( void ) const noexcept
{
	return m_pBytes;
}

uint64_t SIRAudioResourceStore::getSourceRevision( void ) const noexcept
{
	return m_nSourceRevision;
}

void SIRAudioResourceStore::shutdown( void ) noexcept
{
	if ( m_pSourceGraph != nullptr ) {
		if ( m_pSourceGraph->releaseProviderPin( m_SourcePin ) != SIRResourceResult::ResourceResultSuccess ) {
			abort();
		}
	}
	m_pSourceGraph = nullptr;
	m_SourcePin = {};
	m_SourceHandle = {};
	m_nSourceRevision = 0;
	m_pBytes = nullptr;
	m_pAllocator = nullptr;
	m_Header = {};
	m_nEpoch = 0;
	m_nPackageOffset = 0;
	m_nEventOffset = 0;
	m_nControlOffset = 0;
	m_nDependencyOffset = 0;
}

bool SIRAudioResourceStore::isLoaded( void ) const noexcept
{
	return m_pBytes != nullptr;
}

uint64_t SIRAudioResourceStore::getEpoch( void ) const noexcept
{
	return m_nEpoch;
}

SIRAudioProvider SIRAudioResourceStore::getProvider( void ) const noexcept
{
	return m_Header.eProvider;
}

uint64_t SIRAudioResourceStore::getBuildFingerprint( void ) const noexcept
{
	return m_Header.nBuildFingerprint;
}

uint32_t SIRAudioResourceStore::getPackageCount( void ) const noexcept
{
	return m_pBytes == nullptr ? 0 : m_Header.nPackageCount;
}

bool SIRAudioResourceStore::getPackageAt( uint32_t iPackage, SIRAudioPackageRecord& package ) const noexcept
{
	if ( m_pBytes == nullptr || iPackage >= m_Header.nPackageCount ) {
		return false;
	}
	readAudioPackage( m_pBytes, m_nPackageOffset, iPackage, package );
	return true;
}

bool SIRAudioResourceStore::getPackageDependency( uint64_t nPackageId, uint32_t iDependency, uint64_t& nDependencyId ) const noexcept
{
	uint32_t iPackage = 0;
	if ( !findPackageIndex( nPackageId, iPackage ) ) {
		return false;
	}
	SIRAudioPackageRecord package{};
	readAudioPackage( m_pBytes, m_nPackageOffset, iPackage, package );
	if ( iDependency >= package.nDependencyCount ) {
		return false;
	}
	nDependencyId = readAudioDependency( m_pBytes, m_nDependencyOffset, package.iDependencyStart + iDependency );
	return true;
}

bool SIRAudioResourceStore::findPackageIndex( uint64_t nPackageId, uint32_t& iPackage ) const noexcept
{
	return m_pBytes != nullptr && findAudioPackageIndex( m_pBytes, m_nPackageOffset, m_Header.nPackageCount, nPackageId, iPackage );
}

bool SIRAudioResourceStore::findEventIndex( uint64_t nEventId, uint32_t& iEvent ) const noexcept
{
	if ( m_pBytes == nullptr ) {
		return false;
	}
	uint32_t iFirst = 0;
	uint32_t iEnd = m_Header.nEventCount;
	while ( iFirst < iEnd ) {
		const uint32_t iMiddle = iFirst + ( iEnd - iFirst ) / 2;
		SIRAudioEventRecord event{};
		readAudioEvent( m_pBytes, m_nEventOffset, iMiddle, event );
		if ( event.nEventId < nEventId ) {
			iFirst = iMiddle + 1;
		} else {
			iEnd = iMiddle;
		}
	}
	if ( iFirst == m_Header.nEventCount ) {
		return false;
	}
	SIRAudioEventRecord event{};
	readAudioEvent( m_pBytes, m_nEventOffset, iFirst, event );
	if ( event.nEventId != nEventId ) {
		return false;
	}
	iEvent = iFirst;
	return true;
}

uint32_t SIRAudioResourceStore::getEventCount( void ) const noexcept
{
	return m_pBytes == nullptr ? 0 : m_Header.nEventCount;
}

bool SIRAudioResourceStore::getEventAt( uint32_t iEvent, SIRAudioEventRecord& event ) const noexcept
{
	if ( m_pBytes == nullptr || iEvent >= m_Header.nEventCount ) {
		return false;
	}
	readAudioEvent( m_pBytes, m_nEventOffset, iEvent, event );
	return true;
}

bool SIRAudioResourceStore::findEvent( uint64_t nEventId, SIRAudioEventRecord& event, SIRAudioEventHandle *pHandle ) const noexcept
{
	uint32_t iEvent = 0;
	if ( !findEventIndex( nEventId, iEvent ) ) {
		return false;
	}
	readAudioEvent( m_pBytes, m_nEventOffset, iEvent, event );
	if ( pHandle != nullptr ) {
		*pHandle = { iEvent, 1, m_nEpoch };
	}
	return true;
}

bool SIRAudioResourceStore::resolveEvent( SIRAudioEventHandle hEvent, SIRAudioEventRecord& event ) const noexcept
{
	if ( m_pBytes == nullptr || hEvent.nEpoch != m_nEpoch || hEvent.nGeneration != 1 || hEvent.nSlot >= m_Header.nEventCount ) {
		return false;
	}
	readAudioEvent( m_pBytes, m_nEventOffset, hEvent.nSlot, event );
	return true;
}

bool SIRAudioResourceStore::findPackage( uint64_t nPackageId, SIRAudioPackageRecord& package, SIRAudioPackageHandle *pHandle ) const noexcept
{
	uint32_t iPackage = 0;
	if ( !findPackageIndex( nPackageId, iPackage ) ) {
		return false;
	}
	readAudioPackage( m_pBytes, m_nPackageOffset, iPackage, package );
	if ( pHandle != nullptr ) {
		*pHandle = { iPackage, 1, m_nEpoch };
	}
	return true;
}

bool SIRAudioResourceStore::resolvePackage( SIRAudioPackageHandle hPackage, SIRAudioPackageRecord& package ) const noexcept
{
	if ( m_pBytes == nullptr || hPackage.nEpoch != m_nEpoch || hPackage.nGeneration != 1 || hPackage.nSlot >= m_Header.nPackageCount ) {
		return false;
	}
	readAudioPackage( m_pBytes, m_nPackageOffset, hPackage.nSlot, package );
	return true;
}

uint32_t SIRAudioResourceStore::getControlCount( void ) const noexcept
{
	return m_pBytes == nullptr ? 0 : m_Header.nControlCount;
}

bool SIRAudioResourceStore::getControlAt( uint32_t iControl, SIRAudioControlRecord& control ) const noexcept
{
	if ( m_pBytes == nullptr || iControl >= m_Header.nControlCount ) {
		return false;
	}
	readAudioControl( m_pBytes, m_nControlOffset, iControl, control );
	return true;
}

bool SIRAudioResourceStore::findControl( uint64_t nControlId, SIRAudioControlRecord& control ) const noexcept
{
	if ( m_pBytes == nullptr ) {
		return false;
	}
	uint32_t iFirst = 0;
	uint32_t iEnd = m_Header.nControlCount;
	while ( iFirst < iEnd ) {
		const uint32_t iMiddle = iFirst + ( iEnd - iFirst ) / 2;
		SIRAudioControlRecord candidate{};
		readAudioControl( m_pBytes, m_nControlOffset, iMiddle, candidate );
		if ( candidate.nControlId < nControlId ) {
			iFirst = iMiddle + 1;
		} else {
			iEnd = iMiddle;
		}
	}
	if ( iFirst == m_Header.nControlCount ) {
		return false;
	}
	readAudioControl( m_pBytes, m_nControlOffset, iFirst, control );
	return control.nControlId == nControlId;
}

SIRAudioResult SIRAudioResourceStore::validateControl( uint64_t nControlId, SIRAudioControlScope eScope, float fValue ) const noexcept
{
	SIRAudioControlRecord control{};
	if ( !findControl( nControlId, control ) ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	if ( control.eScope != eScope || !std::isfinite( fValue ) || fValue < control.fMinimum || fValue > control.fMaximum ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	if ( control.eBindingMode == SIRAudioBindingMode::AudioBindingReject ) {
		return SIRAudioResult::AudioUnsupported;
	}
	if ( control.eType == SIRAudioControlType::AudioControlBoolean && fValue != 0.0f && fValue != 1.0f ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	if ( control.eType == SIRAudioControlType::AudioControlDiscrete && std::trunc( fValue ) != fValue ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	return SIRAudioResult::AudioOk;
}
