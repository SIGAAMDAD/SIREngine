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

#include <Core/Hardware/SIRHardwareCatalog.h>
#include <Core/Diagnostics/Logging/SIRLogMacros.h>
#include <Core/Diagnostics/Debugging/SIRDiagnosticBreadcrumbs.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>

SIRHardwareResult SIRHardwareCatalog::initialize( void *pScratch, size_t nScratchBytes ) noexcept
{
	if ( m_Snapshot.nGeneration != 0 ) {
		return SIRHardwareResult::HardwareInvalid;
	}
	m_pScratch = pScratch;
	m_nScratchBytes = nScratchBytes;
	SIR_BREADCRUMB( "Hardware.Discover" );
	const SIRHardwareResult eResult = discover();
	if ( eResult == SIRHardwareResult::HardwareOk ) {
		SIR_LOG_INFO( LogHardware, "Hardware discovery completed" );
	} else {
		SIR_LOG_WARNING( LogHardware, "Hardware discovery result {}", static_cast<uint32_t>( eResult ) );
	}
	return eResult;
}

SIRHardwareResult SIRHardwareCatalog::refresh( void ) noexcept
{
	if ( m_Snapshot.nGeneration == 0 ) {
		return SIRHardwareResult::HardwareInvalid;
	}
	return discover();
}

SIRHardwareResult SIRHardwareCatalog::copySnapshot( SIRHardwareSnapshot *pSnapshot ) const noexcept
{
	if ( pSnapshot == nullptr ) {
		return SIRHardwareResult::HardwareInvalid;
	}
	const SIRScopedLock<SIRSpinLock> lock( m_MetadataLock );
	*pSnapshot = m_Snapshot;
	return m_eSnapshotResult;
}

SIRHardwareResult SIRHardwareCatalog::queryStorage( const SIRStorageQuery& rQuery, SIRStorageDescriptor *pDescriptor ) const noexcept
{
	if ( pDescriptor == nullptr ) {
		return SIRHardwareResult::HardwareInvalid;
	}
	*pDescriptor = {};
	const SIRHardwareResult eBefore = validateGeneration( rQuery.nGeneration );
	if ( eBefore != SIRHardwareResult::HardwareOk ) {
		return eBefore;
	}

	SIRPlatformStorageObservation volume{};
	const SIRHardwareResult eStorage = storageResult( SIRPlatformStorageQuery::queryPath( rQuery.Path, &volume ) );
	const SIRHardwareResult eAfter = validateGeneration( rQuery.nGeneration );
	if ( eAfter != SIRHardwareResult::HardwareOk ) {
		return eAfter;
	}

	pDescriptor->volume = volume;
	if ( eStorage == SIRHardwareResult::HardwarePartial ) {
		pDescriptor->nGeneration = rQuery.nGeneration;
	}
	return eStorage;
}

void SIRHardwareCatalog::shutdown( void ) noexcept
{
	const SIRScopedLock<SIRSpinLock> lock( m_MetadataLock );
	m_pScratch = nullptr;
	m_nScratchBytes = 0;
	m_Snapshot = {};
	m_eSnapshotResult = SIRHardwareResult::HardwareInvalid;
}

SIRHardwareResult SIRHardwareCatalog::discover( void ) noexcept
{
	if ( m_nLastGeneration == UINT32_MAX ) {
		const SIRScopedLock<SIRSpinLock> lock( m_MetadataLock );
		if ( m_Snapshot.nGeneration != 0 ) {
			m_eSnapshotResult = SIRHardwareResult::HardwareStale;
		}
		return SIRHardwareResult::HardwareOutOfCapacity;
	}

	SIRHardwareSnapshot next{};
	readCPU( &next.cpu );
	const bool bSystem = SIRPlatformMemory::querySystem( &next.memory.system );
	const bool bProcess = SIRPlatformMemory::queryProcess( &next.memory.process );
	if ( bSystem ) {
		next.memory.nValidFields = static_cast<uint32_t>( SIRMemoryDescriptorField::MemoryDescriptorTotalPhysical ) |
								   static_cast<uint32_t>( SIRMemoryDescriptorField::MemoryDescriptorAvailablePhysical );
	}

	const SIRScopedLock<SIRSpinLock> lock( m_MetadataLock );
	const bool bCPU = next.cpu.nValidFields != 0;
	if ( !bCPU && !bSystem && !bProcess ) {
		if ( m_Snapshot.nGeneration != 0 ) {
			m_eSnapshotResult = SIRHardwareResult::HardwareStale;
		}
		return SIRHardwareResult::HardwareOsError;
	}

	next.nGeneration = ++m_nLastGeneration;
	m_Snapshot = next;
	m_eSnapshotResult = bCPU && bSystem && bProcess ? SIRHardwareResult::HardwareOk : SIRHardwareResult::HardwarePartial;
	return m_eSnapshotResult;
}

