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

#include <Core/SIMD/SIRSIMD.h>
#include <Core/SIMD/Backends/Scalar/SIRSIMDScalar.h>
#include <Core/Hardware/CPU/SIRCPUInfo.h>
#if SIR_SIMD_ARM64
#include <Core/SIMD/Backends/ARM/SIRSIMDNEON.h>
#endif
#if SIR_SIMD_X86
#include <Core/SIMD/Backends/X86/SIRSIMDSSE2.h>
#include <Core/SIMD/Backends/X86/SIRSIMDSSE3.h>
#include <Core/SIMD/Backends/X86/SIRSIMDSSSE3.h>
#include <Core/SIMD/Backends/X86/SIRSIMDSSE41.h>
#include <Core/SIMD/Backends/X86/SIRSIMDSSE42.h>
#include <Core/SIMD/Backends/X86/SIRSIMDAVX.h>
#include <Core/SIMD/Backends/X86/SIRSIMDAVX2.h>
#include <Core/SIMD/Backends/X86/SIRSIMDPOPCNT.h>
#include <Core/SIMD/Backends/X86/SIRSIMDBMI2.h>
#include <Core/SIMD/Backends/X86/SIRSIMDAVX512Count.h>
#endif

// ISA capabilities are independent. Select concrete objects once, retaining
// separate routes only where a specialized instruction set changes a kernel.
struct SIRSIMDDispatch
{
	SIRSIMDCapabilities capabilities{};
	SIRSIMDKernelTable *pGeneral{};
	SIRSIMDKernelTable *pPacking{};
	SIRSIMDKernelTable *pBitManipulation{};
	SIRSIMDKernelTable *pFindU32{};
	SIRSIMDKernelTable *pCountBits{};
	SIRSIMDKernelTable *pSumFloat{};
	SIRSIMDKernelTable *pCRC32{};
	SIRSIMDKernelTable *pPopcnt{};
	SIRSIMDKernelTable *pAVX512{};
	SIRSIMDKernelTable *pMath{};
};

static SIRSIMDScalar& getScalar( void ) noexcept
{
	static SIRSIMDScalar scalar;
	return scalar;
}

static bool supports( uint64_t nFeatures, SIRCPUFeature eFeature ) noexcept
{
	return ( nFeatures & ( uint64_t )eFeature ) != 0;
}

static SIRSIMDDispatch createDispatch( void ) noexcept
{
	SIRSIMDDispatch state{};
	SIRCPUInfoData cpu{};
	if ( SIRCPUInfo::queryFeatures( &cpu ) ) {
		state.capabilities.eCPUFeatures = cpu.nFeatures;
	}
	const uint64_t nFlags = state.capabilities.eCPUFeatures;
	state.capabilities.bSSE2 = supports( nFlags, SIRCPUFeature::CpuFeatureSse2 );
	state.capabilities.bSSE3 = supports( nFlags, SIRCPUFeature::CpuFeatureSse3 );
	state.capabilities.bSSSE3 = supports( nFlags, SIRCPUFeature::CpuFeatureSsse3 );
	state.capabilities.bSSE41 = supports( nFlags, SIRCPUFeature::CpuFeatureSse41 );
	state.capabilities.bSSE42 = supports( nFlags, SIRCPUFeature::CpuFeatureSse42 );
	state.capabilities.bAVX = supports( nFlags, SIRCPUFeature::CpuFeatureAvx );
	state.capabilities.bAVX2 = supports( nFlags, SIRCPUFeature::CpuFeatureAvx2 );
	state.capabilities.bNEON = supports( nFlags, SIRCPUFeature::CpuFeatureNeon );

	state.pGeneral = &getScalar();
	state.pFindU32 = state.pGeneral;
	state.pPacking = state.pGeneral;
	state.pBitManipulation = state.pGeneral;
	state.pCountBits = state.pGeneral;
	state.pSumFloat = state.pGeneral;
	state.pCRC32 = state.pGeneral;
	state.pMath = state.pGeneral;

#if SIR_SIMD_X86
	if ( state.capabilities.bSSE2 ) {
		static SIRSIMDSSE2 backend;
		state.pGeneral = &backend;
		state.pFindU32 = &backend;
		state.pCountBits = &backend;
		state.pMath = &backend;
	}
	if ( state.capabilities.bSSE3 ) {
		static SIRSIMDSSE3 backend;
		state.pSumFloat = &backend;
	}
	if ( state.capabilities.bSSSE3 ) {
		static SIRSIMDSSSE3 backend;
		state.pCountBits = &backend;
		state.pPacking = &backend;
	}
	if ( state.capabilities.bSSE41 ) {
		static SIRSIMDSSE41 backend;
		state.pFindU32 = &backend;
	}
	if ( state.capabilities.bSSE42 ) {
		static SIRSIMDSSE42 backend;
		state.pCRC32 = &backend;
	}
	if ( state.capabilities.bAVX ) {
		static SIRSIMDAVX backend;
		state.pSumFloat = &backend;
	}
	if ( state.capabilities.bAVX2 ) {
		static SIRSIMDAVX2 backend;
		state.pGeneral = &backend;
		state.pPacking = &backend;
		state.pFindU32 = &backend;
		state.pCountBits = &backend;
		state.pMath = &backend;
	}
#if defined( __x86_64__ ) || defined( _M_X64 )
	if ( supports( nFlags, SIRCPUFeature::CpuFeatureBmi2 ) ) {
		static SIRSIMDBMI2 backend;
		state.pBitManipulation = &backend;
	}
#endif
	if ( supports( nFlags, SIRCPUFeature::CpuFeaturePopcnt ) ) {
		static SIRSIMDPOPCNT backend;
		state.pPopcnt = &backend;
		state.pCountBits = &backend;
	}
#if defined( SIR_ENABLE_AVX512_BITCOUNT ) && SIR_ENABLE_AVX512_BITCOUNT
	if ( supports( nFlags, SIRCPUFeature::CpuFeatureAvx512Vpopcntdq ) ) {
		static SIRSIMDAVX512Count backend;
		state.pAVX512 = &backend;
	}
#endif
#endif
#if SIR_SIMD_ARM64
	if ( state.capabilities.bNEON ) {
		static SIRSIMDNEON backend;
		state.pGeneral = &backend;
		state.pCountBits = &backend;
	}
#endif
	return state;
}

