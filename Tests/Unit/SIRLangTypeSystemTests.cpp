/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#include <Scripting/Language/SIRLangTypeSystem.h>
#include <assert.h>
#include <stdio.h>

static void testTypeIdentitiesAndLayout( void ) noexcept
{
	SIRLangTypeDescriptor szTypes[64] = {};
	SIRLangTypeTable table = { szTypes, 64, 0, 1234 };
	uint32_t iU16 = UINT32_MAX;
	uint32_t iU32 = UINT32_MAX;
	uint32_t iType = UINT32_MAX;
	assert( SIRLangRegisterScalar( &table, LangValueU16, &iU16 ) == LangTypeOk );
	assert( SIRLangRegisterScalar( &table, LangValueU32, &iU32 ) == LangTypeOk );
	assert( SIRLangRegisterScalar( &table, LangValueU16, &iType ) == LangTypeOk );
	assert( iType == iU16 );
	assert( table.nCount == 2 );
	assert( !SIRLangSameType( &table, iU16, iU32 ) );
	assert( SIRLangGetType( &table, iU16 )->nAlignment == 2 );
	assert( SIRLangRegisterNominal( &table, { 77, 32, 8 }, &iType ) == LangTypeOk );
	const uint64_t nRecordType = table.pTypes[iType].nTypeId;
	assert( nRecordType == SIRLangStableTypeId( 1234, 77, SIR_LANG_ABI_REVISION ) );
	assert( SIRLangRegisterNominal( &table, { 77, 16, 8 }, &iType ) == LangTypeDuplicateId );
	assert( SIRLangRegisterNominal( &table, { 77, 20, 8 }, &iType ) == LangTypeInvalid );
	const uint32_t szArgs[2] = { iU16, iU32 };
	assert( SIRLangConstructType( &table, LangTypeResult, { szArgs, 2, 0 }, &iType ) == LangTypeOk );
	assert( table.pTypes[iType].nBytes >= 8 );
	uint32_t iSecond = UINT32_MAX;
	assert( SIRLangConstructType( &table, LangTypeResult, { szArgs, 2, 0 }, &iSecond ) == LangTypeOk );
	assert( iSecond == iType );
	assert( SIRLangConstructType( &table, LangTypeStackList, { szArgs, 1, 10 }, &iSecond ) == LangTypeOk );
	assert( table.pTypes[iSecond].nBytes >= 24 );
	assert( SIRLangConstructType( &table, LangTypeSlice, { szArgs, 1, 0 }, &iSecond ) == LangTypeOk );
	assert( table.pTypes[iSecond].nFlags & LangTypeFlagBorrowed );
	const uint32_t iBorrowed = iSecond;
	assert( SIRLangConstructType( &table, LangTypeOption, { &iBorrowed, 1, 0 }, &iSecond ) == LangTypeInvalidArgument );
	assert( SIRLangConstructType( &table, LangTypeArray, { szArgs, 1, UINT32_MAX }, &iSecond ) == LangTypeOverflow );
	assert( SIRLangConstructType( &table, LangTypeOption, { szArgs, 2, 0 }, &iSecond ) == LangTypeInvalidArgument );
	assert( SIRLangConstructType( &table, LangTypeOption, { szArgs, 1, 0 }, &iSecond ) == LangTypeOk );
	assert( SIRLangRegisterScalar( nullptr, LangValueI8, &iSecond ) == LangTypeInvalid );
	assert( SIRLangRegisterScalar( &table, LangValueUnknown, &iSecond ) == LangTypeInvalid );
	assert( SIRLangGetType( &table, UINT32_MAX ) == nullptr );
}

int main( void )
{
	testTypeIdentitiesAndLayout();
	puts( "SIR-Lang canonical type system tests passed" );
	return 0;
}
