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

#ifndef __SIR_BVH_BUILD_H__
#define __SIR_BVH_BUILD_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Math/BVH/SIRBVHBuilder.h>
#include <Core/Math/BVH/SIRBVHPageBuilder.h>

// Linear and paged build implementation behind object methods. The object
// methods live in SIRBVHTree.h; this header consolidates the build
// implementation headers (binary SAH builder and page builder) behind a single
// public include.

#endif // __SIR_BVH_BUILD_H__
