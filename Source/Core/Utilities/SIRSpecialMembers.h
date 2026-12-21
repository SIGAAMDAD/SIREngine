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

#ifndef __SIR_SPECIALMEMBERS_H__
#define __SIR_SPECIALMEMBERS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

template <bool bEnabled>
struct SIRCopyConstructControl
{
};

template <>
struct SIRCopyConstructControl<false>
{
	SIRCopyConstructControl( void ) = default;
	SIRCopyConstructControl( const SIRCopyConstructControl& ) = delete;
	SIRCopyConstructControl( SIRCopyConstructControl&& ) = default;
	SIRCopyConstructControl& operator=( const SIRCopyConstructControl& ) = default;
	SIRCopyConstructControl& operator=( SIRCopyConstructControl&& ) = default;
};

template <bool bEnabled>
struct SIRCopyAssignControl
{
};

template <>
struct SIRCopyAssignControl<false>
{
	SIRCopyAssignControl( void ) = default;
	SIRCopyAssignControl( const SIRCopyAssignControl& ) = default;
	SIRCopyAssignControl( SIRCopyAssignControl&& ) = default;
	SIRCopyAssignControl& operator=( const SIRCopyAssignControl& ) = delete;
	SIRCopyAssignControl& operator=( SIRCopyAssignControl&& ) = default;
};

template <bool bEnabled>
struct SIRMoveConstructControl
{
};

template <>
struct SIRMoveConstructControl<false>
{
	SIRMoveConstructControl( void ) = default;
	SIRMoveConstructControl( const SIRMoveConstructControl& ) = default;
	SIRMoveConstructControl( SIRMoveConstructControl&& ) = delete;
	SIRMoveConstructControl& operator=( const SIRMoveConstructControl& ) = default;
	SIRMoveConstructControl& operator=( SIRMoveConstructControl&& ) = default;
};

template <bool bEnabled>
struct SIRMoveAssignControl
{
};

template <>
struct SIRMoveAssignControl<false>
{
	SIRMoveAssignControl( void ) = default;
	SIRMoveAssignControl( const SIRMoveAssignControl& ) = default;
	SIRMoveAssignControl( SIRMoveAssignControl&& ) = default;
	SIRMoveAssignControl& operator=( const SIRMoveAssignControl& ) = default;
	SIRMoveAssignControl& operator=( SIRMoveAssignControl&& ) = delete;
};
#endif // __SIR_SPECIALMEMBERS_H__
