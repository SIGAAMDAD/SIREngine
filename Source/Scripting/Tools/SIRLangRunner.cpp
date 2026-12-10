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

#include <Scripting/Language/SIRLangBytecode.h>
#include <Core/VFS/SIRVirtualFileSystem.h>
#include <Core/VFS/SIRVFSNativeFile.h>

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

constexpr uint32_t SIR_LANG_RUN_MAX_BYTES = 1048576;
constexpr uint32_t SIR_LANG_RUN_MAX_FUNCTIONS = 256;
constexpr uint32_t SIR_LANG_RUN_MAX_INSTRUCTIONS = 16384;
constexpr uint32_t SIR_LANG_RUN_MAX_PARAMETERS = 1024;
constexpr uint32_t SIR_LANG_RUN_MAX_CALL_ARGUMENTS = 2048;

struct SIRLangRunnerBuffers
{
	uint8_t szBytecode[SIR_LANG_RUN_MAX_BYTES];
	SIRLangCIRFunction szFunctions[SIR_LANG_RUN_MAX_FUNCTIONS];
	SIRLangCIRInstruction szInstructions[SIR_LANG_RUN_MAX_INSTRUCTIONS];
	SIRLangValueKind szParameterTypes[SIR_LANG_RUN_MAX_PARAMETERS];
	uint32_t szCallArguments[SIR_LANG_RUN_MAX_CALL_ARGUMENTS];
	SIRLangVMValue szArguments[SIR_LANG_VM_MAX_PARAMETERS];
	SIRLangCIRStorage storage;
};

static SIRLangRunnerBuffers s_RunBuffers{};

static bool sirLangRunReadFile( const char *pszPath, uint32_t *pUsed ) noexcept
{
	if ( pszPath == nullptr || pUsed == nullptr ) {
		return false;
	}
	SIRVFSNativeFile *pNativeFile = new SIRVFSNativeFile();
	SIRVFSFile *pFile = pNativeFile;
	const SIRFileResult eOpen = SIRVirtualFileSystem::getSingleton()->open( pszPath, static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ), &pFile );
	if ( eOpen != SIRFileResult::FileOk ) {
		delete pNativeFile;
		return false;
	}
	uint64_t nTransferred = 0;
	const SIRFileResult eRead = pFile->read( s_RunBuffers.szBytecode, sizeof( s_RunBuffers.szBytecode ), &nTransferred );
	const uint8_t szExtra = 0;
	uint64_t nExtraRead = 0;
	const SIRFileResult eExtra = pFile->read( const_cast<uint8_t *>( &szExtra ), 1, &nExtraRead );
	const bool bOk = eRead == SIRFileResult::FileOk && nTransferred >= SIR_LANG_BYTECODE_HEADER_BYTES && ( eExtra != SIRFileResult::FileOk || nExtraRead == 0 );
	SIRVirtualFileSystem::getSingleton()->close( &pFile );
	if ( !bOk ) {
		return false;
	}
	*pUsed = static_cast<uint32_t>( nTransferred );
	return true;
}

static void sirLangRunSetup( SIRLangRunnerBuffers *pBuffers ) noexcept
{
	SIRLangCIRStorage& storage = pBuffers->storage;
	storage.pFunctions = pBuffers->szFunctions;
	storage.nFunctionCapacity = SIR_LANG_RUN_MAX_FUNCTIONS;
	storage.pInstructions = pBuffers->szInstructions;
	storage.nInstructionCapacity = SIR_LANG_RUN_MAX_INSTRUCTIONS;
	storage.pParameterTypes = pBuffers->szParameterTypes;
	storage.nParameterTypeCapacity = SIR_LANG_RUN_MAX_PARAMETERS;
	storage.pCallArguments = pBuffers->szCallArguments;
	storage.nCallArgumentCapacity = SIR_LANG_RUN_MAX_CALL_ARGUMENTS;
	// Standalone execution has no host capabilities. Any artifact requiring
	// native bindings is rejected by the bytecode decoder.
	storage.pCapabilities = nullptr;
	storage.nCapabilityCount = 0;
}

static bool sirLangRunParseUnsigned( const char *pszValue, uint64_t *pResult ) noexcept
{
	if ( pszValue == nullptr || pResult == nullptr || *pszValue == '\0' || *pszValue == '-' ) {
		return false;
	}
	errno = 0;
	char *pszEnd = nullptr;
	const unsigned long long nValue = strtoull( pszValue, &pszEnd, 0 );
	if ( errno != 0 || pszEnd == pszValue || *pszEnd != '\0' ) {
		return false;
	}
	*pResult = static_cast<uint64_t>( nValue );
	return true;
}

static uint32_t sirLangRunIntegerWidth( SIRLangValueKind eType ) noexcept
{
	switch ( eType ) {
	case SIRLangValueKind::LangValueI8:
	case SIRLangValueKind::LangValueU8:
		return 8;
	case SIRLangValueKind::LangValueI16:
	case SIRLangValueKind::LangValueU16:
		return 16;
	case SIRLangValueKind::LangValueI32:
	case SIRLangValueKind::LangValueU32:
		return 32;
	case SIRLangValueKind::LangValueI64:
	case SIRLangValueKind::LangValueU64:
		return 64;
	default:
		return 0;
	}
}

