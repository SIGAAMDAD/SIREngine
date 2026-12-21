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

#ifndef __SIR_CONSOLESYSTEM_H__
#define __SIR_CONSOLESYSTEM_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Console/SIRConsoleLogSink.h>
#include <Core/Console/SIRConsoleTypes.h>
#include <Core/Base/SIRSpan.h>
#include <Core/Diagnostics/Logging/SIRLoggerSystem.h>
#include <Core/Strings/Interning/SIRStringPool.h>
#include <Core/Systems/SIREngineSystem.h>
#include <type_traits>

struct SIRConsoleSystemConfig
{
	SIRStringPool *pPool{};
	SIRLoggerSystem *pLogger{};
	uint32_t nCVarCapacity{ 256 };
	uint32_t nCommandCapacity{ 64 };
	uint32_t nCommandBytes{ 512 };
	uint32_t nOverrideCapacity{ 512 };
	uint32_t nLogCapacity{ 64 };
	bool bHeadless{};
};

class SIRConsoleSystem final : public SIREngineSystem
{
public:
	explicit SIRConsoleSystem( const SIRConsoleSystemConfig& config ) noexcept;
	~SIRConsoleSystem() noexcept override;

	SIRConsoleSystem( const SIRConsoleSystem& ) = delete;
	SIRConsoleSystem( SIRConsoleSystem&& ) = delete;
	SIRConsoleSystem& operator=( const SIRConsoleSystem& ) = delete;
	SIRConsoleSystem& operator=( SIRConsoleSystem&& ) = delete;

	template<typename TValue>
	[[nodiscard]] SIRConsoleResult registerCVar( SIRStringAtom name, const TValue& initialValue, uint32_t nFlags, SIRCVarHandle& outHandle ) noexcept
	{
		static_assert( isSupportedScalar<TValue>(), "Unsupported CVar type" );
		return registerScalar( name, &initialValue, scalarType<TValue>(), nFlags, outHandle );
	}

	template<typename TValue>
	[[nodiscard]] SIRConsoleResult getCVar( SIRCVarHandle handle, TValue& outValue ) const noexcept
	{
		static_assert( isSupportedScalar<TValue>(), "Unsupported CVar type" );
		return getScalar( handle, scalarType<TValue>(), &outValue );
	}

	template<typename TValue>
	[[nodiscard]] SIRConsoleResult setCVar( SIRCVarHandle handle, const TValue& value, SIRCVarSource eSource, uint32_t nIssuerId ) noexcept
	{
		static_assert( isSupportedScalar<TValue>(), "Unsupported CVar type" );
		return setScalar( handle, &value, scalarType<TValue>(), eSource, nIssuerId );
	}

	[[nodiscard]] SIRConsoleResult getStringCVar( SIRCVarHandle handle, SIRStringView& outValue ) const noexcept;
	[[nodiscard]] SIRConsoleResult registerStringCVar( SIRStringAtom name, SIRStringView initialValue, uint32_t nFlags, SIRCVarHandle& outHandle ) noexcept;
	[[nodiscard]] SIRConsoleResult setStringCVar( SIRCVarHandle handle, SIRStringView value, SIRCVarSource eSource, uint32_t nIssuerId ) noexcept;
	[[nodiscard]] SIRConsoleResult unregisterCVar( SIRCVarHandle handle ) noexcept;
	[[nodiscard]] SIRConsoleResult unregisterModule( uint32_t nModuleId ) noexcept;

	template<typename TOwner, SIRConsoleResult ( TOwner::*Method )( SIRSpan<const SIRStringView> ) noexcept>
	[[nodiscard]] SIRConsoleResult registerCommand( SIRStringAtom name, TOwner& owner, SIRCommandHandle& outHandle ) noexcept
	{
		return registerCommandBinding( name, &owner, &invokeCommand<TOwner, Method>, outHandle );
	}

	[[nodiscard]] SIRConsoleResult submitCommand( SIRStringView text ) noexcept;
	[[nodiscard]] SIRConsoleResult executeCommand( SIRStringView text ) noexcept;

	[[nodiscard]] SIRSystemResult initialize( void ) noexcept override;
	void update( float fDeltaSeconds ) noexcept override;
	[[nodiscard]] SIRSystemResult shutdown( void ) noexcept override;
	[[nodiscard]] bool isInitialized( void ) const noexcept;

private:
	enum class SIRScalarType : uint8_t
	{
		Bool,
		I32,
		U32,
		F32,
		I64,
		U64,
		F64
	};
	using CommandInvoker = SIRConsoleResult ( * )( void *, SIRSpan<const SIRStringView> ) noexcept;

	template<typename TValue>
	static constexpr bool isSupportedScalar( void ) noexcept
	{
		return std::is_same<TValue, bool>::value || std::is_same<TValue, int32_t>::value || std::is_same<TValue, uint32_t>::value ||
			std::is_same<TValue, float>::value || std::is_same<TValue, int64_t>::value || std::is_same<TValue, uint64_t>::value ||
			std::is_same<TValue, double>::value;
	}

