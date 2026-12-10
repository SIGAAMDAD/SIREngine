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

#include <Scripting/Language/SIRLangGraphVM.h>
#include <limits.h>
#include <string.h>

static bool sirLangIsInteger( SIRLangValueKind eType ) noexcept
{
	return eType >= SIRLangValueKind::LangValueI8 && eType <= SIRLangValueKind::LangValueU64;
}

static bool sirLangIsSignedInteger( SIRLangValueKind eType ) noexcept
{
	return eType == SIRLangValueKind::LangValueI8 || eType == SIRLangValueKind::LangValueI16 || eType == SIRLangValueKind::LangValueI32 ||
		   eType == SIRLangValueKind::LangValueI64;
}

static uint32_t sirLangIntegerWidth( SIRLangValueKind eType ) noexcept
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

static int64_t sirLangReadSigned( uint64_t nBits, uint32_t nWidth ) noexcept
{
	if ( nWidth == 64 ) {
		int64_t nValue = 0;
		memcpy( &nValue, &nBits, sizeof( nValue ) );
		return nValue;
	}
	const uint64_t nMask = ( UINT64_C( 1 ) << nWidth ) - 1;
	const int64_t nValue = static_cast<int64_t>( nBits & nMask );
	if ( nBits & ( UINT64_C( 1 ) << ( nWidth - 1 ) ) ) {
		return nValue - static_cast<int64_t>( UINT64_C( 1 ) << nWidth );
	}
	return nValue;
}

static bool sirLangFitsWidth( uint64_t nBits, SIRLangValueKind eType ) noexcept
{
	if ( eType == SIRLangValueKind::LangValueBool ) {
		return nBits <= 1;
	}
	const uint32_t nWidth = sirLangIntegerWidth( eType );
	if ( nWidth == 0 || nWidth == 64 ) {
		return true;
	}
	const uint64_t nMask = ( UINT64_C( 1 ) << nWidth ) - 1;
	if ( sirLangIsSignedInteger( eType ) ) {
		const uint64_t nSign = UINT64_C( 1 ) << ( nWidth - 1 );
		const uint64_t nUpper = nBits & ~nMask;
		return ( nUpper == 0 && ( nBits & nSign ) == 0 ) || ( nUpper == ~nMask && ( nBits & nSign ) != 0 );
	}
	return ( nBits & ~nMask ) == 0;
}

static bool sirLangValidRuntimeType( SIRLangValueKind eType ) noexcept
{
	return eType == SIRLangValueKind::LangValueBool || sirLangIsInteger( eType ) || eType == SIRLangValueKind::LangValueF32 ||
		   eType == SIRLangValueKind::LangValueF64;
}

static bool sirLangValidRuntimeValue( const SIRLangVMValue& value ) noexcept
{
	if ( !sirLangValidRuntimeType( value.eType ) ) {
		return false;
	}
	if ( value.eType == SIRLangValueKind::LangValueF32 ) {
		return ( value.nBits >> 32 ) == 0;
	}
	if ( value.eType == SIRLangValueKind::LangValueF64 ) {
		return true;
	}
	return sirLangFitsWidth( value.nBits, value.eType );
}

static bool sirLangWithinFunction( const SIRLangCIRFunction& function, uint32_t iInstruction ) noexcept
{
	return iInstruction >= function.iFirstInstruction && iInstruction - function.iFirstInstruction < function.nInstructionCount;
}

static bool sirLangIsDefinition( SIRLangOpcode eOpcode ) noexcept
{
	return eOpcode != SIRLangOpcode::LangOpJump && eOpcode != SIRLangOpcode::LangOpJumpFalse && eOpcode != SIRLangOpcode::LangOpReturn;
}

struct SIRLangVerifierRegisters
{
	const SIRLangValueKind *pRegisterTypes;
	uint64_t nDefinitions;
	uint32_t nRegisterCount;
};

static bool sirLangUseRegister( uint32_t iRegister, SIRLangValueKind eExpected, const SIRLangVerifierRegisters& registers ) noexcept
{
	return iRegister < registers.nRegisterCount && ( registers.nDefinitions & ( UINT64_C( 1 ) << iRegister ) ) != 0 &&
		   ( eExpected == SIRLangValueKind::LangValueUnknown || registers.pRegisterTypes[iRegister] == eExpected );
}

static bool sirLangValidParameterSpan( uint32_t iFirst, uint32_t nCount, uint32_t nTotal ) noexcept
{
	return iFirst <= nTotal && nCount <= nTotal - iFirst;
}

