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

#include <Scripting/Language/SIRLangTypeSystem.h>
#include <limits.h>
#include <string.h>

static uint64_t sirLangHashWord( uint64_t nSeed, uint64_t nWord ) noexcept
{
	for ( uint32_t iByte = 0; iByte < 8; ++iByte ) {
		nSeed ^= ( nWord >> ( iByte * 8 ) ) & 255U;
		nSeed *= UINT64_C( 1099511628211 );
	}
	return nSeed;
}

uint64_t SIRLangStableTypeId( uint64_t nModuleId, uint64_t nSchemaId, uint32_t nRevision ) noexcept
{
	uint64_t nHash = UINT64_C( 14695981039346656037 );
	nHash = sirLangHashWord( nHash, UINT64_C( 0x5349524c54595045 ) );
	nHash = sirLangHashWord( nHash, nModuleId );
	nHash = sirLangHashWord( nHash, nSchemaId );
	nHash = sirLangHashWord( nHash, nRevision );
	return nHash == 0 ? 1 : nHash;
}

static bool sirLangValidAlignment( uint32_t nAlignment ) noexcept
{
	return nAlignment > 0 && nAlignment <= 64 && ( nAlignment & ( nAlignment - 1 ) ) == 0;
}

static SIRLangTypeError sirLangAddType( SIRLangTypeTable *pTable, const SIRLangTypeDescriptor& descriptor, uint32_t *pIndex ) noexcept
{
	if ( pTable == nullptr || pIndex == nullptr || pTable->pTypes == nullptr ) {
		return SIRLangTypeError::LangTypeInvalid;
	}
	for ( uint32_t iType = 0; iType < pTable->nCount; ++iType ) {
		if ( pTable->pTypes[iType].nTypeId == descriptor.nTypeId ) {
			if ( memcmp( &pTable->pTypes[iType], &descriptor, sizeof( descriptor ) ) == 0 ) {
				*pIndex = iType;
				return SIRLangTypeError::LangTypeOk;
			}
			return SIRLangTypeError::LangTypeDuplicateId;
		}
	}
	if ( pTable->nCount >= pTable->nCapacity ) {
		return SIRLangTypeError::LangTypeCapacity;
	}
	*pIndex = pTable->nCount;
	pTable->pTypes[pTable->nCount++] = descriptor;
	return SIRLangTypeError::LangTypeOk;
}

SIRLangTypeError SIRLangRegisterScalar( SIRLangTypeTable *pTable, SIRLangValueKind eScalar, uint32_t *pIndex ) noexcept
{
	if ( eScalar <= SIRLangValueKind::LangValueUnknown || eScalar >= SIRLangValueKind::LangValueOther ) {
		return SIRLangTypeError::LangTypeInvalid;
	}
	uint32_t nBytes = 0;
	switch ( eScalar ) {
	case SIRLangValueKind::LangValueVoid:
		nBytes = 0;
		break;
	case SIRLangValueKind::LangValueBool:
	case SIRLangValueKind::LangValueI8:
	case SIRLangValueKind::LangValueU8:
		nBytes = 1;
		break;
	case SIRLangValueKind::LangValueI16:
	case SIRLangValueKind::LangValueU16:
	case SIRLangValueKind::LangValueF16:
		nBytes = 2;
		break;
	case SIRLangValueKind::LangValueI32:
	case SIRLangValueKind::LangValueU32:
	case SIRLangValueKind::LangValueF32:
		nBytes = 4;
		break;
	case SIRLangValueKind::LangValueI64:
	case SIRLangValueKind::LangValueU64:
	case SIRLangValueKind::LangValueF64:
	case SIRLangValueKind::LangValueAtom:
		nBytes = 8;
		break;
	default:
		return SIRLangTypeError::LangTypeInvalid;
	}
	SIRLangTypeDescriptor descriptor{};
	descriptor.nTypeId = SIRLangStableTypeId( 0, static_cast<uint64_t>( eScalar ), SIR_LANG_ABI_REVISION );
	descriptor.nBytes = nBytes;
	descriptor.nAlignment = nBytes == 0 ? 1 : nBytes;
	descriptor.nFlags = static_cast<uint32_t>( SIRLangTypeFlags::LangTypeFlagPlainValue ) | static_cast<uint32_t>( SIRLangTypeFlags::LangTypeFlagSerializable );
	descriptor.eCategory = SIRLangTypeCategory::LangTypeScalar;
	descriptor.eScalar = eScalar;
	return sirLangAddType( pTable, descriptor, pIndex );
}

