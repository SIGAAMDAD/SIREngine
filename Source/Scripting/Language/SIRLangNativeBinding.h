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

#ifndef __SIR_LANG_NATIVE_BINDING_H__
#define __SIR_LANG_NATIVE_BINDING_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Scripting/Core/SIRScriptBindingRegistry.h>
#include <Scripting/Language/SIRLangGraphVM.h>

struct SIRLangNativeBindingContext
{
	const SIRScriptBindingRegistry *pRegistry;
	uint64_t nBindingDigest;
	uint32_t nOwnerLane;
};

// This callback can be passed directly to SIRLangGraphVMBackend::pNativeCall.
// The immutable published registry remains the sole native binding authority.
// Invocation uses canonical value frames; no VM pointers enter the host ABI.
SIRLangVMError SIRLangInvokeNativeBinding( const SIRLangVMCall& call, SIRLangVMValue *pResult, void *pUser ) noexcept;

#endif // __SIR_LANG_NATIVE_BINDING_H__
