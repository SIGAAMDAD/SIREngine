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

#include <Core/Hardware/CPU/SIRCPUInfo.h>

#include <string.h>

#if defined( _MSC_VER ) && ( defined( _M_X64 ) || defined( _M_IX86 ) )
#include <intrin.h>
#elif ( defined( __x86_64__ ) || defined( __i386__ ) ) && ( defined( __GNUC__ ) || defined( __clang__ ) )
#include <cpuid.h>
#endif

static void queryCPUID( uint32_t nLeaf, uint32_t nSubleaf, uint32_t *pRegs ) noexcept
{
	pRegs[0] = 0;
	pRegs[1] = 0;
	pRegs[2] = 0;
	pRegs[3] = 0;
#if defined( _MSC_VER ) && ( defined( _M_X64 ) || defined( _M_IX86 ) )
	int szRegs[4];
	memset( szRegs, 0, sizeof( szRegs ) );
	__cpuidex( szRegs, static_cast<int>( nLeaf ), static_cast<int>( nSubleaf ) );
	for ( int iReg = 0; iReg < 4; ++iReg ) {
		pRegs[iReg] = static_cast<uint32_t>( szRegs[iReg] );
	}
#elif ( defined( __x86_64__ ) || defined( __i386__ ) ) && ( defined( __GNUC__ ) || defined( __clang__ ) )
	uint32_t nA = 0, nB = 0, nC = 0, nD = 0;
	__cpuid_count( nLeaf, nSubleaf, nA, nB, nC, nD );
	pRegs[0] = nA;
	pRegs[1] = nB;
	pRegs[2] = nC;
	pRegs[3] = nD;
#else
	static_cast<void>( nLeaf );
	static_cast<void>( nSubleaf );
#endif
}

static uint64_t getEnabledXCR0( void ) noexcept
{
#if defined( _MSC_VER ) && ( defined( _M_X64 ) || defined( _M_IX86 ) )
	return static_cast<uint64_t>( _xgetbv( 0 ) );
#elif defined( __x86_64__ ) || defined( __i386__ )
	uint32_t nLo = 0;
	uint32_t nHi = 0;
	__asm__ volatile( "xgetbv" : "=a"( nLo ), "=d"( nHi ) : "c"( 0 ) );
	return ( static_cast<uint64_t>( nHi ) << 32 ) | nLo;
#else
	return 0;
#endif
}

static void queryCacheSizes( SIRCPUInfoData *pInfo, uint32_t nLeaf ) noexcept
{
	for ( uint32_t iCache = 0; iCache < 32; ++iCache ) {
		uint32_t szRegs[4];
		queryCPUID( nLeaf, iCache, szRegs );
		const uint32_t nType = szRegs[0] & 0x1fU;
		if ( nType == 0 ) {
			break;
		}
		const uint32_t nLevel = ( szRegs[0] >> 5 ) & 7U;
		const uint32_t nSharing = ( ( szRegs[0] >> 14 ) & 0xfffU ) + 1;
		const uint32_t nLine = ( szRegs[1] & 0xfffU ) + 1;
		const uint32_t nPartitions = ( ( szRegs[1] >> 12 ) & 0x3ffU ) + 1;
		const uint32_t nWays = ( ( szRegs[1] >> 22 ) & 0x3ffU ) + 1;
		const uint64_t nSets = static_cast<uint64_t>( szRegs[2] ) + 1;
		const uint64_t nSize = uint64_t( nLine ) * nPartitions * nWays * nSets;
		if ( nLevel == 1 ) {
			if ( nType == 1 || nType == 3 ) {
				pInfo->nL1DataCacheBytes = nSize;
				pInfo->nL1DataWays = nWays;
				pInfo->nL1DataSharing = nSharing;
				pInfo->nCacheLineBytes = nLine;
			}
			if ( nType == 2 || nType == 3 ) {
				pInfo->nL1InstructionCacheBytes = nSize;
			}
		} else if ( nLevel == 2 && nType != 2 ) {
			pInfo->nL2CacheBytes = nSize;
			pInfo->nL2Ways = nWays;
			pInfo->nL2Sharing = nSharing;
		} else if ( nLevel == 3 && nType != 2 ) {
			pInfo->nL3CacheBytes = nSize;
			pInfo->nL3Ways = nWays;
			pInfo->nL3Sharing = nSharing;
		}
	}
}

