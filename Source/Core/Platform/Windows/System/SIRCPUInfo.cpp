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

bool SIRCPUInfo::queryTopology( SIRCPUInfoData *pInfo, void *pScratch, size_t nScratchBytes ) noexcept
{
	SYSTEM_INFO sysInfo{};
	GetSystemInfo( &sysInfo );
	pInfo->nPageBytes = sysInfo.dwPageSize;
	const DWORD nLogical = GetActiveProcessorCount( ALL_PROCESSOR_GROUPS );
	pInfo->nLogicalProcessorCount = static_cast<uint32_t>( nLogical );

	DWORD nBytes = 0;
	GetLogicalProcessorInformationEx( RelationProcessorCore, nullptr, &nBytes );
	if ( nBytes == 0 || pScratch == nullptr || nBytes > nScratchBytes ||
		 reinterpret_cast<uintptr_t>( pScratch ) % alignof( SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX ) != 0 ) {
		return nLogical > 0;
	}
	void *pBuffer = pScratch;
	DWORD nWritten = nBytes;
	if ( GetLogicalProcessorInformationEx( RelationProcessorCore, static_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>( pBuffer ), &nWritten ) ) {
		DWORD nOffset = 0;
		uint32_t nPhysical = 0;
		while ( nOffset < nWritten ) {
			const PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX pRecord =
				( PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX )( static_cast<uint8_t *>( pBuffer ) + nOffset );
			if ( pRecord->Size < sizeof( DWORD ) * 2 || pRecord->Size > nWritten - nOffset ) {
				nPhysical = 0;
				break;
			}
			if ( pRecord->Relationship == RelationProcessorCore ) {
				++nPhysical;
			}
			nOffset += pRecord->Size;
		}
		pInfo->nPhysicalCoreCount = nPhysical;
	}

	return nLogical > 0;
}
