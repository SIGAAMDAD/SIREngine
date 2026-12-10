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

#include <Editor/Scene/SIREditorScalarCodec.h>

#include <assert.h>
#include <cmath>
#include <limits>
#include <string.h>

static void sirTestScalarRoundtrip( sirPropertyKind_t eKind, const char *pszSource ) noexcept
{
	SIRPropertyValue value = {};
	assert( sirEditorDecodeScalar( pszSource, strlen( pszSource ), eKind, &value ) == EditorScalarOk );
	size_t nEncoded = 0;
	assert( sirEditorEncodeScalar( value, nullptr, 0, &nEncoded ) == EditorScalarOk );
	char szResult[128] = {};
	assert( sirEditorEncodeScalar( value, szResult, sizeof( szResult ), &nEncoded ) == EditorScalarOk );
	assert( strlen( szResult ) == nEncoded );
	SIRPropertyValue decoded = {};
	assert( sirEditorDecodeScalar( szResult, nEncoded, eKind, &decoded ) == EditorScalarOk );
	assert( decoded.eKind == value.eKind && decoded.nPayload == value.nPayload );
}

int main( void )
{
	sirTestScalarRoundtrip( PropertyBool, "true" );
	sirTestScalarRoundtrip( PropertyBool, "false" );
	sirTestScalarRoundtrip( PropertyInt64, "-9223372036854775808" );
	sirTestScalarRoundtrip( PropertyInt64, "+9223372036854775807" );
	sirTestScalarRoundtrip( PropertyUint64, "18446744073709551615" );
	sirTestScalarRoundtrip( PropertyReal64, "0.12345678901234566" );
	sirTestScalarRoundtrip( PropertyReal64, "-2.5e-8" );
	sirTestScalarRoundtrip( PropertyReal64, "+2.125" );

	SIRPropertyValue value = {};
	assert( sirEditorDecodeScalar( "TRUE", 4, PropertyBool, &value ) == EditorScalarInvalidText );
	assert( sirEditorDecodeScalar( "true ", 5, PropertyBool, &value ) == EditorScalarInvalidText );
	assert( sirEditorDecodeScalar( "8x", 2, PropertyInt64, &value ) == EditorScalarInvalidText );
	assert( sirEditorDecodeScalar( "+-1", 3, PropertyInt64, &value ) == EditorScalarInvalidText );
	assert( sirEditorDecodeScalar( "+-1.5", 5, PropertyReal64, &value ) == EditorScalarInvalidText );
	assert( sirEditorDecodeScalar( "-1", 2, PropertyUint64, &value ) == EditorScalarInvalidText );
	assert( sirEditorDecodeScalar( "18446744073709551616", 20, PropertyUint64, &value ) == EditorScalarInvalidText );
	assert( sirEditorDecodeScalar( "1e999", 5, PropertyReal64, &value ) == EditorScalarInvalidText );
	assert( sirEditorDecodeScalar( "nan", 3, PropertyReal64, &value ) == EditorScalarInvalidText );
	assert( sirEditorDecodeScalar( "123", 3, PropertyStringAtom, &value ) == EditorScalarUnsupportedKind );
	assert( sirEditorDecodeScalar( nullptr, 3, PropertyInt64, &value ) == EditorScalarInvalidArgument );

	assert( sirEditorDecodeScalar( "2", 1, PropertyInt64, &value ) == EditorScalarOk );
	size_t nBytes = 0;
	char szOutput[16] = {};
	memset( szOutput, 0x56, sizeof( szOutput ) );
	assert( sirEditorEncodeScalar( value, szOutput, 1, &nBytes ) == EditorScalarOutOfCapacity );
	assert( szOutput[0] == 0x56 && nBytes == 1 );
	assert( sirEditorEncodeScalar( value, szOutput, 2, &nBytes ) == EditorScalarOk );
	assert( nBytes == 1 && szOutput[0] == '2' && szOutput[1] == '\0' );
	assert( sirEditorEncodeScalar( value, nullptr, 1, &nBytes ) == EditorScalarInvalidArgument );

	value.eKind = PropertyBool;
	value.nPayload = 2;

	assert( sirEditorEncodeScalar( value, szOutput, sizeof( szOutput ), &nBytes ) == EditorScalarInvalidArgument );
	value.eKind = PropertyReal64;
	const double fNan = std::numeric_limits<double>::quiet_NaN();
	memcpy( &value.nPayload, &fNan, sizeof( fNan ) );
	assert( sirEditorEncodeScalar( value, szOutput, sizeof( szOutput ), &nBytes ) == EditorScalarInvalidArgument );
	value.eKind = PropertyResourceId;
	assert( sirEditorEncodeScalar( value, szOutput, sizeof( szOutput ), &nBytes ) == EditorScalarUnsupportedKind );

	// Deterministic differential roundtrips cover 12,000 randomized 64-bit
	// integers and finite IEEE-754 payloads, including signed zero/subnormals.
	uint64_t nSeed = UINT64_C( 0x129532acf0e71234 );
	for ( uint32_t iCase = 0; iCase < 12000; ++iCase ) {
		nSeed ^= nSeed << 13;
		nSeed ^= nSeed >> 7;
		nSeed ^= nSeed << 17;
		const sirPropertyKind_t eKind = ( iCase % 3 == 0 )   ? PropertyInt64
		                                : ( iCase % 3 == 1 ) ? PropertyUint64
		                                                     : PropertyReal64;
		SIRPropertyValue original = {};
		original.eKind = eKind;
		original.nPayload = nSeed;
		if ( eKind == PropertyReal64 ) {
			double fFloat = 0;
			memcpy( &fFloat, &original.nPayload, sizeof( fFloat ) );
			if ( !std::isfinite( fFloat ) ) {
				continue;
			}
		}
		char szEncoded[128] = {};
		size_t nEncodedBytes = 0;
		assert( sirEditorEncodeScalar( original, szEncoded, sizeof( szEncoded ), &nEncodedBytes ) == EditorScalarOk );
		SIRPropertyValue parsed = {};
		assert( sirEditorDecodeScalar( szEncoded, nEncodedBytes, eKind, &parsed ) == EditorScalarOk );
		assert( parsed.eKind == original.eKind );
		assert( parsed.nPayload == original.nPayload );
	}
	assert( sirEditorDecodeScalar( "1.0.3", 5, PropertyReal64, &value ) == EditorScalarInvalidText );
	assert( sirEditorDecodeScalar( " 123", 4, PropertyInt64, &value ) == EditorScalarInvalidText );
	assert( sirEditorDecodeScalar( "-", 1, PropertyInt64, &value ) == EditorScalarInvalidText );
	assert( sirEditorDecodeScalar( "1e-10000", 8, PropertyReal64, &value ) == EditorScalarInvalidText );
	value.eKind = PropertyUint64;
	value.szReserved[0] = 0x01;
	assert( sirEditorEncodeScalar( value, szOutput, sizeof( szOutput ), &nBytes ) == EditorScalarInvalidArgument );
	return 0;
}
