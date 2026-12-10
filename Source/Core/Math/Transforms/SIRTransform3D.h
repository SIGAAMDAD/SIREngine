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

#ifndef __SIR_TRANSFORM_3D_H__
#define __SIR_TRANSFORM_3D_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "Core/Math/Vectors/SIRVec3.h"
#include "Core/Math/Matrices/SIRMatrix4x4.h"

struct SIRTransform3D
{
	// Euler rotations are in radians and applied X, then Y, then Z.
	SIRVec3 position;
	SIRVec3 rotation;
	SIRVec3 scale;

	constexpr SIRTransform3D() noexcept
		: position(),
		  rotation(),
		  scale( 1.0f, 1.0f, 1.0f )
	{
	}

	constexpr SIRTransform3D( const SIRVec3& position, const SIRVec3& rotation, const SIRVec3& scale ) noexcept
		: position( position ),
		  rotation( rotation ),
		  scale( scale )
	{
	}

	SIRMatrix4x4 toMatrix() const noexcept
	{
		return SIRMatrix4x4::scaling( scale ) * SIRMatrix4x4::rotationX( rotation.x ) * SIRMatrix4x4::rotationY( rotation.y ) *
			   SIRMatrix4x4::rotationZ( rotation.z ) * SIRMatrix4x4::translation( position );
	}

	SIRVec3 transformPoint( const SIRVec3& point ) const noexcept
	{
		return toMatrix().transformPoint( point );
	}

	SIRVec3 transformVector( const SIRVec3& vector ) const noexcept
	{
		return toMatrix().transformVector( vector );
	}
};

#endif // __SIR_TRANSFORM_3D_H__
