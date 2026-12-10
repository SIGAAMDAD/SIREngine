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

#ifndef __SIR_CONSOLE_SYSTEM_H__
#define __SIR_CONSOLE_SYSTEM_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Console/SIRConsoleObject.h>
#include <Core/Console/SIRConsoleCommandBuffer.h>
#include <Core/Console/SIRConsoleLogSink.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Platform/Shared/Threading/SIRThread.h>
#include <Core/Platform/Shared/Threading/SIRSync.h>
#include <Core/Systems/SIREngineSystem.h>

class SIRLoggerSystem;
class SIRVirtualFileSystem;

struct SIRConsoleSystemConfig
{
	SIRStringPool *pPool{};
	SIRLoggerSystem *pLogger{};
	uint32_t nObjectCapacity{ 256 }; // Includes retained identities and built-ins.
	uint32_t nVariableCapacity{ 256 };
	uint32_t nCommandBufferBytes{ 65536 };
	uint32_t nMaxStatementBytes{ 4096 };
	uint32_t nCommandsPerUpdate{ 256 };
	uint32_t nMaxScriptBytes{ 65536 };
	uint32_t nOverrideCapacity{ 512 };
	uint32_t nLogCapacity{ 64 };
	bool bHeadless{};
	const SIRContainerAllocator *pAllocator{ getDefaultAllocator() };
	SIRSpan<SIRConsoleGroup> groups{};
	uint32_t nSinkCapacity{ 16 };
	bool bDeveloper{};
	bool bEditor{};
	SIRVirtualFileSystem *pVFS{};
	uint32_t nLogTextBytes{}; // Zero selects 256 payload bytes per configured log record.
};

// A frame-owned immutable update packet, captured on the registry thread and
// applied at each consuming domain's ordered execution boundary. All packets
// must be drained before unregistering variables or destroying the registry.
struct SIRConsoleShadowUpdate
{
	SIRConsoleVariableBase *pVariable;
	uint64_t nBits;
};

struct SIRConsoleSink
{
	void ( *pFunction )( void * ) noexcept{};
	void *pUserData{};
	uint32_t nModuleId{};
};

class SIRConsoleSystem final : public SIREngineSystem
{
public:
	explicit SIRConsoleSystem( const SIRConsoleSystemConfig& rConfig ) noexcept;
	~SIRConsoleSystem() noexcept override;

	SIRConsoleSystem( const SIRConsoleSystem& ) = delete;
	SIRConsoleSystem( SIRConsoleSystem&& ) = delete;
	SIRConsoleSystem& operator=( const SIRConsoleSystem& ) = delete;
	SIRConsoleSystem& operator=( SIRConsoleSystem&& ) = delete;

	[[nodiscard]] SIRConsoleResult registerObject( SIRConsoleObject& rObject ) noexcept;
	[[nodiscard]] SIRConsoleResult unregisterObject( SIRConsoleObject& rObject, bool bKeepState = false ) noexcept;
	[[nodiscard]] SIRConsoleResult activateDeclarations( uint32_t nModuleId = UINT32_MAX ) noexcept;
	[[nodiscard]] SIRConsoleObject *findObject( SIRStringView name ) const noexcept;

	template <typename T>
	[[nodiscard]] SIRConsoleVariable<T> *findVariable( SIRStringView name ) const noexcept
	{
		SIRConsoleObject *pObject = findObject( name );
		if ( !pObject || pObject->getKind() != SIRConsoleObjectKind::Variable ) {
			return nullptr;
		}
		SIRConsoleVariableBase *pVariable = static_cast<SIRConsoleVariableBase *>( pObject );
		return pVariable->getValueType() == SIRConsoleVariable<T>::valueType() ? static_cast<SIRConsoleVariable<T> *>( pVariable ) : nullptr;
	}

	template <typename T>
	[[nodiscard]] SIRConsoleResult set( SIRConsoleVariable<T>& rVariable, const T& rValue, const SIRConsoleAssignment& rAssignment = {} ) noexcept
	{
		return assignValue( rVariable, packConsoleValue( rValue ), rAssignment );
	}

	[[nodiscard]] SIRConsoleResult unset( SIRConsoleVariableBase& rVariable, const SIRConsoleAssignment& rAssignment ) noexcept;
	[[nodiscard]] SIRConsoleResult unregisterModule( uint32_t nModuleId, bool bKeepState = true ) noexcept;
	[[nodiscard]] SIRConsoleResult setChangeCallback( SIRConsoleVariableBase& rVariable, SIRConsoleChangeCallback callback ) noexcept;
	[[nodiscard]] SIRConsoleResult addSink( SIRConsoleSink sink ) noexcept;
	[[nodiscard]] SIRConsoleResult removeSink( SIRConsoleSink sink ) noexcept;
	void scheduleSinks( void ) noexcept;
	void callSinks( void ) noexcept;
	void sealInitialization( void ) noexcept;
	void applyLatched( SIRConsoleGroup *pGroup ) noexcept;