static SIRLangVMError sirLangVerifyInstruction(
	const SIRLangCIRProgram *pProgram,
	const SIRLangCIRFunction& function,
	const SIRLangCIRInstruction& instruction,
	const SIRLangVerifierRegisters& registers
) noexcept
{
	if ( instruction.eOpcode > SIRLangOpcode::LangOpPhi ) {
		return SIRLangVMError::LangVmInvalidOpcode;
	}
	const bool bDefinition = sirLangIsDefinition( instruction.eOpcode );
	if ( bDefinition && ( instruction.iDestination >= function.nRegisterCount || !sirLangValidRuntimeType( instruction.eType ) ) ) {
		return SIRLangVMError::LangVmInvalidRegister;
	}
	if ( !bDefinition && instruction.iDestination != UINT32_MAX ) {
		return SIRLangVMError::LangVmInvalidRegister;
	}
	const uint32_t iA = instruction.iFirstSource;
	const uint32_t iB = instruction.iSecondSource;
	const SIRLangValueKind eType = instruction.eType;
	const bool bFirstValid = sirLangUseRegister( iA, SIRLangValueKind::LangValueUnknown, registers );
	const bool bSecondValid = sirLangUseRegister( iB, SIRLangValueKind::LangValueUnknown, registers );
	switch ( instruction.eOpcode ) {
	case SIRLangOpcode::LangOpConst:
		if ( !sirLangValidRuntimeValue( { instruction.nImmediate, eType } ) ) {
			return SIRLangVMError::LangVmInvalidType;
		}
		return SIRLangVMError::LangVmOk;
	case SIRLangOpcode::LangOpParameter:
		if ( iA >= function.nParameterCount || pProgram->pParameterTypes[function.iFirstParameterType + iA] != eType ) {
			return SIRLangVMError::LangVmInvalidType;
		}
		return SIRLangVMError::LangVmOk;
	case SIRLangOpcode::LangOpMove:
		return bFirstValid && registers.pRegisterTypes[iA] == eType ? SIRLangVMError::LangVmOk : SIRLangVMError::LangVmInvalidRegister;
	case SIRLangOpcode::LangOpAdd:
	case SIRLangOpcode::LangOpSubtract:
	case SIRLangOpcode::LangOpMultiply:
	case SIRLangOpcode::LangOpDivide:
		return bFirstValid && bSecondValid && sirLangIsInteger( eType ) && registers.pRegisterTypes[iA] == eType && registers.pRegisterTypes[iB] == eType
				   ? SIRLangVMError::LangVmOk
				   : SIRLangVMError::LangVmInvalidType;
	case SIRLangOpcode::LangOpEqual:
	case SIRLangOpcode::LangOpLess:
	case SIRLangOpcode::LangOpLessEqual:
		return bFirstValid && bSecondValid && eType == SIRLangValueKind::LangValueBool &&
					   ( sirLangIsInteger( registers.pRegisterTypes[iA] ) || registers.pRegisterTypes[iA] == SIRLangValueKind::LangValueBool ) &&
					   registers.pRegisterTypes[iA] == registers.pRegisterTypes[iB]
				   ? SIRLangVMError::LangVmOk
				   : SIRLangVMError::LangVmInvalidType;
	case SIRLangOpcode::LangOpNot:
		return bFirstValid && registers.pRegisterTypes[iA] == SIRLangValueKind::LangValueBool && eType == SIRLangValueKind::LangValueBool
				   ? SIRLangVMError::LangVmOk
				   : SIRLangVMError::LangVmInvalidType;
	case SIRLangOpcode::LangOpAnd:
	case SIRLangOpcode::LangOpOr:
		return bFirstValid && bSecondValid && registers.pRegisterTypes[iA] == SIRLangValueKind::LangValueBool &&
					   registers.pRegisterTypes[iB] == SIRLangValueKind::LangValueBool && eType == SIRLangValueKind::LangValueBool
				   ? SIRLangVMError::LangVmOk
				   : SIRLangVMError::LangVmInvalidType;
	case SIRLangOpcode::LangOpJump:
		return sirLangWithinFunction( function, instruction.nAuxiliary ) ? SIRLangVMError::LangVmOk : SIRLangVMError::LangVmInvalidControlFlow;
	case SIRLangOpcode::LangOpJumpFalse:
		return bFirstValid && registers.pRegisterTypes[iA] == SIRLangValueKind::LangValueBool && sirLangWithinFunction( function, instruction.nAuxiliary )
				   ? SIRLangVMError::LangVmOk
				   : SIRLangVMError::LangVmInvalidControlFlow;
	case SIRLangOpcode::LangOpReturn:
		if ( function.eReturnType == SIRLangValueKind::LangValueVoid ) {
			return iA == UINT32_MAX ? SIRLangVMError::LangVmOk : SIRLangVMError::LangVmInvalidType;
		}
		return bFirstValid && registers.pRegisterTypes[iA] == function.eReturnType ? SIRLangVMError::LangVmOk : SIRLangVMError::LangVmInvalidType;
	case SIRLangOpcode::LangOpCall:
	case SIRLangOpcode::LangOpCallNative: {
		const bool bNative = instruction.eOpcode == SIRLangOpcode::LangOpCallNative;
		if ( iA >= ( bNative ? pProgram->nCapabilityCount : pProgram->nFunctionCount ) ||
			 !sirLangValidParameterSpan( instruction.nAuxiliary, iB, pProgram->nCallArgumentCount ) ) {
			return SIRLangVMError::LangVmInvalidCall;
		}
		const SIRLangCIRFunction *pFunction = bNative ? nullptr : &pProgram->pFunctions[iA];
		const SIRLangCIRCapability *pCapability = bNative ? &pProgram->pCapabilities[iA] : nullptr;
		const uint32_t nExpected = bNative ? pCapability->nParameterCount : pFunction->nParameterCount;
		const uint32_t iExpected = bNative ? pCapability->iFirstParameterType : pFunction->iFirstParameterType;
		const SIRLangValueKind eExpected = bNative ? pCapability->eReturnType : pFunction->eReturnType;
		if ( iB != nExpected || eType != eExpected || eExpected == SIRLangValueKind::LangValueVoid ) {
			return SIRLangVMError::LangVmInvalidCall;
		}
		for ( uint32_t iArg = 0; iArg < iB; ++iArg ) {
			const uint32_t iReg = pProgram->pCallArguments[instruction.nAuxiliary + iArg];
			if ( !sirLangUseRegister( iReg, pProgram->pParameterTypes[iExpected + iArg], registers ) ) {
				return SIRLangVMError::LangVmInvalidCall;
			}
		}
		return SIRLangVMError::LangVmOk;
	}
	case SIRLangOpcode::LangOpPhi:
		return bFirstValid && bSecondValid && registers.pRegisterTypes[iA] == eType && registers.pRegisterTypes[iB] == eType
				   ? SIRLangVMError::LangVmOk
				   : SIRLangVMError::LangVmInvalidType;
	default:
		return SIRLangVMError::LangVmInvalidOpcode;
	}
}

