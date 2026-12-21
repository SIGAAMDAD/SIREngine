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

#ifndef __SIR_BVH_COMPAT_H__
#define __SIR_BVH_COMPAT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// Compatibility umbrella. Legacy includes of individual BVH headers continue
// to work; new code should include the consolidated public headers instead:
// BVHTypes.h, BVHLinear.h, BVHPaged.h, BVHBuild.h, BVHQuery.h, BVHRefit.h,
// BVHCursor.h, BVHPairQuery.h, and SIRBVHTree.h.

#include <Core/Math/BVH/SIRBVH.h>
#include <Core/Math/BVH/SIRBVHBuilder.h>
#include <Core/Math/BVH/SIRBVHTraversal.h>
#include <Core/Math/BVH/SIRBVHPage.h>
#include <Core/Math/BVH/SIRBVHPageBuilder.h>
#include <Core/Math/BVH/SIRBVHQuery.h>
#include <Core/Math/BVH/SIRBVHCursor.h>
#include <Core/Math/BVH/SIRBVHRestart.h>
#include <Core/Math/BVH/SIRBVHPairs.h>
#include <Core/Math/BVH/SIRBVHRefit.h>
#include <Core/Math/BVH/SIRBVHUpdate.h>
#include <Core/Math/BVH/SIRBVHDirtyRefit.h>
#include <Core/Math/BVH/SIRBVHLinear.h>
#include <Core/Math/BVH/SIRBVHTree.h>

#endif // __SIR_BVH_COMPAT_H__