	// Capture once per submitted frame. A short destination returns Capacity
	// without consuming any changes. Each domain applies packets in FIFO order.
	[[nodiscard]] SIRConsoleResult captureShadows( SIRSpan<SIRConsoleShadowUpdate> output, size_t& nWritten ) noexcept;
	static void publishShadows( SIRSpan<const SIRConsoleShadowUpdate> updates, SIRConsoleGroup *pGroup = nullptr ) noexcept;

	// Only explicit console text enters this queue. No input/key binding state.
	[[nodiscard]] SIRConsoleResult append( SIRStringView text ) noexcept;
	[[nodiscard]] SIRConsoleResult submit( SIRStringView text, const SIRConsoleInvocation& rInvocation ) noexcept;
	[[nodiscard]] SIRConsoleResult insert( SIRStringView text ) noexcept;
	[[nodiscard]] SIRConsoleResult executeNow( SIRStringView text, SIRConsoleOutput output = {} ) noexcept;
	uint32_t drainLogs( SIRSpan<SIRConsoleLogRecord> output ) noexcept;

	[[nodiscard]] SIRSystemResult initialize( void ) noexcept override;
	void update( float fDeltaSeconds ) noexcept override;
	[[nodiscard]] SIRSystemResult shutdown( void ) noexcept override;
	[[nodiscard]] bool isInitialized( void ) const noexcept;

private:
	friend class SIRAutoConsoleObjectBase;
	friend class SIRConsoleAlias;
	static constexpr uint32_t INVALID_SLOT = UINT32_MAX;
	static constexpr uint32_t MAX_ARGUMENTS = 64;
	static constexpr uint8_t MAX_EXPANSION_DEPTH = 16;
	struct Entry
	{
		SIRConsoleObject *pObject{};
		SIRAutoConsoleObjectBase *pDeclaration{};
		void ( *pDestroy )( SIRConsoleSystem&, SIRConsoleObject& ) noexcept{};
		uint64_t nRetainedValue{};
		SIRStringAtom name{};
		uint32_t nNameHash{};
		uint32_t nModuleId{};
		uint32_t iOverride{ INVALID_SLOT };
		uint32_t iWinner{ INVALID_SLOT };
		uint32_t iNext{ INVALID_SLOT }; // Name-bucket link or free-entry link.
		SIRConsoleObjectFlags eRetainedFlags{};
		SIRConsoleValueType eType{};
		bool bRetained{};
		bool bDirty{};
	};
	struct Override
	{
		uint64_t nBits{};
		uint32_t nIssuer{};
		uint32_t iNext{ INVALID_SLOT };
		SIRConsoleObjectFlags eSource{};
	};
	struct alignas( uint64_t ) ValueSlot
	{
		unsigned char szBytes[sizeof( uint64_t )]{};
	};
	static_assert( sizeof( ValueSlot ) == 8 );