SIRLangVMError SIRLangVerifyCIR( const SIRLangCIRProgram *pProgram ) noexcept
{
	if ( pProgram == nullptr || pProgram->pFunctions == nullptr || pProgram->pInstructions == nullptr || pProgram->pParameterTypes == nullptr ||
		 ( pProgram->nCallArgumentCount > 0 && pProgram->pCallArguments == nullptr ) ||
		 ( pProgram->nCapabilityCount > 0 && pProgram->pCapabilities == nullptr ) || pProgram->nFunctionCount == 0 ||
		 pProgram->nRevision != SIR_LANG_VM_VERSION || pProgram->nLayoutDigest == 0 || pProgram->nBindingDigest == 0 ) {
		return SIRLangVMError::LangVmInvalidFormat;
	}
	for ( uint32_t iCapability = 0; iCapability < pProgram->nCapabilityCount; ++iCapability ) {
		const SIRLangCIRCapability& capability = pProgram->pCapabilities[iCapability];
		if ( capability.nFunctionId == 0 || capability.nSignatureId == 0 || capability.nBindingRevision == 0 || capability.nEffects & ~UINT32_C( 127 ) ||
			 capability.nParameterCount > SIR_LANG_VM_MAX_PARAMETERS ||
			 !sirLangValidParameterSpan( capability.iFirstParameterType, capability.nParameterCount, pProgram->nParameterTypeCount ) ) {
			return SIRLangVMError::LangVmInvalidCapability;
		}
	}
	// Prevalidate every function before call-instruction validation references
	// the callee's parameter span (including forward calls).
	for ( uint32_t iFunction = 0; iFunction < pProgram->nFunctionCount; ++iFunction ) {
		const SIRLangCIRFunction& function = pProgram->pFunctions[iFunction];
		if ( function.nFunctionId == 0 || function.nRegisterCount == 0 || function.nRegisterCount > SIR_LANG_VM_MAX_REGISTERS ||
			 function.nInstructionCount == 0 || function.nParameterCount > SIR_LANG_VM_MAX_PARAMETERS ||
			 !sirLangValidParameterSpan( function.iFirstInstruction, function.nInstructionCount, pProgram->nInstructionCount ) ||
			 !sirLangValidParameterSpan( function.iFirstParameterType, function.nParameterCount, pProgram->nParameterTypeCount ) ) {
			return SIRLangVMError::LangVmInvalidFormat;
		}
		for ( uint32_t iParam = 0; iParam < function.nParameterCount; ++iParam ) {
			if ( !sirLangValidRuntimeType( pProgram->pParameterTypes[function.iFirstParameterType + iParam] ) ) {
				return SIRLangVMError::LangVmInvalidType;
			}
		}
		for ( uint32_t jFunction = 0; jFunction < iFunction; ++jFunction ) {
			if ( pProgram->pFunctions[jFunction].nFunctionId == function.nFunctionId ) {
				return SIRLangVMError::LangVmInvalidFormat;
			}
		}
		for ( uint32_t jFunction = 0; jFunction < iFunction; ++jFunction ) {
			const SIRLangCIRFunction& previous = pProgram->pFunctions[jFunction];
			const uint32_t nEnd = previous.iFirstInstruction + previous.nInstructionCount;
			const uint32_t nThisEnd = function.iFirstInstruction + function.nInstructionCount;
			if ( function.iFirstInstruction < nEnd && previous.iFirstInstruction < nThisEnd ) {
				return SIRLangVMError::LangVmInvalidFormat;
			}
		}
	}
	for ( uint32_t iFunction = 0; iFunction < pProgram->nFunctionCount; ++iFunction ) {
		const SIRLangCIRFunction& function = pProgram->pFunctions[iFunction];
		if ( function.nFunctionId == 0 || function.nRegisterCount == 0 || function.nRegisterCount > SIR_LANG_VM_MAX_REGISTERS ||
			 function.nInstructionCount == 0 || function.nParameterCount > SIR_LANG_VM_MAX_PARAMETERS ||
			 !sirLangValidParameterSpan( function.iFirstInstruction, function.nInstructionCount, pProgram->nInstructionCount ) ||
			 !sirLangValidParameterSpan( function.iFirstParameterType, function.nParameterCount, pProgram->nParameterTypeCount ) ) {
			return SIRLangVMError::LangVmInvalidFormat;
		}
		for ( uint32_t jFunction = 0; jFunction < iFunction; ++jFunction ) {
			if ( pProgram->pFunctions[jFunction].nFunctionId == function.nFunctionId ) {
				return SIRLangVMError::LangVmInvalidFormat;
			}
		}
		SIRLangValueKind szRegTypes[SIR_LANG_VM_MAX_REGISTERS];
		memset( szRegTypes, 0, sizeof( szRegTypes ) );
		uint64_t nDefinitions = 0;
		for ( uint32_t i = function.iFirstInstruction; i < function.iFirstInstruction + function.nInstructionCount; ++i ) {
			const SIRLangCIRInstruction& instruction = pProgram->pInstructions[i];
			const SIRLangVerifierRegisters registers = { szRegTypes, nDefinitions, function.nRegisterCount };
			const SIRLangVMError eError = sirLangVerifyInstruction( pProgram, function, instruction, registers );
			if ( eError != SIRLangVMError::LangVmOk ) {
				return eError;
			}
			if ( sirLangIsDefinition( instruction.eOpcode ) ) {
				const uint64_t nBit = UINT64_C( 1 ) << instruction.iDestination;
				if ( nDefinitions & nBit ) {
					return SIRLangVMError::LangVmInvalidRegister;
				}
				nDefinitions |= nBit;
				szRegTypes[instruction.iDestination] = instruction.eType;
			}
		}
		if ( pProgram->pInstructions[function.iFirstInstruction + function.nInstructionCount - 1].eOpcode != SIRLangOpcode::LangOpReturn &&
			 pProgram->pInstructions[function.iFirstInstruction + function.nInstructionCount - 1].eOpcode != SIRLangOpcode::LangOpJump ) {
			return SIRLangVMError::LangVmInvalidControlFlow;
		}
		// Meet-over-all-predecessors dataflow: a register use must be defined on
		// every route reaching its instruction. A purely lexical check is unsafe.
		if ( function.nInstructionCount > 1024 ) {
			return SIRLangVMError::LangVmCapacity;
		}
		bool szReachable[1024];
		memset( szReachable, 0, sizeof( szReachable ) );
		uint64_t szMustDefine[1024];
		memset( szMustDefine, 0, sizeof( szMustDefine ) );
		for ( uint32_t i = 0; i < function.nInstructionCount; ++i ) {
			szMustDefine[i] = UINT64_MAX;
		}
		szReachable[0] = true;
		szMustDefine[0] = 0;
		for ( uint32_t nPass = 0; nPass < function.nInstructionCount; ++nPass ) {
			bool bChanged = false;
			for ( uint32_t i = 0; i < function.nInstructionCount; ++i ) {
				if ( !szReachable[i] ) {
					continue;
				}
				const SIRLangCIRInstruction& ins = pProgram->pInstructions[function.iFirstInstruction + i];
				uint64_t nOut = szMustDefine[i];
				if ( sirLangIsDefinition( ins.eOpcode ) ) {
					nOut |= UINT64_C( 1 ) << ins.iDestination;
				}
				uint32_t szSuccessors[2];
				memset( szSuccessors, 0, sizeof( szSuccessors ) );
				uint32_t nSuccessors = 0;
				if ( ins.eOpcode == SIRLangOpcode::LangOpJump || ins.eOpcode == SIRLangOpcode::LangOpJumpFalse ) {
					szSuccessors[nSuccessors++] = ins.nAuxiliary - function.iFirstInstruction;
				}
				if ( ins.eOpcode != SIRLangOpcode::LangOpJump && ins.eOpcode != SIRLangOpcode::LangOpReturn ) {
					if ( i + 1 >= function.nInstructionCount ) {
						return SIRLangVMError::LangVmInvalidControlFlow;
					}
					szSuccessors[nSuccessors++] = i + 1;
				}
				for ( uint32_t j = 0; j < nSuccessors; ++j ) {
					const uint32_t iNext = szSuccessors[j];
					if ( !szReachable[iNext] ) {
						szReachable[iNext] = true;
						szMustDefine[iNext] = nOut;
						bChanged = true;
					} else {
						const uint64_t nBefore = szMustDefine[iNext];
						szMustDefine[iNext] &= nOut;
						bChanged |= nBefore != szMustDefine[iNext];
					}
				}
			}
			if ( !bChanged ) {
				break;
			}
		}
		for ( uint32_t i = 0; i < function.nInstructionCount; ++i ) {
			if ( !szReachable[i] ) {
				return SIRLangVMError::LangVmInvalidControlFlow;
			}
			const SIRLangCIRInstruction& ins = pProgram->pInstructions[function.iFirstInstruction + i];
			const uint64_t nAvailable = szMustDefine[i];
			if ( ins.eOpcode == SIRLangOpcode::LangOpPhi ) {
				uint32_t iJoin = i;
				while ( iJoin > 0 && pProgram->pInstructions[function.iFirstInstruction + iJoin - 1].eOpcode == SIRLangOpcode::LangOpPhi ) {
					--iJoin;
				}
				if ( ins.nAuxiliary < function.iFirstInstruction || ins.nAuxiliary >= function.iFirstInstruction + iJoin ) {
					return SIRLangVMError::LangVmInvalidControlFlow;
				}
				const SIRLangCIRInstruction& thenJump = pProgram->pInstructions[ins.nAuxiliary];
				if ( thenJump.eOpcode != SIRLangOpcode::LangOpJump || thenJump.nAuxiliary != function.iFirstInstruction + iJoin ) {
					return SIRLangVMError::LangVmInvalidControlFlow;
				}
				bool bFoundThen = false;
				bool bFoundElse = false;
				for ( uint32_t iPred = 0; iPred < function.nInstructionCount; ++iPred ) {
					if ( !szReachable[iPred] ) {
						continue;
					}
					const SIRLangCIRInstruction& pred = pProgram->pInstructions[function.iFirstInstruction + iPred];
					const bool bExplicit = ( pred.eOpcode == SIRLangOpcode::LangOpJump || pred.eOpcode == SIRLangOpcode::LangOpJumpFalse ) &&
										   pred.nAuxiliary == function.iFirstInstruction + iJoin;
					const bool bFallthrough = iPred + 1 == iJoin && pred.eOpcode != SIRLangOpcode::LangOpJump && pred.eOpcode != SIRLangOpcode::LangOpReturn;
					if ( !bExplicit && !bFallthrough ) {
						continue;
					}
					const bool bThen = iPred + function.iFirstInstruction == ins.nAuxiliary;
					const uint32_t iSource = bThen ? ins.iFirstSource : ins.iSecondSource;
					uint64_t nOut = szMustDefine[iPred];
					if ( sirLangIsDefinition( pred.eOpcode ) ) {
						nOut |= UINT64_C( 1 ) << pred.iDestination;
					}
					if ( !( nOut & ( UINT64_C( 1 ) << iSource ) ) ) {
						return SIRLangVMError::LangVmUninitialized;
					}
					bFoundThen |= bThen;
					bFoundElse |= !bThen;
				}
				if ( !bFoundThen || !bFoundElse ) {
					return SIRLangVMError::LangVmInvalidControlFlow;
				}
				continue;
			}
			switch ( ins.eOpcode ) {
			case SIRLangOpcode::LangOpMove:
			case SIRLangOpcode::LangOpNot:
			case SIRLangOpcode::LangOpJumpFalse:
				if ( !( nAvailable & ( UINT64_C( 1 ) << ins.iFirstSource ) ) ) {
					return SIRLangVMError::LangVmUninitialized;
				}
				break;
			case SIRLangOpcode::LangOpAdd:
			case SIRLangOpcode::LangOpSubtract:
			case SIRLangOpcode::LangOpMultiply:
			case SIRLangOpcode::LangOpDivide:
			case SIRLangOpcode::LangOpEqual:
			case SIRLangOpcode::LangOpLess:
			case SIRLangOpcode::LangOpLessEqual:
			case SIRLangOpcode::LangOpAnd:
			case SIRLangOpcode::LangOpOr:
				if ( !( nAvailable & ( UINT64_C( 1 ) << ins.iFirstSource ) ) || !( nAvailable & ( UINT64_C( 1 ) << ins.iSecondSource ) ) ) {
					return SIRLangVMError::LangVmUninitialized;
				}
				break;
			case SIRLangOpcode::LangOpReturn:
				if ( function.eReturnType != SIRLangValueKind::LangValueVoid && !( nAvailable & ( UINT64_C( 1 ) << ins.iFirstSource ) ) ) {
					return SIRLangVMError::LangVmUninitialized;
				}
				break;
			case SIRLangOpcode::LangOpCall:
			case SIRLangOpcode::LangOpCallNative:
				for ( uint32_t iArg = 0; iArg < ins.iSecondSource; ++iArg ) {
					const uint32_t iReg = pProgram->pCallArguments[ins.nAuxiliary + iArg];
					if ( !( nAvailable & ( UINT64_C( 1 ) << iReg ) ) ) {
						return SIRLangVMError::LangVmUninitialized;
					}
				}
				break;
			default:
				break;
			}
		}
	}
	return SIRLangVMError::LangVmOk;
}