static void queryLegacyAMDCache( SIRCPUInfoData *pInfo, uint32_t nHighestExtended ) noexcept
{
	uint32_t szRegs[4];
	if ( nHighestExtended >= 0x80000005U ) {
		queryCPUID( 0x80000005U, 0, szRegs );
		if ( pInfo->nL1DataCacheBytes == 0 ) {
			pInfo->nL1DataCacheBytes = uint64_t( szRegs[2] >> 24 ) * 1024;
			const uint32_t nWays = ( szRegs[2] >> 16 ) & 255;
			pInfo->nL1DataWays = nWays == 255 ? 0 : nWays;
		}
		if ( pInfo->nL1InstructionCacheBytes == 0 ) {
			pInfo->nL1InstructionCacheBytes = uint64_t( szRegs[3] >> 24 ) * 1024;
		}
		if ( pInfo->nCacheLineBytes == 0 ) {
			pInfo->nCacheLineBytes = szRegs[2] & 255;
		}
	}
	if ( nHighestExtended >= 0x80000006U ) {
		queryCPUID( 0x80000006U, 0, szRegs );
		if ( pInfo->nL2CacheBytes == 0 ) {
			pInfo->nL2CacheBytes = uint64_t( szRegs[2] >> 16 ) * 1024;
		}
		if ( pInfo->nL3CacheBytes == 0 ) {
			pInfo->nL3CacheBytes = uint64_t( szRegs[3] >> 18 ) * 512 * 1024;
		}
	}
}

