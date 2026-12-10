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

#ifndef __SIR_LANG_TYPE_SYSTEM_H__
#define __SIR_LANG_TYPE_SYSTEM_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Scripting/Language/SIRLangSignatures.h>

constexpr uint32_t SIR_LANG_ABI_REVISION = 1;
constexpr uint32_t SIR_LANG_MAX_TYPE_ARGUMENTS = 8;

enum class SIRLangTypeCategory : uint8_t
{
	LangTypeScalar = 0,
	LangTypeNominal,
	LangTypeArray,
	LangTypeStackList,
	LangTypeSlice,
	LangTypeOption,
	LangTypeResult,
	LangTypeVariant,
	LangTypeHandle,
	LangTypeVector
};

enum class SIRLangTypeError : uint8_t
{
	LangTypeOk = 0,
	LangTypeInvalid,
	LangTypeCapacity,
	LangTypeDuplicateId,
	LangTypeMissingArgument,
	LangTypeInvalidArgument,
	LangTypeOverflow,
	LangTypeUnsupportedLayout
};

enum class SIRLangTypeFlags : uint32_t
{
	LangTypeFlagPlainValue = 1U,
	LangTypeFlagBorrowed = 2U,
	LangTypeFlagSerializable = 4U,
	LangTypeFlagRuntimeOwned = 8U
};

struct SIRLangTypeDescriptor
{
	uint64_t nTypeId;
	uint64_t nSchemaId;
	uint32_t nBytes;
	uint32_t nAlignment;
	uint32_t nFlags;
	uint32_t nCapacity;
	uint32_t szArgumentTypes[SIR_LANG_MAX_TYPE_ARGUMENTS];
	uint8_t nArgumentCount;
	SIRLangTypeCategory eCategory;
	SIRLangValueKind eScalar;
};

struct SIRLangNominalLayout
{
	uint64_t nSchemaId;
	uint32_t nBytes;
	uint32_t nAlignment;
};

struct SIRLangTypeArguments
{
	const uint32_t *pTypes;
	uint32_t nCount;
	uint32_t nCapacity;
};

struct SIRLangTypeTable
{
	SIRLangTypeDescriptor *pTypes;
	uint32_t nCapacity;
	uint32_t nCount;
	uint64_t nModuleId;
};

// Identifiers use a versioned, domain-separated stable encoding. Nominal
// type IDs include the host-authored schema identity, never source offsets.
uint64_t SIRLangStableTypeId( uint64_t nModuleId, uint64_t nSchemaId, uint32_t nRevision ) noexcept;
SIRLangTypeError SIRLangRegisterScalar( SIRLangTypeTable *pTable, SIRLangValueKind eScalar, uint32_t *pIndex ) noexcept;
SIRLangTypeError SIRLangRegisterNominal( SIRLangTypeTable *pTable, const SIRLangNominalLayout& layout, uint32_t *pIndex ) noexcept;
SIRLangTypeError SIRLangConstructType(
	SIRLangTypeTable *pTable,
	SIRLangTypeCategory eCategory,
	const SIRLangTypeArguments& arguments,
	uint32_t *pIndex
) noexcept;
bool SIRLangSameType( const SIRLangTypeTable *pTable, uint32_t iFirst, uint32_t iSecond ) noexcept;
const SIRLangTypeDescriptor *SIRLangGetType( const SIRLangTypeTable *pTable, uint32_t iType ) noexcept;

#endif // __SIR_LANG_TYPE_SYSTEM_H__
