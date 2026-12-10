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

#include <errno.h>
#include <limits.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static bool readTopologyNumber( uint32_t nCPU, const char *szField, uint32_t *pValue ) noexcept
{
	char szPath[160];
	const int nPathLength = snprintf( szPath, sizeof( szPath ), "/sys/devices/system/cpu/cpu%u/topology/%s", nCPU, szField );
	if ( nPathLength <= 0 || static_cast<size_t>( nPathLength ) >= sizeof( szPath ) ) {
		return false;
	}

	FILE *pFile = fopen( szPath, "r" );
	if ( pFile == nullptr ) {
		return false;
	}

	unsigned int nParsed = 0;
	const int nResult = fscanf( pFile, "%u", &nParsed );
	fclose( pFile );
	if ( nResult != 1 ) {
		return false;
	}

	*pValue = static_cast<uint32_t>( nParsed );

	return true;
}

bool SIRCPUInfo::queryTopology( SIRCPUInfoData *pInfo, void *, size_t ) noexcept
{
	const long nPageBytes = sysconf( _SC_PAGESIZE );
	pInfo->nPageBytes = nPageBytes > 0 && static_cast<unsigned long>( nPageBytes ) <= UINT32_MAX ? static_cast<uint32_t>( nPageBytes ) : 0;
#if defined( __GLIBC__ )
	const long nL1 = sysconf( _SC_LEVEL1_DCACHE_SIZE );
	const long nL1I = sysconf( _SC_LEVEL1_ICACHE_SIZE );
	const long nL2 = sysconf( _SC_LEVEL2_CACHE_SIZE );
	const long nL3 = sysconf( _SC_LEVEL3_CACHE_SIZE );
	pInfo->nL1DataCacheBytes = nL1 > 0 ? static_cast<uint64_t>( nL1 ) : 0;
	pInfo->nL1InstructionCacheBytes = nL1I > 0 ? static_cast<uint64_t>( nL1I ) : 0;
	pInfo->nL2CacheBytes = nL2 > 0 ? static_cast<uint64_t>( nL2 ) : 0;
	pInfo->nL3CacheBytes = nL3 > 0 ? static_cast<uint64_t>( nL3 ) : 0;
	const long nLine = sysconf( _SC_LEVEL1_DCACHE_LINESIZE );
	pInfo->nCacheLineBytes = nLine > 0 && nLine <= 4096 ? static_cast<uint32_t>( nLine ) : 0;
#endif
	cpu_set_t allowed;
	CPU_ZERO( &allowed );
	if ( sched_getaffinity( 0, sizeof( allowed ), &allowed ) != 0 ) {
		const long nOnline = sysconf( _SC_NPROCESSORS_ONLN );
		pInfo->nLogicalProcessorCount = nOnline > 0 ? static_cast<uint32_t>( nOnline ) : 1;
		return true;
	}
	uint64_t szCoreKeys[CPU_SETSIZE];
	memset( szCoreKeys, 0, sizeof( szCoreKeys ) );
	uint32_t nCores = 0;
	uint32_t nLogical = 0;
	bool bTopologyComplete = true;
	for ( uint32_t iCPU = 0; iCPU < CPU_SETSIZE; ++iCPU ) {
		if ( !CPU_ISSET( static_cast<int>( iCPU ), &allowed ) ) {
			continue;
		}
		++nLogical;
		uint32_t nPackage = 0;
		uint32_t nCore = 0;
		if ( !readTopologyNumber( iCPU, "physical_package_id", &nPackage ) || !readTopologyNumber( iCPU, "core_id", &nCore ) ) {
			bTopologyComplete = false;
			continue;
		}
		const uint64_t nKey = ( static_cast<uint64_t>( nPackage ) << 32 ) | nCore;
		bool bSeen = false;
		for ( uint32_t iCore = 0; iCore < nCores; ++iCore ) {
			if ( szCoreKeys[iCore] == nKey ) {
				bSeen = true;
				break;
			}
		}
		if ( !bSeen ) {
			szCoreKeys[nCores] = nKey;
			++nCores;
		}
	}
	pInfo->nLogicalProcessorCount = nLogical;
	pInfo->nPhysicalCoreCount = bTopologyComplete ? nCores : 0;
	return nLogical > 0;
}