static SIRLangVMError sirLangIntegerOperation(
	const SIRLangCIRInstruction& instruction,
	SIRLangVMValue first,
	SIRLangVMValue second,
	SIRLangVMValue *pResult
) noexcept
{
	const uint32_t nWidth = sirLangIntegerWidth( instruction.eType );
	const bool bSigned = sirLangIsSignedInteger( instruction.eType );
	const uint64_t nMask = nWidth == 64 ? UINT64_MAX : ( UINT64_C( 1 ) << nWidth ) - 1;
	uint64_t nRaw = 0;
	if ( bSigned ) {
		const int64_t nA = sirLangReadSigned( first.nBits, nWidth );
		const int64_t nB = sirLangReadSigned( second.nBits, nWidth );
		int64_t nResult = 0;
		bool bOverflow = false;
		switch ( instruction.eOpcode ) {
		case SIRLangOpcode::LangOpAdd:
			bOverflow = ( nB > 0 && nA > INT64_MAX - nB ) || ( nB < 0 && nA < INT64_MIN - nB );
			if ( !bOverflow ) {
				nResult = nA + nB;
			}
			break;
		case SIRLangOpcode::LangOpSubtract:
			bOverflow = ( nB < 0 && nA > INT64_MAX + nB ) || ( nB > 0 && nA < INT64_MIN + nB );
			if ( !bOverflow ) {
				nResult = nA - nB;
			}
			break;
		case SIRLangOpcode::LangOpMultiply:
			if ( nA > 0 ) {
				bOverflow = ( nB > 0 && nA > INT64_MAX / nB ) || ( nB < 0 && nB < INT64_MIN / nA );
			} else if ( nA < 0 ) {
				bOverflow = ( nB > 0 && nA < INT64_MIN / nB ) || ( nB < 0 && nA < INT64_MAX / nB );
			}
			if ( !bOverflow ) {
				nResult = nA * nB;
			}
			break;
		case SIRLangOpcode::LangOpDivide:
			if ( nB == 0 ) {
				return SIRLangVMError::LangVmDivideZero;
			}
			if ( nA == INT64_MIN && nB == -1 ) {
				return SIRLangVMError::LangVmArithmeticOverflow;
			}
			nResult = nA / nB;
			break;
		default:
			return SIRLangVMError::LangVmInvalidOpcode;
		}
		if ( bOverflow ) {
			return SIRLangVMError::LangVmArithmeticOverflow;
		}
		if ( nWidth < 64 ) {
			const int64_t nMin = -( INT64_C( 1 ) << ( nWidth - 1 ) );
			const int64_t nMax = ( INT64_C( 1 ) << ( nWidth - 1 ) ) - 1;
			if ( nResult < nMin || nResult > nMax ) {
				return SIRLangVMError::LangVmArithmeticOverflow;
			}
		}
		memcpy( &nRaw, &nResult, sizeof( nRaw ) );
	} else {
		const uint64_t nA = first.nBits & nMask;
		const uint64_t nB = second.nBits & nMask;
		bool bOverflow = false;
		switch ( instruction.eOpcode ) {
		case SIRLangOpcode::LangOpAdd:
			bOverflow = nA > UINT64_MAX - nB;
			if ( !bOverflow ) {
				nRaw = nA + nB;
			}
			break;
		case SIRLangOpcode::LangOpSubtract:
			bOverflow = nA < nB;
			if ( !bOverflow ) {
				nRaw = nA - nB;
			}
			break;
		case SIRLangOpcode::LangOpMultiply:
			bOverflow = nB != 0 && nA > UINT64_MAX / nB;
			if ( !bOverflow ) {
				nRaw = nA * nB;
			}
			break;
		case SIRLangOpcode::LangOpDivide:
			if ( nB == 0 ) {
				return SIRLangVMError::LangVmDivideZero;
			}
			nRaw = nA / nB;
			break;
		default:
			return SIRLangVMError::LangVmInvalidOpcode;
		}
		if ( bOverflow || ( nRaw & ~nMask ) != 0 ) {
			return SIRLangVMError::LangVmArithmeticOverflow;
		}
	}
	*pResult = { nRaw, instruction.eType };
	return SIRLangVMError::LangVmOk;
}