	SIRConsoleResult registerBuiltins( void ) noexcept;
	static void destroyCommand( SIRConsoleSystem& rSystem, SIRConsoleObject& rObject ) noexcept;
	SIRStringAtom canonicalName( SIRStringView name, bool bFind ) const noexcept;
	SIRConsoleResult checkThread( void ) const noexcept;
	bool isMainThread( void ) const noexcept;
	uint32_t findName( SIRStringView name ) const noexcept;
	uint32_t findCanonicalName( SIRStringView name, uint32_t nHash ) const noexcept;
	void removeName( const Entry& rEntry ) noexcept;
	void refreshWinner( Entry& rEntry ) noexcept;
	bool owns( const SIRConsoleObject& rObject ) const noexcept;
	SIRConsoleResult assignValue( SIRConsoleVariableBase& rVariable, uint64_t nBits, const SIRConsoleAssignment& rAssignment,
		SIRConsoleObjectFlags eAliasFlags = SIRConsoleObjectFlags::Default ) noexcept;
	SIRConsoleResult validateValue( SIRConsoleVariableBase& rVariable, uint64_t nBits ) noexcept;
	SIRConsoleResult checkAssignment( const SIRConsoleVariableBase& rVariable, const SIRConsoleAssignment& rAssignment,
		SIRConsoleObjectFlags eAliasFlags = SIRConsoleObjectFlags::Default ) const noexcept;
	SIRConsoleResult mutateHistory( SIRConsoleVariableBase& rVariable, uint64_t nBits, const SIRConsoleAssignment& rAssignment, bool bRemove ) noexcept;
	void applyWinner( SIRConsoleVariableBase& rVariable, SIRConsoleObjectFlags eOptions, uint32_t iForced = INVALID_SLOT ) noexcept;
	void releaseOverrides( Entry& rEntry ) noexcept;
	void detachObject( SIRConsoleObject& rObject, bool bKeepState ) noexcept;
	void releaseEntry( uint32_t iSlot, bool bKeepState ) noexcept;
	void *allocateObject( size_t nBytes, size_t nAlignment ) noexcept;
	void freeObject( void *pMemory, size_t nBytes, size_t nAlignment ) noexcept;
	void releaseStorage( void ) noexcept;
	SIRConsoleResult parseAndSet( SIRConsoleVariableBase& rVariable, SIRStringView value, const SIRConsoleInvocation& rInvocation,
		SIRConsoleObjectFlags eAliasFlags ) noexcept;
	SIRConsoleResult resolveObject( SIRStringView name, const SIRConsoleInvocation& rInvocation, SIRConsoleObject *&pObject, SIRConsoleObjectFlags *pAccessFlags = nullptr ) const noexcept;
	bool canAccess( const SIRConsoleObject& rObject, const SIRConsoleInvocation& rInvocation ) const noexcept;
	SIRConsoleResult enqueueNested( SIRStringView text, bool bFront, bool bScript ) noexcept;
	SIRConsoleResult dispatch( SIRStringView text, const SIRConsoleCommandRecord& rRecord, SIRConsoleOutput output ) noexcept;
	SIRConsoleResult dispatchObject( SIRSpan<const SIRStringView> tokens, SIRConsoleOutput output ) noexcept;
	SIRConsoleResult executeScript( SIRStringView path ) noexcept;
	SIRConsoleResult listObjects( const SIRConsoleCommandContext& rContext, SIRConsoleObjectKind eKind, bool bAll ) noexcept;
	void printHelp( const SIRConsoleObject& rObject, SIRConsoleOutput output ) noexcept;
	static void writeOutput( void *pContext, SIRStringView text ) noexcept;
	static SIRConsoleResult cmdSet( void *, const SIRConsoleCommandContext& rContext ) noexcept;
	static SIRConsoleResult cmdReset( void *, const SIRConsoleCommandContext& rContext ) noexcept;
	static SIRConsoleResult cmdWait( void *, const SIRConsoleCommandContext& rContext ) noexcept;
	static SIRConsoleResult cmdExec( void *, const SIRConsoleCommandContext& rContext ) noexcept;
	static SIRConsoleResult cmdVstr( void *, const SIRConsoleCommandContext& rContext ) noexcept;
	static SIRConsoleResult cmdEcho( void *, const SIRConsoleCommandContext& rContext ) noexcept;
	static SIRConsoleResult cmdHelp( void *, const SIRConsoleCommandContext& rContext ) noexcept;
	static SIRConsoleResult cmdList( void *, const SIRConsoleCommandContext& rContext ) noexcept;
	static SIRConsoleResult cvarList( void *, const SIRConsoleCommandContext& rContext ) noexcept;
	void printVariable( const SIRConsoleVariableBase& rVariable, SIRConsoleOutput output ) noexcept;
	void pumpCommands( void ) noexcept;

	SIRConsoleSystemConfig m_Config;
	const void *m_pMainThreadToken{};
	SIRVector<Entry> m_Entries;
	SIRVector<ValueSlot> m_MainValues;
	SIRVector<ValueSlot> m_RenderValues;
	SIRVector<uint32_t> m_FreeValues;
	SIRVector<Override> m_Overrides;
	SIRVector<uint32_t> m_NameIndex;
	SIRVector<uint32_t> m_DirtySlots;
	SIRVector<SIRConsoleSink> m_Sinks;
	SIRConsoleCommandBuffer m_CommandBuffer;
	SIRVector<char> m_CommandScratch;
	uint32_t m_iFreeEntry{ INVALID_SLOT };
	uint32_t m_iFreeOverride{ INVALID_SLOT };
	uint32_t m_nDispatchDepth{};
	uint64_t m_nFrame{};
	uint64_t m_nResumeFrame{};
	SIRConsoleCommandRecord m_ActiveRecord{};
	bool m_bExecutingText{};
	bool m_bImmediate{};
	bool m_bNotifying{};
	bool m_bInitialized{};
	bool m_bSealed{};
	bool m_bSinksDirty{};
	bool m_bLogAttached{};
	SIRConsoleLogSink m_LogSink;
};

#endif // __SIR_CONSOLE_SYSTEM_H__