	template<typename TValue>
	static constexpr SIRScalarType scalarType( void ) noexcept
	{
		return std::is_same<TValue, bool>::value	? SIRScalarType::Bool
			: std::is_same<TValue, int32_t>::value	? SIRScalarType::I32
			: std::is_same<TValue, uint32_t>::value ? SIRScalarType::U32
			: std::is_same<TValue, float>::value	? SIRScalarType::F32
			: std::is_same<TValue, int64_t>::value	? SIRScalarType::I64
			: std::is_same<TValue, uint64_t>::value ? SIRScalarType::U64
													: SIRScalarType::F64;
	}

	template<typename TOwner, SIRConsoleResult ( TOwner::*Method )( SIRSpan<const SIRStringView> ) noexcept>
	static SIRConsoleResult invokeCommand( void *pOwner, SIRSpan<const SIRStringView> arguments ) noexcept
	{
		return ( static_cast<TOwner *>( pOwner )->*Method )( arguments );
	}

	[[nodiscard]] SIRConsoleResult registerScalar(
		SIRStringAtom name,
		const void *pValue,
		SIRScalarType eType,
		uint32_t nFlags,
		SIRCVarHandle& outHandle
	) noexcept;
	[[nodiscard]] SIRConsoleResult getScalar( SIRCVarHandle handle, SIRScalarType eType, void *pValue ) const noexcept;
	[[nodiscard]] SIRConsoleResult setScalar(
		SIRCVarHandle handle,
		const void *pValue,
		SIRScalarType eType,
		SIRCVarSource eSource,
		uint32_t nIssuerId
	) noexcept;
	[[nodiscard]] SIRConsoleResult registerCommandBinding( SIRStringAtom name, void *pOwner, CommandInvoker pInvoker, SIRCommandHandle& outHandle ) noexcept;
	[[nodiscard]] SIRConsoleResult findEntry( SIRStringAtom name, uint32_t& nSlot ) const noexcept;
	[[nodiscard]] SIRConsoleResult validateCVar( SIRCVarHandle handle, uint32_t& nSlot ) const noexcept;
	[[nodiscard]] SIRConsoleResult stageValue(
		uint32_t nSlot,
		const void *pValue,
		SIRScalarType eType,
		SIRCVarSource eSource,
		uint32_t nIssuerId,
		bool bRemove
	) noexcept;
	[[nodiscard]] uint32_t findOverride( uint32_t nSlot, SIRCVarSource eSource, uint32_t nIssuerId ) const noexcept;
	[[nodiscard]] uint32_t findFreeOverride( void ) const noexcept;
	void storeOverride( uint32_t nOverride, const void *pValue, SIRScalarType eType ) noexcept;
	[[nodiscard]] SIRConsoleResult parseAndSet( SIRStringAtom name, SIRStringView value, SIRCVarSource eSource, uint32_t nIssuerId ) noexcept;
	[[nodiscard]] SIRConsoleResult pumpCommands( uint32_t nBudget ) noexcept;
	void applyPending( uint32_t nSlot ) noexcept;
	[[nodiscard]] uint32_t sourcePriority( SIRCVarSource eSource ) const noexcept;
	void clearOverrides( uint32_t nSlot ) noexcept;

	SIRConsoleSystemConfig m_Config;
	bool m_bInitialized{};
	bool m_bStopping{};
	bool m_bStartupSealed{};
	uint32_t m_nCVarCapacity{};
	uint32_t m_nCommandCapacity{};
	uint32_t m_nCommandBytes{};
	uint32_t m_nOverrideCapacity{};
	uint64_t m_nRevision{};
	uint64_t m_nSerial{ 1 };
	uint64_t m_nNextRequest{ 1 };
	SIRStringAtom m_NameAtoms[256]{};
	uint32_t m_nGeneration[256]{};
	uint32_t m_nFlags[256]{};
	uint8_t m_nKind[256]{};
	uint8_t m_nScalarType[256]{};
	bool m_bActive[256]{};
	uint64_t m_NarrowValues[256]{};
	uint64_t m_WideValues[256]{};
	uint64_t m_DefaultNarrowValues[256]{};
	uint64_t m_DefaultWideValues[256]{};
	char m_StringValues[256][256]{};
	uint32_t m_nOwners[256]{};
	void *m_pOwners[256]{};
	CommandInvoker m_pCommandInvokers[256]{};
	uint32_t m_nOverrideSlots[512]{};
	uint32_t m_nOverrideIssuers[512]{};
	uint8_t m_nOverrideSources[512]{};
	uint8_t m_nOverrideTypes[512]{};
	uint64_t m_OverrideNarrow[512]{};
	uint64_t m_OverrideWide[512]{};
	bool m_bOverrideActive[512]{};
	char m_CommandText[64][512]{};
	uint32_t m_nCommandLengths[64]{};
	std::atomic<uint32_t> m_nCommandWrite{};
	std::atomic<uint32_t> m_nCommandRead{};
	SIRConsoleLogSink m_LogSink;
};

#endif // __SIR_CONSOLESYSTEM_H__
