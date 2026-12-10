// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#ifndef __SIR_POINTER_ACCESS_H__
#define __SIR_POINTER_ACCESS_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>
#include <stdlib.h>

template <typename Owner, typename T, bool Checked = false>
class SIRPointerAccess
{
public:
	T *operator->( void ) const noexcept
	{
		T *pObject = static_cast<const Owner&>( *this ).get();
		if constexpr ( Checked ) {
			if ( pObject == nullptr ) {
				SIR_CHECK( false );
			}
		}
		return pObject;
	}

	T& operator*( void ) const noexcept
	{
		return *operator->();
	}

private:
	friend Owner;
	constexpr SIRPointerAccess() noexcept = default;
	constexpr SIRPointerAccess( const SIRPointerAccess& ) noexcept = default;
	constexpr SIRPointerAccess& operator=( const SIRPointerAccess& ) noexcept = default;
	~SIRPointerAccess() = default;
};

#endif // __SIR_POINTER_ACCESS_H__
