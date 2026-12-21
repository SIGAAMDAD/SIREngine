/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_GL_FACTORY_H__
#define __SIR_GL_FACTORY_H__

#include "Core/Strings/SIRFixedString.h"
#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

enum class SIRGLVendor : uint8_t
{
	Unknown,
	NVIDIA,
	AMD,
	Intel,
	Mesa,
	Microsoft,
	Qualcomm,
	ARM,
	Imagination,
	Apple,
	VMware
};

struct SIRGLDriverInfo
{
	SIRGLVendor eVendor = SIRGLVendor::Unknown;

	uint32_t nMajorVersion = 0U;
	uint32_t nMinorVersion = 0U;

	const char *pszVendor = nullptr;
	const char *pszRenderer = nullptr;
	const char *pszVersion = nullptr;
	const char *pszShadingLanguageVersion = nullptr;

	bool bIsSoftware : 1 = false;
};

class SIRGLFactory
{
};

#endif // __SIR_GL_FACTORY_H__
