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

#ifndef __SIR_SIMD_H__
#define __SIR_SIMD_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/SIMD/Backends/SIRSIMDBackends.h>
#include <stdint.h>

class SIRSIMD final
{
public:
	SIRSIMD( void ) = delete;
	SIRSIMD( const SIRSIMD& ) = delete;
	SIRSIMD& operator=( const SIRSIMD& ) = delete;

	static void initialize( void ) noexcept;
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
	static SIRSIMDKernelTable& getMathKernels( void ) noexcept;
};

#endif // __SIR_SIMD_H__