void SIRCPUInfo::queryInstructionSet( SIRCPUInfoData *pInfo ) noexcept
{
#if defined( _M_X64 ) || defined( _M_IX86 ) || defined( __x86_64__ ) || defined( __i386__ )
	uint32_t szRegs[4];
	queryCPUID( 0, 0, szRegs );
	const uint32_t nHighest = szRegs[0];
	memcpy( pInfo->szVendor, &szRegs[1], 4 );
	memcpy( pInfo->szVendor + 4, &szRegs[3], 4 );
	memcpy( pInfo->szVendor + 8, &szRegs[2], 4 );

	queryCPUID( 0x80000000U, 0, szRegs );
	const uint32_t nHighestExtended = szRegs[0];
	if ( nHighestExtended >= 0x80000004U ) {
		for ( uint32_t iLeaf = 0; iLeaf < 3; ++iLeaf ) {
			queryCPUID( 0x80000002U + iLeaf, 0, szRegs );
			memcpy( pInfo->szBrand + 16 * iLeaf, szRegs, 16 );
		}
	}
	if ( nHighest < 1 ) {
		return;
	}
	queryCPUID( 1, 0, szRegs );
	const uint32_t nBaseFamily = ( szRegs[0] >> 8 ) & 15;
	pInfo->nFamily = nBaseFamily == 15 ? nBaseFamily + ( ( szRegs[0] >> 20 ) & 255 ) : nBaseFamily;
	pInfo->nModel = ( szRegs[0] >> 4 ) & 15;
	if ( nBaseFamily == 6 || nBaseFamily == 15 ) {
		pInfo->nModel |= ( szRegs[0] >> 12 ) & 0xf0;
	}
	pInfo->nStepping = szRegs[0] & 15;
	const uint32_t nECX = szRegs[2];
	const uint32_t nEDX = szRegs[3];
	if ( nEDX & ( 1U << 26 ) ) {
		pInfo->nFeatures |= static_cast<uint64_t>( SIRCPUFeature::CpuFeatureSse2 );
	}
	if ( nECX & ( 1U << 0 ) ) {
		pInfo->nFeatures |= static_cast<uint64_t>( SIRCPUFeature::CpuFeatureSse3 );
	}
	if ( nECX & ( 1U << 9 ) ) {
		pInfo->nFeatures |= static_cast<uint64_t>( SIRCPUFeature::CpuFeatureSsse3 );
	}
	if ( nECX & ( 1U << 19 ) ) {
		pInfo->nFeatures |= static_cast<uint64_t>( SIRCPUFeature::CpuFeatureSse41 );
	}
	if ( nECX & ( 1U << 20 ) ) {
		pInfo->nFeatures |= static_cast<uint64_t>( SIRCPUFeature::CpuFeatureSse42 );
	}
	if ( nECX & ( 1U << 23 ) ) {
		pInfo->nFeatures |= static_cast<uint64_t>( SIRCPUFeature::CpuFeaturePopcnt );
	}
	if ( nECX & ( 1U << 25 ) ) {
		pInfo->nFeatures |= static_cast<uint64_t>( SIRCPUFeature::CpuFeatureAes );
	}
	const bool bOSXSAVE = ( nECX & ( 1U << 27 ) ) != 0;
	const uint64_t nXCR0 = bOSXSAVE ? getEnabledXCR0() : 0;
	const bool bAVXEnabled = ( nECX & ( 1U << 28 ) ) != 0 && ( nXCR0 & 0x6U ) == 0x6U;
	if ( bAVXEnabled ) {
		pInfo->nFeatures |= static_cast<uint64_t>( SIRCPUFeature::CpuFeatureAvx );
		if ( nECX & ( 1U << 12 ) ) {
			pInfo->nFeatures |= static_cast<uint64_t>( SIRCPUFeature::CpuFeatureFma );
		}
	}
	if ( nHighest >= 7 ) {
		queryCPUID( 7, 0, szRegs );
		if ( szRegs[1] & ( 1U << 3 ) ) {
			pInfo->nFeatures |= static_cast<uint64_t>( SIRCPUFeature::CpuFeatureBmi1 );
		}
		if ( szRegs[1] & ( 1U << 8 ) ) {
			pInfo->nFeatures |= static_cast<uint64_t>( SIRCPUFeature::CpuFeatureBmi2 );
		}
		if ( bAVXEnabled && ( szRegs[1] & ( 1U << 5 ) ) ) {
			pInfo->nFeatures |= static_cast<uint64_t>( SIRCPUFeature::CpuFeatureAvx2 );
		}
		const bool bZMM = ( nXCR0 & 0xe6U ) == 0xe6U;
		if ( bAVXEnabled && bZMM && ( szRegs[1] & ( 1U << 16 ) ) ) {
			pInfo->nFeatures |= static_cast<uint64_t>( SIRCPUFeature::CpuFeatureAvx512f );
			if ( szRegs[2] & ( 1U << 14 ) ) {
				pInfo->nFeatures |= static_cast<uint64_t>( SIRCPUFeature::CpuFeatureAvx512Vpopcntdq );
			}
		}
	}
	if ( nHighest >= 4 ) {
		queryCacheSizes( pInfo, 4 );
	}
	if ( strcmp( pInfo->szVendor, "AuthenticAMD" ) == 0 ) {
		if ( nHighestExtended >= 0x8000001dU ) {
			queryCPUID( 0x80000001U, 0, szRegs );
			if ( szRegs[2] & ( 1u << 22 ) ) {
				queryCacheSizes( pInfo, 0x8000001dU );
			}
		}
		queryLegacyAMDCache( pInfo, nHighestExtended );
	}
#elif defined( __aarch64__ ) || defined( _M_ARM64 )
	pInfo->nFeatures |= static_cast<uint64_t>( SIRCPUFeature::CpuFeatureNeon );
#endif
}

bool SIRCPUInfo::query( SIRCPUInfoData *pInfo, void *pScratch, size_t nScratchBytes ) noexcept
{
	if ( pInfo == nullptr ) {
		return false;
	}
	SIRCPUInfoData info{};
	if ( !queryTopology( &info, pScratch, nScratchBytes ) || info.nLogicalProcessorCount == 0 ) {
		return false;
	}
	queryInstructionSet( &info );
	*pInfo = info;
	return true;
}

bool SIRCPUInfo::queryFeatures( SIRCPUInfoData *pInfo ) noexcept
{
	if ( pInfo == nullptr ) {
		return false;
	}
	SIRCPUInfoData info{};
	queryInstructionSet( &info );
	*pInfo = info;
	return true;
}
