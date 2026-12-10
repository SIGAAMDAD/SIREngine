// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_SIMD_H__
#define __SIR_SIMD_H__

#include <Core/SIMD/Backends/SIRSIMDBackends.h>
#include <Core/SIMD/SIRSIMDMathKernels.h>
#include <stdint.h>

class SIRSIMD final
{
public:
	SIRSIMD( void ) = delete;
	SIRSIMD( const SIRSIMD& ) = delete;
	SIRSIMD& operator=( const SIRSIMD& ) = delete;

	static void initialize( void ) noexcept;
	static const SIRSIMDMathKernelTable& getMathKernels( void ) noexcept;
	static SIRSIMDKernelTable& getKernels( void ) noexcept;
	static SIRSIMDKernelTable& getSearchKernels( void ) noexcept;
	static SIRSIMDKernelTable& getPackingKernels( void ) noexcept;
	static SIRSIMDKernelTable& getBitManipulationKernels( void ) noexcept;
	static SIRSIMDKernelTable& getCountKernels( uint32_t nWords ) noexcept;
	static SIRSIMDKernelTable& getIntersectionKernels( uint32_t nWords ) noexcept;
	static SIRSIMDCapabilities getCapabilities( void ) noexcept;
	// Reports the default backend; count selection may vary by range size.
	static SIRSIMDBackend getSelectedBackend( SIRSIMDKernel eKernel ) noexcept;

	static SIRSIMDKernelTable& getSumKernels( void ) noexcept;
	static SIRSIMDKernelTable& getCRCKernels( void ) noexcept;
};

#endif
