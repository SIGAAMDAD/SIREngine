/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_BVH_DETAIL_PAGE_FORMAT_H__
#define __SIR_BVH_DETAIL_PAGE_FORMAT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Math/BVH/SIRBVHPage.h>

// Internal quantized page layout, encoders/decoders, and reference format.
// These types and functions are format/layout boundaries; they are re-exported
// through SIRBVHPage.h for backward compatibility. New code should depend on
// the public BVHPaged.h surface instead.

#endif // __SIR_BVH_DETAIL_PAGE_FORMAT_H__