SIRLangTypeError SIRLangRegisterNominal( SIRLangTypeTable *pTable, const SIRLangNominalLayout& layout, uint32_t *pIndex ) noexcept
{
	const uint64_t nSchemaId = layout.nSchemaId;
	const uint32_t nBytes = layout.nBytes;
	const uint32_t nAlignment = layout.nAlignment;
	if ( pTable == nullptr || nSchemaId == 0 || !sirLangValidAlignment( nAlignment ) || nBytes % nAlignment != 0 ) {
		return SIRLangTypeError::LangTypeInvalid;
	}
	SIRLangTypeDescriptor descriptor{};
	descriptor.nTypeId = SIRLangStableTypeId( pTable->nModuleId, nSchemaId, SIR_LANG_ABI_REVISION );
	descriptor.nSchemaId = nSchemaId;
	descriptor.nBytes = nBytes;
	descriptor.nAlignment = nAlignment;
	descriptor.nFlags = static_cast<uint32_t>( SIRLangTypeFlags::LangTypeFlagPlainValue ) | static_cast<uint32_t>( SIRLangTypeFlags::LangTypeFlagSerializable );
	descriptor.eCategory = SIRLangTypeCategory::LangTypeNominal;
	descriptor.eScalar = SIRLangValueKind::LangValueOther;
	return sirLangAddType( pTable, descriptor, pIndex );
}

static bool sirLangValidArity( SIRLangTypeCategory eCategory, uint32_t nArguments ) noexcept
{
	switch ( eCategory ) {
	case SIRLangTypeCategory::LangTypeArray:
	case SIRLangTypeCategory::LangTypeStackList:
	case SIRLangTypeCategory::LangTypeSlice:
	case SIRLangTypeCategory::LangTypeOption:
	case SIRLangTypeCategory::LangTypeHandle:
	case SIRLangTypeCategory::LangTypeVector:
		return nArguments == 1;
	case SIRLangTypeCategory::LangTypeResult:
		return nArguments == 2;
	case SIRLangTypeCategory::LangTypeVariant:
		return nArguments >= 2 && nArguments <= SIR_LANG_MAX_TYPE_ARGUMENTS;
	default:
		return false;
	}
}

static bool sirLangMulFits( uint32_t nFirst, uint32_t nSecond, uint32_t *pResult ) noexcept
{
	if ( nSecond && nFirst > UINT32_MAX / nSecond ) {
		return false;
	}
	*pResult = nFirst * nSecond;
	return true;
}

static bool sirLangRoundUp( uint32_t nBytes, uint32_t nAlignment, uint32_t *pResult ) noexcept
{
	if ( nAlignment == 0 || nBytes > UINT32_MAX - ( nAlignment - 1 ) ) {
		return false;
	}
	*pResult = ( nBytes + nAlignment - 1 ) & ~( nAlignment - 1 );
	return true;
}

