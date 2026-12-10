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

#ifndef __SIR_MATH_H__
#define __SIR_MATH_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#define SIR_IS_POWER_OF_TWO( nValue ) ( ( nValue ) != 0 && ( ( ( nValue ) & ( ( nValue ) - 1 ) ) == 0 ) )

#define SIR_ALIGN_DOWN( nValue, nAlignment ) ( static_cast<uintptr_t>( nValue ) & ~( static_cast<uintptr_t>( nAlignment ) - 1u ) )

#define SIR_ALIGN_UP( nValue, nAlignment ) \
	( ( static_cast<uintptr_t>( nValue ) + static_cast<uintptr_t>( nAlignment ) - 1u ) & ~( static_cast<uintptr_t>( nAlignment ) - 1u ) )

#define SIR_ROUND_UP_MULTIPLE( nValue, nMultiple ) ( ( ( nValue ) / ( nMultiple ) + ( ( nValue ) % ( nMultiple ) != 0 ) ) * ( nMultiple ) )

#include <Core/Math/SIRScalarMath.h>
#include <Core/Math/Vectors/SIRVectorMath.h>
#include <Core/Math/SIRInterpolation.h>
#include <Core/Math/SIRQuaternion.h>
#include <Core/Math/Matrices/SIRMatrixMath.h>
#include <Core/Math/Matrices/SIRProjection.h>
#include <Core/Math/SIRPackedMath.h>
#include <Core/Math/SIRMathTraits.h>
#include <Core/Math/SIRMathConversions.h>
#include <Core/Math/SIRQuaternionMath.h>
#include <Core/Math/SIRCommonMath.h>
#include <Core/Math/Numerical/SIRLinearAlgebra.h>
#include <Core/Math/Matrices/SIRMatrixView.h>
#include <Core/Math/Vectors/SIRVectorView.h>
#include <Core/Math/Packing/SIRQuantization.h>
#include <Core/Math/Packing/SIRGeometryPacking.h>
#include <Core/Math/Packing/SIRPackedStream.h>
#include <Core/Math/SIRColor.h>
#include <Core/Math/Geometry/SIRIntersection.h>
#include <Core/Math/Geometry/SIRProjectedBounds.h>
#include <Core/Math/BVH/SIRBVHTraversal.h>
#include <Core/Math/BVH/SIRBVHPageBuilder.h>
#include <Core/Math/BVH/SIRBVHQuery.h>
#include <Core/Math/BVH/SIRBVHUpdate.h>
#include <Core/Math/BVH/SIRBVHDirtyRefit.h>
#include <Core/Math/BVH/SIRBVHCursor.h>
#include <Core/Math/BVH/SIRBVHRestart.h>
#include <Core/Math/BVH/SIRBVHLinear.h>
#include <Core/Math/BVH/SIRBVHPairs.h>
#include <Core/Math/Geometry/SIRAABB2D.h>
#include <Core/Math/Geometry/SIRRect2D.h>
#include <Core/Math/Geometry/SIRCircle.h>
#include <Core/Math/Geometry/SIRCapsule.h>
#include <Core/Math/Geometry/SIRCone.h>
#include <Core/Math/Geometry/SIRConvexHull.h>
#include <Core/Math/Geometry/SIRNormalCone.h>
#include <Core/Math/Spatial/SIRQuadtree.h>
#include <Core/Math/Spatial/SIRSpatialGrid.h>
#include <Core/Math/Interpolation/SIRBezierCurve.h>
#endif // __SIR_MATH_H__