static bool sirLangRunParseSigned( const char *pszValue, uint32_t nWidth, uint64_t *pBits ) noexcept
{
	if ( pszValue == nullptr || pBits == nullptr || *pszValue == '\0' ) {
		return false;
	}
	errno = 0;
	char *pszEnd = nullptr;
	const long long nParsed = strtoll( pszValue, &pszEnd, 0 );
	if ( errno != 0 || pszEnd == pszValue || *pszEnd != '\0' ) {
		return false;
	}
	const int64_t nSigned = static_cast<int64_t>( nParsed );
	if ( nWidth < 64 ) {
		const int64_t nMin = -( INT64_C( 1 ) << ( nWidth - 1 ) );
		const int64_t nMax = ( INT64_C( 1 ) << ( nWidth - 1 ) ) - 1;
		if ( nSigned < nMin || nSigned > nMax ) {
			return false;
		}
	}
	memcpy( pBits, &nSigned, sizeof( nSigned ) );
	return true;
}

static bool sirLangRunParseArgument( const char *pszValue, SIRLangValueKind eType, SIRLangVMValue *pValue ) noexcept
{
	if ( pszValue == nullptr || pValue == nullptr ) {
		return false;
	}
	uint64_t nBits = 0;
	if ( eType == SIRLangValueKind::LangValueBool ) {
		if ( strcmp( pszValue, "true" ) == 0 || strcmp( pszValue, "1" ) == 0 ) {
			nBits = 1;
		} else if ( strcmp( pszValue, "false" ) == 0 || strcmp( pszValue, "0" ) == 0 ) {
			nBits = 0;
		} else {
			return false;
		}
	} else {
		const uint32_t nWidth = sirLangRunIntegerWidth( eType );
		if ( nWidth == 0 ) {
			return false;
		}
		const bool bSigned = eType == SIRLangValueKind::LangValueI8 || eType == SIRLangValueKind::LangValueI16 || eType == SIRLangValueKind::LangValueI32 ||
							 eType == SIRLangValueKind::LangValueI64;
		if ( bSigned ) {
			if ( !sirLangRunParseSigned( pszValue, nWidth, &nBits ) ) {
				return false;
			}
		} else {
			if ( !sirLangRunParseUnsigned( pszValue, &nBits ) ) {
				return false;
			}
			if ( nWidth < 64 && nBits > ( UINT64_C( 1 ) << nWidth ) - 1 ) {
				return false;
			}
		}
	}
	pValue->nBits = nBits;
	pValue->eType = eType;
	return true;
}

int main( int nArgc, char **ppszArgv )
{
	if ( nArgc < 3 ) {
		fprintf( stderr, "Usage: SIRLangRunner <program.sirbc> <function_index> [integer_or_bool_arg ...]\n" );
		return 2;
	}
	uint32_t nBytes = 0;
	if ( !sirLangRunReadFile( ppszArgv[1], &nBytes ) ) {
		fprintf( stderr, "SIRLangRunner: unable to read bounded bytecode file\n" );
		return 3;
	}
	sirLangRunSetup( &s_RunBuffers );
	const SIRLangVMError eDecode = SIRLangDecodeGraphVM( s_RunBuffers.szBytecode, nBytes, &s_RunBuffers.storage );
	if ( eDecode != SIRLangVMError::LangVmOk ) {
		fprintf( stderr, "SIRLangRunner: invalid or incompatible bytecode (%u)\n", static_cast<unsigned>( eDecode ) );
		return 4;
	}

	uint64_t iFunction = 0;
	if ( !sirLangRunParseUnsigned( ppszArgv[2], &iFunction ) || iFunction >= s_RunBuffers.storage.program.nFunctionCount ) {
		fprintf( stderr, "SIRLangRunner: invalid function index\n" );
		return 2;
	}
	const SIRLangCIRFunction& function = s_RunBuffers.storage.program.pFunctions[iFunction];
	if ( nArgc - 3 != static_cast<int>( function.nParameterCount ) || function.nParameterCount > SIR_LANG_VM_MAX_PARAMETERS ) {
		fprintf( stderr, "SIRLangRunner: expected %u arguments\n", function.nParameterCount );
		return 2;
	}
	for ( uint32_t i = 0; i < function.nParameterCount; ++i ) {
		const SIRLangValueKind eType = s_RunBuffers.storage.program.pParameterTypes[function.iFirstParameterType + i];
		if ( !sirLangRunParseArgument( ppszArgv[3 + i], eType, &s_RunBuffers.szArguments[i] ) ) {
			fprintf( stderr, "SIRLangRunner: invalid argument %u\n", i );
			return 2;
		}
	}

	SIRLangVMInvocation invocation{};
	invocation.nFunctionId = function.nFunctionId;
	invocation.pArguments = function.nParameterCount != 0 ? s_RunBuffers.szArguments : nullptr;
	invocation.nArgumentCount = function.nParameterCount;
	invocation.nFuel = 1000000;
	invocation.nExpectedLayoutDigest = s_RunBuffers.storage.program.nLayoutDigest;
	invocation.nExpectedBindingDigest = s_RunBuffers.storage.program.nBindingDigest;
	const SIRLangVMRunResult result = SIRLangRunGraphVM( &s_RunBuffers.storage.program, invocation );
	if ( result.eError != SIRLangVMError::LangVmOk ) {
		fprintf( stderr, "SIRLangRunner: execution failed (%u) at node %u\n", static_cast<unsigned>( result.eError ), result.nSourceNode );
		return 5;
	}
	printf(
		"value_type=%u value_bits=%llu fuel=%llu\n",
		static_cast<unsigned>( result.result.eType ),
		( unsigned long long )result.result.nBits,
		( unsigned long long )result.nFuelConsumed
	);
	return 0;
}