struct SIRLangVMFrame
{
	SIRLangVMValue szRegisters[SIR_LANG_VM_MAX_REGISTERS];
	SIRLangVMValue szParameters[SIR_LANG_VM_MAX_PARAMETERS];
	uint64_t nInitialized;
	uint32_t iFunction;
	uint32_t iInstruction;
	uint32_t iReturnRegister;
	uint32_t iPreviousInstruction;
	uint32_t iPhiPredecessor;
};

SIRLangVMRunResult SIRLangRunGraphVM( const SIRLangCIRProgram *pProgram, const SIRLangVMInvocation& invocation ) noexcept
{
	SIRLangVMRunResult output{};
	output.eError = SIRLangVerifyCIR( pProgram );
	if ( output.eError != SIRLangVMError::LangVmOk ) {
		return output;
	}
	if ( invocation.nExpectedLayoutDigest != pProgram->nLayoutDigest || invocation.nExpectedBindingDigest != pProgram->nBindingDigest ||
		 invocation.nFuel == 0 ) {
		output.eError = SIRLangVMError::LangVmInvalidFormat;
		return output;
	}
	uint32_t iTargetFunction = UINT32_MAX;
	for ( uint32_t iFunction = 0; iFunction < pProgram->nFunctionCount; ++iFunction ) {
		if ( pProgram->pFunctions[iFunction].nFunctionId == invocation.nFunctionId ) {
			iTargetFunction = iFunction;
			break;
		}
	}
	if ( iTargetFunction == UINT32_MAX || invocation.nArgumentCount != pProgram->pFunctions[iTargetFunction].nParameterCount ||
		 ( invocation.nArgumentCount != 0 && invocation.pArguments == nullptr ) ) {
		output.eError = SIRLangVMError::LangVmInvalidArgument;
		return output;
	}
	for ( uint32_t i = 0; i < invocation.nArgumentCount; ++i ) {
		const SIRLangValueKind eExpected = pProgram->pParameterTypes[pProgram->pFunctions[iTargetFunction].iFirstParameterType + i];
		if ( invocation.pArguments[i].eType != eExpected || !sirLangValidRuntimeValue( invocation.pArguments[i] ) ) {
			output.eError = SIRLangVMError::LangVmInvalidType;
			return output;
		}
	}
	SIRLangVMFrame szFrames[SIR_LANG_VM_MAX_FRAMES];
	memset( szFrames, 0, sizeof( szFrames ) );
	uint32_t nFrames = 1;
	szFrames[0].iFunction = iTargetFunction;
	szFrames[0].iInstruction = pProgram->pFunctions[iTargetFunction].iFirstInstruction;
	for ( uint32_t i = 0; i < invocation.nArgumentCount; ++i ) {
		szFrames[0].szParameters[i] = invocation.pArguments[i];
	}
	while ( nFrames > 0 && output.nFuelConsumed < invocation.nFuel ) {
		SIRLangVMFrame& frame = szFrames[nFrames - 1];
		const SIRLangCIRFunction& function = pProgram->pFunctions[frame.iFunction];
		if ( !sirLangWithinFunction( function, frame.iInstruction ) ) {
			output.eError = SIRLangVMError::LangVmInvalidControlFlow;
			return output;
		}
		const uint32_t iExecuting = frame.iInstruction;
		const SIRLangCIRInstruction& ins = pProgram->pInstructions[iExecuting];
		if ( ins.eOpcode == SIRLangOpcode::LangOpPhi ) {
			if ( frame.iPreviousInstruction >= pProgram->nInstructionCount ||
				 pProgram->pInstructions[frame.iPreviousInstruction].eOpcode != SIRLangOpcode::LangOpPhi ) {
				frame.iPhiPredecessor = frame.iPreviousInstruction;
			}
		}
		frame.iPreviousInstruction = iExecuting;
		output.nInstruction = iExecuting;
		output.nSourceNode = ins.iSourceNode;
		++output.nFuelConsumed;
		++frame.iInstruction;
		SIRLangVMValue value{};
		const SIRLangVMValue first = ins.iFirstSource < function.nRegisterCount ? frame.szRegisters[ins.iFirstSource] : value;
		const SIRLangVMValue second = ins.iSecondSource < function.nRegisterCount ? frame.szRegisters[ins.iSecondSource] : value;
		bool bWritesDestination = sirLangIsDefinition( ins.eOpcode );
		switch ( ins.eOpcode ) {
		case SIRLangOpcode::LangOpPhi: {
			const uint32_t iIncoming = frame.iPhiPredecessor == ins.nAuxiliary ? ins.iFirstSource : ins.iSecondSource;
			if ( !( frame.nInitialized & ( UINT64_C( 1 ) << iIncoming ) ) ) {
				output.eError = SIRLangVMError::LangVmUninitialized;
				return output;
			}
			value = frame.szRegisters[iIncoming];
			break;
		}
		case SIRLangOpcode::LangOpConst:
			value = { ins.nImmediate, ins.eType };
			break;
		case SIRLangOpcode::LangOpParameter:
			value = frame.szParameters[ins.iFirstSource];
			break;
		case SIRLangOpcode::LangOpMove:
			value = first;
			break;
		case SIRLangOpcode::LangOpAdd:
		case SIRLangOpcode::LangOpSubtract:
		case SIRLangOpcode::LangOpMultiply:
		case SIRLangOpcode::LangOpDivide:
			output.eError = sirLangIntegerOperation( ins, first, second, &value );
			if ( output.eError != SIRLangVMError::LangVmOk ) {
				return output;
			}
			break;
		case SIRLangOpcode::LangOpEqual:
			value = { first.nBits == second.nBits ? 1U : 0U, SIRLangValueKind::LangValueBool };
			break;
		case SIRLangOpcode::LangOpLess:
		case SIRLangOpcode::LangOpLessEqual: {
			bool bCompare = false;
			if ( sirLangIsSignedInteger( first.eType ) ) {
				const uint32_t nWidth = sirLangIntegerWidth( first.eType );
				const int64_t nA = sirLangReadSigned( first.nBits, nWidth );
				const int64_t nB = sirLangReadSigned( second.nBits, nWidth );
				bCompare = ins.eOpcode == SIRLangOpcode::LangOpLess ? nA < nB : nA <= nB;
			} else {
				bCompare = ins.eOpcode == SIRLangOpcode::LangOpLess ? first.nBits < second.nBits : first.nBits <= second.nBits;
			}
			value = { bCompare ? 1U : 0U, SIRLangValueKind::LangValueBool };
			break;
		}
		case SIRLangOpcode::LangOpNot:
			value = { first.nBits == 0 ? 1U : 0U, SIRLangValueKind::LangValueBool };
			break;
		case SIRLangOpcode::LangOpAnd:
			value = { first.nBits != 0 && second.nBits != 0 ? 1U : 0U, SIRLangValueKind::LangValueBool };
			break;
		case SIRLangOpcode::LangOpOr:
			value = { first.nBits != 0 || second.nBits != 0 ? 1U : 0U, SIRLangValueKind::LangValueBool };
			break;
		case SIRLangOpcode::LangOpJump:
			frame.iInstruction = ins.nAuxiliary;
			break;
		case SIRLangOpcode::LangOpJumpFalse:
			if ( first.nBits == 0 ) {
				frame.iInstruction = ins.nAuxiliary;
			}
			break;
		case SIRLangOpcode::LangOpCall: {
			if ( nFrames >= SIR_LANG_VM_MAX_FRAMES ) {
				output.eError = SIRLangVMError::LangVmStackOverflow;
				return output;
			}
			SIRLangVMFrame& child = szFrames[nFrames];
			memset( &child, 0, sizeof( child ) );
			child.iFunction = ins.iFirstSource;
			child.iInstruction = pProgram->pFunctions[child.iFunction].iFirstInstruction;
			child.iReturnRegister = ins.iDestination;
			for ( uint32_t i = 0; i < ins.iSecondSource; ++i ) {
				child.szParameters[i] = frame.szRegisters[pProgram->pCallArguments[ins.nAuxiliary + i]];
			}
			++nFrames;
			bWritesDestination = false;
			break;
		}
		case SIRLangOpcode::LangOpCallNative: {
			if ( invocation.pInvokeNative == nullptr ) {
				output.eError = SIRLangVMError::LangVmInvalidCapability;
				return output;
			}
			const SIRLangCIRCapability& capability = pProgram->pCapabilities[ins.iFirstSource];
			if ( capability.nOwnerLane != 0 && capability.nOwnerLane != invocation.nOwnerLane ) {
				output.eError = SIRLangVMError::LangVmInvalidCapability;
				return output;
			}
			SIRLangVMValue szArguments[SIR_LANG_VM_MAX_PARAMETERS];
			memset( szArguments, 0, sizeof( szArguments ) );
			for ( uint32_t i = 0; i < ins.iSecondSource; ++i ) {
				szArguments[i] = frame.szRegisters[pProgram->pCallArguments[ins.nAuxiliary + i]];
			}
			const SIRLangVMCall call = { capability.nFunctionId,
				capability.nSignatureId,
				capability.nBindingRevision,
				capability.nOwnerLane,
				capability.nEffects,
				szArguments,
				ins.iSecondSource };
			output.eError = invocation.pInvokeNative( call, &value, invocation.pUser );
			if ( output.eError != SIRLangVMError::LangVmOk ) {
				return output;
			}
			if ( value.eType != capability.eReturnType || !sirLangValidRuntimeValue( value ) ) {
				output.eError = SIRLangVMError::LangVmInvalidType;
				return output;
			}
			break;
		}
		case SIRLangOpcode::LangOpReturn: {
			const SIRLangVMValue result = function.eReturnType == SIRLangValueKind::LangValueVoid ? SIRLangVMValue{} : first;
			const uint32_t iDestination = frame.iReturnRegister;
			--nFrames;
			if ( nFrames == 0 ) {
				output.result = result;
				output.eError = SIRLangVMError::LangVmOk;
				return output;
			}
			SIRLangVMFrame& parent = szFrames[nFrames - 1];
			parent.szRegisters[iDestination] = result;
			parent.nInitialized |= UINT64_C( 1 ) << iDestination;
			bWritesDestination = false;
			break;
		}
		default:
			output.eError = SIRLangVMError::LangVmInvalidOpcode;
			return output;
		}
		if ( bWritesDestination ) {
			frame.szRegisters[ins.iDestination] = value;
			frame.nInitialized |= UINT64_C( 1 ) << ins.iDestination;
		}
	}
	output.eError = SIRLangVMError::LangVmFuelExhausted;
	return output;
}