SIRHardwareResult SIRHardwareCatalog::validateGeneration( uint32_t nGeneration ) const noexcept
{
	const SIRScopedLock<SIRSpinLock> lock( m_MetadataLock );
	if ( nGeneration == 0 ) {
		return SIRHardwareResult::HardwareInvalid;
	}
	if ( nGeneration != m_Snapshot.nGeneration || m_eSnapshotResult == SIRHardwareResult::HardwareStale ) {
		return SIRHardwareResult::HardwareStale;
	}
	return SIRHardwareResult::HardwareOk;
}

void SIRHardwareCatalog::readCPU( SIRCPUDescriptor *pCPU ) noexcept
{
	if ( !SIRCPUInfo::query( &pCPU->info, m_pScratch, m_nScratchBytes ) ) {
		return;
	}
	const SIRCPUInfoData& rInfo = pCPU->info;
	uint32_t nFields = static_cast<uint32_t>( SIRCPUDescriptorField::CpuDescriptorLogicalCount );
	if ( rInfo.nPhysicalCoreCount != 0 ) {
		nFields |= static_cast<uint32_t>( SIRCPUDescriptorField::CpuDescriptorPhysicalCount );
	}
	if ( rInfo.szVendor[0] != '\0' ) {
		nFields |= static_cast<uint32_t>( SIRCPUDescriptorField::CpuDescriptorVendor );
	}
	if ( rInfo.szBrand[0] != '\0' ) {
		nFields |= static_cast<uint32_t>( SIRCPUDescriptorField::CpuDescriptorBrand );
	}
	// A zero raw feature mask does not distinguish an unprobed architecture from no usable features.
	if ( rInfo.nFeatures != 0 ) {
		nFields |= static_cast<uint32_t>( SIRCPUDescriptorField::CpuDescriptorFeatures );
	}
	if ( rInfo.nCacheLineBytes != 0 ) {
		nFields |= static_cast<uint32_t>( SIRCPUDescriptorField::CpuDescriptorCacheLine );
	}
	if ( rInfo.nL1DataCacheBytes != 0 ) {
		nFields |= static_cast<uint32_t>( SIRCPUDescriptorField::CpuDescriptorL1DataCache );
	}
	if ( rInfo.nL2CacheBytes != 0 ) {
		nFields |= static_cast<uint32_t>( SIRCPUDescriptorField::CpuDescriptorL2Cache );
	}
	if ( rInfo.nL3CacheBytes != 0 ) {
		nFields |= static_cast<uint32_t>( SIRCPUDescriptorField::CpuDescriptorL3Cache );
	}
	pCPU->nValidFields = nFields;
}

SIRHardwareResult SIRHardwareCatalog::storageResult( SIRPlatformStorageResult eResult ) noexcept
{
	switch ( eResult ) {
	case SIRPlatformStorageResult::PlatformStorageOk:
	case SIRPlatformStorageResult::PlatformStoragePartial:
		return SIRHardwareResult::HardwarePartial;
	case SIRPlatformStorageResult::PlatformStorageUnknown:
		return SIRHardwareResult::HardwareUnknown;
	case SIRPlatformStorageResult::PlatformStorageUnsupported:
		return SIRHardwareResult::HardwareUnsupported;
	case SIRPlatformStorageResult::PlatformStorageAccessDenied:
		return SIRHardwareResult::HardwareAccessDenied;
	case SIRPlatformStorageResult::PlatformStorageInvalid:
		return SIRHardwareResult::HardwareInvalid;
	case SIRPlatformStorageResult::PlatformStorageOsError:
		return SIRHardwareResult::HardwareOsError;
	}
	return SIRHardwareResult::HardwareOsError;
}
