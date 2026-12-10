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

#ifndef __SIR_LANG_BYTECODE_H__
#define __SIR_LANG_BYTECODE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Scripting/Language/SIRLangLowering.h>

constexpr uint32_t SIR_LANG_BYTECODE_HEADER_BYTES = 96;
constexpr uint32_t SIR_LANG_BYTECODE_FUNCTION_BYTES = 32;
constexpr uint32_t SIR_LANG_BYTECODE_INSTRUCTION_BYTES = 32;
constexpr uint32_t SIR_LANG_BYTECODE_CAPABILITY_BYTES = 40;

// Stable, little-endian, alignment-independent program representation.
// SHA-256 is an integrity digest; authenticity remains a loader policy.
SIRLangVMError SIRLangEncodeGraphVM( const SIRLangCIRProgram *pProgram, uint8_t *pBytes, uint32_t nCapacity, uint32_t *pUsed ) noexcept;
SIRLangVMError SIRLangDecodeGraphVM( const uint8_t *pBytes, uint32_t nBytes, SIRLangCIRStorage *pStorage ) noexcept;

#endif // __SIR_LANG_BYTECODE_H__