static const SIRSIMDDispatch& getDispatch( void ) noexcept
{
	static const SIRSIMDDispatch s_Dispatch = createDispatch();
	return s_Dispatch;
}

SIRSIMDKernelTable& SIRSIMD::getKernels( void ) noexcept
{
	return *getDispatch().pGeneral;
}

SIRSIMDKernelTable& SIRSIMD::getSearchKernels( void ) noexcept
{
	return *getDispatch().pFindU32;
}

SIRSIMDKernelTable& SIRSIMD::getPackingKernels( void ) noexcept
{
	return *getDispatch().pPacking;
}

SIRSIMDKernelTable& SIRSIMD::getBitManipulationKernels( void ) noexcept
{
	return *getDispatch().pBitManipulation;
}

SIRSIMDKernelTable& SIRSIMD::getCountKernels( uint32_t nWords ) noexcept
{
	const SIRSIMDDispatch& rDispatch = getDispatch();
	if ( nWords >= 64 && rDispatch.pAVX512 != nullptr ) {
		return *rDispatch.pAVX512;
	}
	if ( nWords >= 256 && rDispatch.capabilities.bAVX2 ) {
		return *rDispatch.pGeneral;
	}
	return *rDispatch.pCountBits;
}

SIRSIMDKernelTable& SIRSIMD::getIntersectionKernels( uint32_t nWords ) noexcept
{
	const SIRSIMDDispatch& rDispatch = getDispatch();
	if ( nWords >= 64 && rDispatch.pAVX512 != nullptr ) {
		return *rDispatch.pAVX512;
	}
	if ( nWords < 256 && rDispatch.pPopcnt != nullptr ) {
		return *rDispatch.pPopcnt;
	}
	return rDispatch.capabilities.bAVX2 ? *rDispatch.pGeneral : *rDispatch.pCountBits;
}

void SIRSIMD::initialize( void ) noexcept
{
	( void )getDispatch();
}

SIRSIMDCapabilities SIRSIMD::getCapabilities( void ) noexcept
{
	return getDispatch().capabilities;
}

SIRSIMDBackend SIRSIMD::getSelectedBackend( SIRSIMDKernel eKernel ) noexcept
{
	if ( ( uint32_t )eKernel >= ( uint32_t )SIRSIMDKernel::Count ) {
		return SIRSIMDBackend::Scalar;
	}
	const SIRSIMDDispatch& rDispatch = getDispatch();
	switch ( eKernel ) {
	case SIRSIMDKernel::FindU32:
		return rDispatch.pFindU32->getBackend();
	case SIRSIMDKernel::CountSetBits:
		return rDispatch.pCountBits->getBackend();
	case SIRSIMDKernel::SumFloat32:
		return rDispatch.pSumFloat->getBackend();
	case SIRSIMDKernel::CRC32C:
		return rDispatch.pCRC32->getBackend();
	case SIRSIMDKernel::CountIntersection:
		return getIntersectionKernels( 0 ).getBackend();
	default:
		return rDispatch.pGeneral->getBackend();
	}
}

SIRSIMDKernelTable& SIRSIMD::getSumKernels( void ) noexcept
{
	return *getDispatch().pSumFloat;
}

SIRSIMDKernelTable& SIRSIMD::getCRCKernels( void ) noexcept
{
	return *getDispatch().pCRC32;
}

SIRSIMDKernelTable& SIRSIMD::getMathKernels( void ) noexcept
{
	return *getDispatch().pMath;
}
