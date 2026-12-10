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

#ifndef __SIR_INTEGER_VECTORS_H__
#define __SIR_INTEGER_VECTORS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Math/Vectors/SIRVecBase.h>

#define SIR_DECLARE_INTEGER_VECTOR( VectorName, ComponentType, Dimension ) \
	struct VectorName : SIRVecBase<ComponentType, Dimension, VectorName> \
	{ \
		using Base = SIRVecBase<ComponentType, Dimension, VectorName>; \
		using Base::Base; \
		constexpr VectorName() noexcept = default; \
		constexpr VectorName( const VectorName& ) noexcept = default; \
		VectorName& operator=( const VectorName& ) noexcept = default; \
		~VectorName() noexcept = default; \
	}; \
	static_assert( sizeof( VectorName ) == sizeof( ComponentType ) * Dimension, #VectorName " must remain tightly packed." ); \
	static_assert( std::is_standard_layout<VectorName>::value, #VectorName " must preserve standard layout." )

SIR_DECLARE_INTEGER_VECTOR( SIRiVec2, int32_t, 2 );
SIR_DECLARE_INTEGER_VECTOR( SIRiVec3, int32_t, 3 );
SIR_DECLARE_INTEGER_VECTOR( SIRiVec4, int32_t, 4 );

SIR_DECLARE_INTEGER_VECTOR( SIRuVec2, uint32_t, 2 );
SIR_DECLARE_INTEGER_VECTOR( SIRuVec3, uint32_t, 3 );
SIR_DECLARE_INTEGER_VECTOR( SIRuVec4, uint32_t, 4 );

SIR_DECLARE_INTEGER_VECTOR( SIRi16Vec2, int16_t, 2 );
SIR_DECLARE_INTEGER_VECTOR( SIRi16Vec3, int16_t, 3 );
SIR_DECLARE_INTEGER_VECTOR( SIRi16Vec4, int16_t, 4 );

SIR_DECLARE_INTEGER_VECTOR( SIRu16Vec2, uint16_t, 2 );
SIR_DECLARE_INTEGER_VECTOR( SIRu16Vec3, uint16_t, 3 );
SIR_DECLARE_INTEGER_VECTOR( SIRu16Vec4, uint16_t, 4 );

SIR_DECLARE_INTEGER_VECTOR( SIRi8Vec2, int8_t, 2 );
SIR_DECLARE_INTEGER_VECTOR( SIRi8Vec3, int8_t, 3 );
SIR_DECLARE_INTEGER_VECTOR( SIRi8Vec4, int8_t, 4 );

SIR_DECLARE_INTEGER_VECTOR( SIRu8Vec2, uint8_t, 2 );
SIR_DECLARE_INTEGER_VECTOR( SIRu8Vec3, uint8_t, 3 );
SIR_DECLARE_INTEGER_VECTOR( SIRu8Vec4, uint8_t, 4 );

#undef SIR_DECLARE_INTEGER_VECTOR

#endif // __SIR_INTEGER_VECTORS_H__
