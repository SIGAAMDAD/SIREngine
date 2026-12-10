// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#ifndef __SIR_SPECIAL_MEMBERS_H__
#define __SIR_SPECIAL_MEMBERS_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

template <bool bEnabled> struct SIRCopyConstructControl {};
template <> struct SIRCopyConstructControl<false>
{
	SIRCopyConstructControl( void ) = default;
	SIRCopyConstructControl( const SIRCopyConstructControl& ) = delete;
	SIRCopyConstructControl( SIRCopyConstructControl&& ) = default;
	SIRCopyConstructControl& operator=( const SIRCopyConstructControl& ) = default;
	SIRCopyConstructControl& operator=( SIRCopyConstructControl&& ) = default;
};
template <bool bEnabled> struct SIRCopyAssignControl {};
template <> struct SIRCopyAssignControl<false>
{
	SIRCopyAssignControl( void ) = default;
	SIRCopyAssignControl( const SIRCopyAssignControl& ) = default;
	SIRCopyAssignControl( SIRCopyAssignControl&& ) = default;
	SIRCopyAssignControl& operator=( const SIRCopyAssignControl& ) = delete;
	SIRCopyAssignControl& operator=( SIRCopyAssignControl&& ) = default;
};
template <bool bEnabled> struct SIRMoveConstructControl {};
template <> struct SIRMoveConstructControl<false>
{
	SIRMoveConstructControl( void ) = default;
	SIRMoveConstructControl( const SIRMoveConstructControl& ) = default;
	SIRMoveConstructControl( SIRMoveConstructControl&& ) = delete;
	SIRMoveConstructControl& operator=( const SIRMoveConstructControl& ) = default;
	SIRMoveConstructControl& operator=( SIRMoveConstructControl&& ) = default;
};
template <bool bEnabled> struct SIRMoveAssignControl {};
template <> struct SIRMoveAssignControl<false>
{
	SIRMoveAssignControl( void ) = default;
	SIRMoveAssignControl( const SIRMoveAssignControl& ) = default;
	SIRMoveAssignControl( SIRMoveAssignControl&& ) = default;
	SIRMoveAssignControl& operator=( const SIRMoveAssignControl& ) = default;
	SIRMoveAssignControl& operator=( SIRMoveAssignControl&& ) = delete;
};
#endif