SIRLangTypeError SIRLangConstructType(
	SIRLangTypeTable *pTable,
	SIRLangTypeCategory eCategory,
	const SIRLangTypeArguments& arguments,
	uint32_t *pIndex
) noexcept
{
	const uint32_t *pArguments = arguments.pTypes;
	const uint32_t nArguments = arguments.nCount;
	const uint32_t nCapacity = arguments.nCapacity;
	if ( pTable == nullptr || pTable->pTypes == nullptr || pArguments == nullptr || pIndex == nullptr || nArguments == 0 ||
		 nArguments > SIR_LANG_MAX_TYPE_ARGUMENTS || !sirLangValidArity( eCategory, nArguments ) ) {
		return SIRLangTypeError::LangTypeInvalidArgument;
	}
	SIRLangTypeDescriptor descriptor{};
	descriptor.eCategory = eCategory;
	descriptor.eScalar = SIRLangValueKind::LangValueOther;
	descriptor.nArgumentCount = static_cast<uint8_t>( nArguments );
	descriptor.nCapacity = nCapacity;
	descriptor.nAlignment = 1;
	uint32_t nMaxSize = 0;
	for ( uint32_t iArgument = 0; iArgument < nArguments; ++iArgument ) {
		if ( pArguments[iArgument] >= pTable->nCount ) {
			return SIRLangTypeError::LangTypeMissingArgument;
		}
		const SIRLangTypeDescriptor& argument = pTable->pTypes[pArguments[iArgument]];
		if ( argument.eScalar == SIRLangValueKind::LangValueVoid || argument.nBytes == 0 ||
			 ( argument.nFlags & static_cast<uint32_t>( SIRLangTypeFlags::LangTypeFlagBorrowed ) ) ) {
			return SIRLangTypeError::LangTypeInvalidArgument;
		}
		descriptor.szArgumentTypes[iArgument] = pArguments[iArgument];
		if ( argument.nAlignment > descriptor.nAlignment ) {
			descriptor.nAlignment = argument.nAlignment;
		}
		if ( argument.nBytes > nMaxSize ) {
			nMaxSize = argument.nBytes;
		}
	}
	const SIRLangTypeDescriptor& first = pTable->pTypes[pArguments[0]];
	switch ( eCategory ) {
	case SIRLangTypeCategory::LangTypeArray:
	case SIRLangTypeCategory::LangTypeVector:
		if ( nCapacity == 0 || !sirLangMulFits( first.nBytes, nCapacity, &descriptor.nBytes ) ) {
			return SIRLangTypeError::LangTypeOverflow;
		}
		descriptor.nFlags =
			static_cast<uint32_t>( SIRLangTypeFlags::LangTypeFlagPlainValue ) | static_cast<uint32_t>( SIRLangTypeFlags::LangTypeFlagSerializable );
		break;
	case SIRLangTypeCategory::LangTypeStackList:
		if ( nCapacity == 0 || !sirLangMulFits( first.nBytes, nCapacity, &descriptor.nBytes ) || descriptor.nBytes > UINT32_MAX - 4 ) {
			return SIRLangTypeError::LangTypeOverflow;
		}
		descriptor.nBytes += 4;
		descriptor.nFlags = static_cast<uint32_t>( SIRLangTypeFlags::LangTypeFlagPlainValue );
		break;
	case SIRLangTypeCategory::LangTypeSlice:
		descriptor.nBytes = 16;
		descriptor.nAlignment = 8;
		descriptor.nFlags = static_cast<uint32_t>( SIRLangTypeFlags::LangTypeFlagBorrowed );
		break;
	case SIRLangTypeCategory::LangTypeHandle:
		descriptor.nBytes = 16;
		descriptor.nAlignment = 8;
		descriptor.nFlags =
			static_cast<uint32_t>( SIRLangTypeFlags::LangTypeFlagPlainValue ) | static_cast<uint32_t>( SIRLangTypeFlags::LangTypeFlagSerializable );
		break;
	case SIRLangTypeCategory::LangTypeOption:
	case SIRLangTypeCategory::LangTypeResult:
	case SIRLangTypeCategory::LangTypeVariant:
		if ( !sirLangRoundUp( nMaxSize, descriptor.nAlignment, &descriptor.nBytes ) || descriptor.nBytes > UINT32_MAX - descriptor.nAlignment ) {
			return SIRLangTypeError::LangTypeOverflow;
		}
		descriptor.nBytes += descriptor.nAlignment;
		descriptor.nFlags =
			static_cast<uint32_t>( SIRLangTypeFlags::LangTypeFlagPlainValue ) | static_cast<uint32_t>( SIRLangTypeFlags::LangTypeFlagSerializable );
		break;
	default:
		return SIRLangTypeError::LangTypeInvalidArgument;
	}
	uint32_t nAligned = 0;
	if ( !sirLangRoundUp( descriptor.nBytes, descriptor.nAlignment, &nAligned ) ) {
		return SIRLangTypeError::LangTypeOverflow;
	}
	descriptor.nBytes = nAligned;
	uint64_t nHash = SIRLangStableTypeId( 0, static_cast<uint64_t>( eCategory ), SIR_LANG_ABI_REVISION );
	nHash = sirLangHashWord( nHash, nCapacity );
	for ( uint32_t iArgument = 0; iArgument < nArguments; ++iArgument ) {
		nHash = sirLangHashWord( nHash, pTable->pTypes[pArguments[iArgument]].nTypeId );
	}
	descriptor.nTypeId = nHash;
	return sirLangAddType( pTable, descriptor, pIndex );
}

bool SIRLangSameType( const SIRLangTypeTable *pTable, uint32_t iFirst, uint32_t iSecond ) noexcept
{
	if ( pTable == nullptr || pTable->pTypes == nullptr || iFirst >= pTable->nCount || iSecond >= pTable->nCount ) {
		return false;
	}
	return pTable->pTypes[iFirst].nTypeId == pTable->pTypes[iSecond].nTypeId;
}

const SIRLangTypeDescriptor *SIRLangGetType( const SIRLangTypeTable *pTable, uint32_t iType ) noexcept
{
	if ( pTable == nullptr || pTable->pTypes == nullptr || iType >= pTable->nCount ) {
		return nullptr;
	}
	return &pTable->pTypes[iType];
}
