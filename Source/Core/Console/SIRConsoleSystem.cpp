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

#include <Core/Console/SIRConsoleSystem.h>
#include <Core/Diagnostics/Logging/SIRLoggerSystem.h>
#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Hashing/SIRHashOps.h>
#include <Core/Diagnostics/Logging/SIRLogMacros.h>
#include <Core/VFS/SIRVirtualFileSystem.h>
#include <Core/VFS/SIRVFSPath.h>

SIR_DEFINE_STATIC_LOG_CATEGORY( LogConsole, Info, Trace );

using ConsoleFlags = SIRConsoleObjectFlags;
using ConsoleResult = SIRConsoleResult;

static thread_local unsigned char s_ConsoleThreadToken;
static constexpr uint32_t MAX_CONSOLE_NAME_BYTES = 255;

// Fold and hash in one traversal. The full normalized name is still compared.
static bool normalizeName( SIRStringView name, char *pOutput, uint32_t& nHash ) noexcept
{
	if ( name.empty() || name.size() > MAX_CONSOLE_NAME_BYTES || !name.data() ) {
		return false;
	}
	nHash = SIRHashOps::FNV32_SEED;
	for ( uint32_t iByte = 0; iByte < name.size(); ++iByte ) {
		const unsigned char nByte = static_cast<unsigned char>( name[iByte] );
		if ( nByte <= ' ' || nByte >= 127 ) {
			return false;
		}
		const unsigned char nFolded = nByte >= 'A' && nByte <= 'Z' ? nByte + 'a' - 'A' : nByte;
		pOutput[iByte] = static_cast<char>( nFolded );
		nHash = SIRHashOps::fnv32Append( nHash, nFolded );
	}
	return true;
}

static uint32_t valueBytes( SIRConsoleValueType eType ) noexcept
{
	constexpr uint8_t szSizes[] = { sizeof( bool ), sizeof( int32_t ), sizeof( uint32_t ), sizeof( int64_t ), sizeof( uint64_t ), sizeof( float ), sizeof( double ), sizeof( SIRStringAtom ) };
	return szSizes[static_cast<uint32_t>( eType )];
}

SIRConsoleAlias *SIRConsoleAlias::constructAutomatic(
	void *pStorage,
	const SIRConsoleObjectDesc& rDesc,
	const Initializer& rInitializer,
	SIRConsoleSystem& rSystem
) noexcept
{
	const SIRStringAtom target = rSystem.canonicalName( rInitializer.target, false );
	if ( !target.isValid() ) {
		return nullptr;
	}

	return ::new ( pStorage ) SIRConsoleAlias( rDesc, target, rInitializer.bDeprecated );
}

SIRAutoConsoleObjectBase::SIRAutoConsoleObjectBase( const SIRAutoConsoleObjectDesc& rDesc ) noexcept
	: m_desc( rDesc ), m_pNext( s_pFirst )
{
	s_pFirst = this;
}

SIRAutoConsoleObjectBase::~SIRAutoConsoleObjectBase( void ) noexcept
{
	assert( m_pObject == nullptr );
	SIRAutoConsoleObjectBase **ppLink = &s_pFirst;
	while ( *ppLink != this ) {
		ppLink = &( *ppLink )->m_pNext;
	}
	*ppLink = m_pNext;
}

ConsoleResult SIRAutoConsoleObjectBase::activate( const SIRConsoleObjectDesc& rDesc, SIRConsoleSystem& rSystem ) noexcept
{
	if ( isActive() ) {
		return ConsoleResult::ConsoleBusy;
	}
	const ConsoleResult eThread = rSystem.checkThread();
	if ( eThread != ConsoleResult::ConsoleOk ) {
		return eThread;
	}
	const size_t nBytes = getStorageSize();
	const size_t nAlignment = getStorageAlignment();
	void *pStorage = rSystem.allocateObject( nBytes, nAlignment );
	if ( !pStorage ) {
		return ConsoleResult::ConsoleCapacity;
	}

	SIRConsoleObject *pObject = constructObject( pStorage, rDesc, rSystem );
	if ( !pObject ) {
		rSystem.freeObject( pStorage, nBytes, nAlignment );
		return ConsoleResult::ConsoleInvalid;
	}
	const ConsoleResult eResult = rSystem.registerObject( *pObject );
	if ( eResult != ConsoleResult::ConsoleOk ) {
		destroyObject( *pObject );
		rSystem.freeObject( pStorage, nBytes, nAlignment );
		return eResult;
	}

	m_pObject = pObject;
	m_pSystem = &rSystem;
	rSystem.m_Entries[pObject->m_iSlot].pDeclaration = this;
	if ( pObject->getKind() == SIRConsoleObjectKind::Variable ) {
		const uint32_t iValue = static_cast<SIRConsoleVariableBase *>( pObject )->m_iValueSlot;
		m_pMainValue = rSystem.m_MainValues[iValue].szBytes;
		m_pRenderValue = rSystem.m_RenderValues[iValue].szBytes;
	}
	return ConsoleResult::ConsoleOk;
}

void SIRAutoConsoleObjectBase::deactivate( void ) noexcept
{
	deactivate( false );
}

void SIRAutoConsoleObjectBase::deactivate( bool bKeepState ) noexcept
{
	if ( !m_pObject ) {
		return;
	}
	if ( m_pSystem->checkThread() != ConsoleResult::ConsoleOk || m_pSystem->m_nDispatchDepth != 0 ) {
		abort(); // Lifetime violation: the declaration cannot safely disappear.
	}
	SIRConsoleSystem *pSystem = m_pSystem;
	SIRConsoleObject *pObject = m_pObject;
	pSystem->detachObject( *pObject, bKeepState );
	void *pStorage = destroyObject( *pObject );
	pSystem->freeObject( pStorage, getStorageSize(), getStorageAlignment() );
	m_pObject = nullptr;
	m_pSystem = nullptr;
	m_pMainValue = nullptr;
	m_pRenderValue = nullptr;
}

SIRConsoleSystem::SIRConsoleSystem( const SIRConsoleSystemConfig& rConfig ) noexcept
	: m_Config( rConfig ),
	  m_Entries( rConfig.pAllocator ), m_MainValues( rConfig.pAllocator ), m_RenderValues( rConfig.pAllocator ), m_FreeValues( rConfig.pAllocator ),
	  m_Overrides( rConfig.pAllocator ), m_NameIndex( rConfig.pAllocator ), m_DirtySlots( rConfig.pAllocator ),
	  m_Sinks( rConfig.pAllocator ), m_CommandScratch( rConfig.pAllocator )
{
}

SIRConsoleSystem::~SIRConsoleSystem() noexcept
{
	if ( m_bInitialized && shutdown() != SIRSystemResult::SystemOk ) {
		abort();
	}
}

bool SIRConsoleSystem::isInitialized( void ) const noexcept
{
	return m_bInitialized;
}

ConsoleResult SIRConsoleSystem::checkThread( void ) const noexcept
{
	if ( !m_bInitialized ) {
		return ConsoleResult::ConsoleNotReady;
	}
	return isMainThread() ? ConsoleResult::ConsoleOk : ConsoleResult::ConsoleWrongThread;
}

bool SIRConsoleSystem::isMainThread( void ) const noexcept
{
	return m_pMainThreadToken == &s_ConsoleThreadToken;
}

void *SIRConsoleSystem::allocateObject( size_t nBytes, size_t nAlignment ) noexcept
{
	void *pMemory = nullptr;
	static_cast<void>( SIRRawStorage::tryAllocate( m_Config.pAllocator, nBytes, nAlignment, &pMemory ) );
	return pMemory;
}

void SIRConsoleSystem::freeObject( void *pMemory, size_t nBytes, size_t nAlignment ) noexcept
{
	SIRRawStorage::deallocate( m_Config.pAllocator, pMemory, nBytes, nAlignment );
}

void SIRConsoleSystem::releaseStorage( void ) noexcept
{
	const SIRContainerAllocator *pAllocator = m_Config.pAllocator;
	m_NameIndex = SIRVector<uint32_t>( pAllocator );
	m_Entries = SIRVector<Entry>( pAllocator );
	m_MainValues = SIRVector<ValueSlot>( pAllocator );
	m_RenderValues = SIRVector<ValueSlot>( pAllocator );
	m_FreeValues = SIRVector<uint32_t>( pAllocator );
	m_Overrides = SIRVector<Override>( pAllocator );
	m_DirtySlots = SIRVector<uint32_t>( pAllocator );
	m_Sinks = SIRVector<SIRConsoleSink>( pAllocator );
	m_CommandBuffer.shutdown();
	m_CommandScratch = SIRVector<char>( pAllocator );
	m_iFreeEntry = INVALID_SLOT;
	m_iFreeOverride = INVALID_SLOT;
}

SIRSystemResult SIRConsoleSystem::initialize( void ) noexcept
{
	if ( m_bInitialized ) {
		return SIRSystemResult::SystemBusy;
	}
	if ( !m_Config.pPool || !m_Config.pPool->isInitialized() || !SIRRawStorage::isValidAllocator( m_Config.pAllocator ) ) {
		return SIRSystemResult::SystemError;
	}
	if ( !m_Config.nObjectCapacity || !m_Config.nVariableCapacity || !m_Config.nCommandsPerUpdate ) {
		return SIRSystemResult::SystemError;
	}
	if ( !m_Config.nMaxStatementBytes || m_Config.nMaxStatementBytes > m_Config.nCommandBufferBytes || m_Config.nMaxStatementBytes == UINT32_MAX ) {
		return SIRSystemResult::SystemError;
	}
	const uint32_t nCapacity = m_Config.nObjectCapacity;
	if ( nCapacity > ( UINT32_MAX >> 2U ) ) {
		return SIRSystemResult::SystemError;
	}
	uint32_t nBuckets = 1;
	while ( nBuckets < nCapacity * 2U ) {
		nBuckets <<= 1U;
	}
	const uint32_t nValues = m_Config.nVariableCapacity;
	const bool bValues = m_Entries.resize( nCapacity ) && m_MainValues.resize( nValues ) && m_RenderValues.resize( nValues );
	const bool bIndex = bValues && m_NameIndex.resize( nBuckets ) && m_DirtySlots.reserve( nValues );
	const bool bHistory = bIndex && m_Overrides.resize( m_Config.nOverrideCapacity ) && m_Sinks.reserve( m_Config.nSinkCapacity );
	const bool bScratch = bHistory && m_FreeValues.reserve( nValues ) && m_CommandScratch.resize( m_Config.nMaxStatementBytes + 1 );
	const bool bCommands = bScratch && m_CommandBuffer.initialize( m_Config.nCommandBufferBytes, m_Config.pAllocator );
	if ( !bCommands ) {
		releaseStorage();
		return SIRSystemResult::SystemError;
	}
	for ( uint32_t& rBucket : m_NameIndex ) {
		rBucket = INVALID_SLOT;
	}
	for ( uint32_t iSlot = nCapacity; iSlot != 0; ) {
		--iSlot;
		m_Entries[iSlot] = {};
		m_Entries[iSlot].iNext = m_iFreeEntry;
		m_iFreeEntry = iSlot;
	}
	for ( uint32_t iValue = nValues; iValue != 0; ) {
		--iValue;
		static_cast<void>( m_FreeValues.push_back( iValue ) );
	}
	for ( uint32_t iSlot = m_Overrides.size(); iSlot != 0; ) {
		--iSlot;
		m_Overrides[iSlot].iNext = m_iFreeOverride;
		m_iFreeOverride = iSlot;
	}
	m_pMainThreadToken = &s_ConsoleThreadToken;
	m_bInitialized = true;
	m_bSealed = false;
	m_bSinksDirty = false;
	m_nFrame = 0;
	m_nResumeFrame = 0;

	if ( registerBuiltins() != ConsoleResult::ConsoleOk || activateDeclarations( UINT32_MAX ) != ConsoleResult::ConsoleOk ) {
		static_cast<void>( shutdown() );
		return SIRSystemResult::SystemError;
	}
	if ( m_Config.pLogger && !m_Config.bHeadless ) {
		if ( !m_LogSink.initialize( m_Config.nLogCapacity, m_Config.pAllocator, m_Config.nLogTextBytes ) || m_Config.pLogger->attachSink( m_LogSink ) != SIRLogSinkResult::LogSinkOk ) {
			// No logger was attached; release the registry directly.
			for ( uint32_t iSlot = 0; iSlot < m_Entries.size(); ++iSlot ) {
				releaseEntry( iSlot, false );
			}
			m_LogSink.shutdown();
			releaseStorage();
			m_bInitialized = false;
			return SIRSystemResult::SystemError;
		}
		m_bLogAttached = true;
	}
	m_CommandBuffer.startAccepting();
	return SIRSystemResult::SystemOk;
}

SIRSystemResult SIRConsoleSystem::shutdown( void ) noexcept
{
	if ( !m_bInitialized ) {
		return SIRSystemResult::SystemOk;
	}
	if ( checkThread() != ConsoleResult::ConsoleOk || m_nDispatchDepth != 0 ) {
		return SIRSystemResult::SystemBusy;
	}
	m_CommandBuffer.stopAccepting();
	if ( m_bLogAttached ) {
		if ( m_Config.pLogger->detachSink( m_LogSink ) == SIRLogSinkResult::LogSinkBusy ) {
			return SIRSystemResult::SystemBusy;
		}
		m_bLogAttached = false;
	}
	for ( uint32_t iSlot = 0; iSlot < m_Entries.size(); ++iSlot ) {
		releaseEntry( iSlot, false );
	}
	m_LogSink.shutdown();
	releaseStorage();
	m_bInitialized = false;
	return SIRSystemResult::SystemOk;
}

void SIRConsoleSystem::update( float fDeltaSeconds ) noexcept
{
	static_cast<void>( fDeltaSeconds );
	if ( checkThread() != ConsoleResult::ConsoleOk || m_nDispatchDepth != 0 ) {
		return;
	}
	++m_nFrame;
	if ( m_CommandBuffer.hasPending() ) {
		pumpCommands();
	}
	if ( m_bSinksDirty ) {
		callSinks();
	}
}

SIRStringAtom SIRConsoleSystem::canonicalName( SIRStringView name, bool bFind ) const noexcept
{
	char szName[MAX_CONSOLE_NAME_BYTES];
	uint32_t nHash;
	if ( !normalizeName( name, szName, nHash ) ) {
		return {};
	}
	return bFind ? m_Config.pPool->find( szName, name.size() ) : m_Config.pPool->intern( szName, name.size() );
}

uint32_t SIRConsoleSystem::findCanonicalName( SIRStringView name, uint32_t nHash ) const noexcept
{
	const uint32_t iBucket = nHash & ( m_NameIndex.size() - 1U );
	for ( uint32_t iSlot = m_NameIndex[iBucket]; iSlot != INVALID_SLOT; iSlot = m_Entries[iSlot].iNext ) {
		const Entry& rEntry = m_Entries[iSlot];
		if ( rEntry.nNameHash != nHash ) {
			continue;
		}
		uint32_t nBytes;
		const char *pName = m_Config.pPool->peekRaw( rEntry.name, nBytes );
		char szDecoded[MAX_CONSOLE_NAME_BYTES + 1];
		if ( !pName ) {
			if ( m_Config.pPool->decodeInto( rEntry.name, szDecoded, sizeof( szDecoded ), nBytes ) != SIRStringStatus::StringOk ) {
				continue;
			}
			pName = szDecoded;
		}
		if ( nBytes == name.size() && memcmp( pName, name.data(), nBytes ) == 0 ) {
			return iSlot;
		}
	}
	return INVALID_SLOT;
}

uint32_t SIRConsoleSystem::findName( SIRStringView name ) const noexcept
{
	char szName[MAX_CONSOLE_NAME_BYTES];
	uint32_t nHash;
	return normalizeName( name, szName, nHash ) ? findCanonicalName( { szName, name.size() }, nHash ) : INVALID_SLOT;
}

void SIRConsoleSystem::removeName( const Entry& rEntry ) noexcept
{
	uint32_t *pLink = &m_NameIndex[rEntry.nNameHash & ( m_NameIndex.size() - 1U )];
	while ( &m_Entries[*pLink] != &rEntry ) {
		pLink = &m_Entries[*pLink].iNext;
	}
	*pLink = rEntry.iNext;
}

ConsoleResult SIRConsoleSystem::activateDeclarations( uint32_t nModuleId ) noexcept
{
	const ConsoleResult eThread = checkThread();
	if ( eThread != ConsoleResult::ConsoleOk ) {
		return eThread;
	}
	if ( m_nDispatchDepth != 0 ) {
		return ConsoleResult::ConsoleBusy;
	}
	for ( SIRAutoConsoleObjectBase *pDecl = SIRAutoConsoleObjectBase::getFirst(); pDecl; pDecl = pDecl->getNext() ) {
		const SIRAutoConsoleObjectDesc& rDesc = pDecl->getDesc();
		if ( nModuleId != UINT32_MAX && nModuleId != rDesc.nModuleId ) {
			continue;
		}
		if ( pDecl->isActive() ) {
			if ( pDecl->m_pSystem != this ) {
				return ConsoleResult::ConsoleBusy;
			}
			continue;
		}
		if ( SIRConsoleHasFlags( rDesc.flags, ConsoleFlags::EditorOnly ) && !m_Config.bEditor ) {
			continue;
		}
		SIRConsoleObjectDesc desc{};
		desc.name = canonicalName( rDesc.name, false );
		if ( !desc.name.isValid() ) {
			return ConsoleResult::ConsoleInvalid;
		}
		if ( !rDesc.help.empty() ) {
			desc.help = m_Config.pPool->intern( rDesc.help.data(), rDesc.help.size() );
			if ( !desc.help.isValid() ) {
				return ConsoleResult::ConsoleCapacity;
			}
		}
		if ( !rDesc.group.empty() ) {
			const SIRStringAtom groupName = canonicalName( rDesc.group, true );
			for ( SIRConsoleGroup& rGroup : m_Config.groups ) {
				if ( rGroup.name == groupName && groupName.isValid() ) {
					desc.pGroup = &rGroup;
					break;
				}
			}
			if ( !desc.pGroup ) {
				return ConsoleResult::ConsoleNotFound;
			}
		}
		desc.flags = rDesc.flags;
		desc.nModuleId = rDesc.nModuleId;
		const ConsoleResult eResult = pDecl->activate( desc, *this );
		if ( eResult != ConsoleResult::ConsoleOk ) {
			return eResult;
		}
	}
	return ConsoleResult::ConsoleOk;
}

ConsoleResult SIRConsoleSystem::registerObject( SIRConsoleObject& rObject ) noexcept
{
	const ConsoleResult eThread = checkThread();
	if ( eThread != ConsoleResult::ConsoleOk ) {
		return eThread;
	}
	if ( rObject.isRegistered() || m_nDispatchDepth != 0 ) {
		return ConsoleResult::ConsoleBusy;
	}
	if ( SIRConsoleHasFlags( rObject.getFlags(), ConsoleFlags::EditorOnly ) && !m_Config.bEditor ) {
		return ConsoleResult::ConsoleAccessDenied;
	}
	SIRStringLease lease;
	if ( m_Config.pPool->acquire( rObject.getName(), lease ) != SIRStringStatus::StringOk ) {
		return ConsoleResult::ConsoleInvalid;
	}
	char szName[MAX_CONSOLE_NAME_BYTES];
	uint32_t nNameHash;
	if ( !normalizeName( lease.getView(), szName, nNameHash ) ) {
		return ConsoleResult::ConsoleInvalid;
	}
	const SIRStringAtom name = m_Config.pPool->intern( szName, lease.getView().size() );
	if ( !name.isValid() ) {
		return ConsoleResult::ConsoleInvalid;
	}
	SIRConsoleVariableBase *pVariable = rObject.getKind() == SIRConsoleObjectKind::Variable ? static_cast<SIRConsoleVariableBase *>( &rObject ) : nullptr;
	if ( pVariable && validateValue( *pVariable, pVariable->copyDefault() ) != ConsoleResult::ConsoleOk ) {
		return ConsoleResult::ConsoleOutOfRange;
	}
	if ( pVariable && pVariable->getValueType() == SIRConsoleValueType::String ) {
		SIRStringLease valueLease;
		if ( m_Config.pPool->acquire( unpackConsoleValue<SIRStringAtom>( pVariable->copyDefault() ), valueLease ) != SIRStringStatus::StringOk ) {
			return ConsoleResult::ConsoleInvalid;
		}
	}
	if ( pVariable && m_FreeValues.empty() ) {
		return ConsoleResult::ConsoleCapacity;
	}
	uint32_t iSlot = m_iFreeEntry;
	const uint32_t iExisting = findCanonicalName( { szName, lease.getView().size() }, nNameHash );
	if ( iExisting != INVALID_SLOT ) {
		iSlot = iExisting;
		Entry& rExisting = m_Entries[iSlot];
		if ( !rExisting.bRetained ) {
			return ConsoleResult::ConsoleBusy;
		}
		if ( !pVariable || rExisting.eType != pVariable->getValueType() ) {
			return ConsoleResult::ConsoleTypeMismatch;
		}
	} else {
		if ( iSlot == INVALID_SLOT ) {
			return ConsoleResult::ConsoleCapacity;
		}
		m_iFreeEntry = m_Entries[iSlot].iNext;
		uint32_t& rBucket = m_NameIndex[nNameHash & ( m_NameIndex.size() - 1U )];
		m_Entries[iSlot].iNext = rBucket;
		m_Entries[iSlot].nNameHash = nNameHash;
		rBucket = iSlot;
	}
	Entry& rEntry = m_Entries[iSlot];
	const bool bRetained = rEntry.bRetained;
	rEntry.name = name;
	rEntry.nModuleId = rObject.getModuleId();
	rEntry.pObject = &rObject;
	rEntry.bRetained = false;
	rObject.m_name = name;
	rObject.m_iSlot = iSlot;
	rObject.m_flags &= ConsoleFlags::FlagMask;
	if ( pVariable ) {
		rEntry.eType = pVariable->getValueType();
		const uint32_t iValue = m_FreeValues[m_FreeValues.size() - 1];
		static_cast<void>( m_FreeValues.pop_back() );
		pVariable->m_iValueSlot = iValue;
		// Clear unused high bytes when a slot is reused by a narrower type.
		memset( m_MainValues[iValue].szBytes, 0, sizeof( ValueSlot ) );
		memset( m_RenderValues[iValue].szBytes, 0, sizeof( ValueSlot ) );
		pVariable->bindValues( m_MainValues[iValue].szBytes, m_RenderValues[iValue].szBytes );
		// Re-registration restores compatible history; changed range restrictions
		// may invalidate individual retained assignments.
		uint32_t *pLink = &rEntry.iOverride;
		while ( *pLink != INVALID_SLOT ) {
			Override& rOverride = m_Overrides[*pLink];
			if ( validateValue( *pVariable, rOverride.nBits ) == ConsoleResult::ConsoleOk ) {
				pLink = &rOverride.iNext;
				continue;
			}
			const uint32_t iRemoved = *pLink;
			*pLink = rOverride.iNext;
			rOverride.iNext = m_iFreeOverride;
			m_iFreeOverride = iRemoved;
		}
		refreshWinner( rEntry );
		const ConsoleFlags eDeferredFlags = pVariable->getFlags() & ( ConsoleFlags::RestartRequired | ConsoleFlags::Latch );
		const bool bDeferred = bRetained && m_bSealed && eDeferredFlags != ConsoleFlags::Default;
		if ( bDeferred && SIRConsoleHasFlags( rEntry.eRetainedFlags, ConsoleFlags::Pending ) ) {
			// Reloading a declaration does not implicitly apply a pending value.
			// Restore the committed value and leave the candidate in history.
			const bool bValid = validateValue( *pVariable, rEntry.nRetainedValue ) == ConsoleResult::ConsoleOk;
			++m_nDispatchDepth;
			m_bNotifying = true;
			pVariable->commitValue( bValid ? rEntry.nRetainedValue : pVariable->copyDefault() );
			m_bNotifying = false;
			--m_nDispatchDepth;
			pVariable->m_flags |= ConsoleFlags::Pending;
			if ( bValid ) {
				pVariable->m_flags |= rEntry.eRetainedFlags & ConsoleFlags::SetByMask;
			}
		} else {
			applyWinner( *pVariable, ConsoleFlags::SetNoCallback | ConsoleFlags::SetNoSink );
		}
		// Registration is a quiescent boundary, so initialize all consuming copies.
		const uint64_t nBits = pVariable->copyValue();
		pVariable->publishRender( nBits );
		for ( uint32_t iShadow = 0; iShadow < pVariable->getShadowCount(); ++iShadow ) {
			pVariable->publishShadow( iShadow, nBits );
		}
	}
	return ConsoleResult::ConsoleOk;
}

bool SIRConsoleSystem::owns( const SIRConsoleObject& rObject ) const noexcept
{
	const uint32_t iSlot = rObject.m_iSlot;
	return iSlot < m_Entries.size() && m_Entries[iSlot].pObject == &rObject;
}

SIRConsoleObject *SIRConsoleSystem::findObject( SIRStringView name ) const noexcept
{
	if ( checkThread() != ConsoleResult::ConsoleOk ) {
		return nullptr;
	}
	SIRConsoleObject *pObject = nullptr;
	return resolveObject( name, {}, pObject ) == ConsoleResult::ConsoleOk ? pObject : nullptr;
}

ConsoleResult SIRConsoleSystem::checkAssignment(
	const SIRConsoleVariableBase& rVariable, const SIRConsoleAssignment& rAssignment, ConsoleFlags eAliasFlags
) const noexcept
{
	// Aliases can restrict access; only the target can opt in to replication,
	// scalability or preview. Never grant authority based on alias metadata.
	const ConsoleFlags flags = rVariable.getFlags() | ( eAliasFlags & ( ConsoleFlags::ReadOnly | ConsoleFlags::InitOnly ) );
	const ConsoleFlags eSource = rAssignment.flags & ConsoleFlags::SetByMask;
	const ConsoleFlags options = rAssignment.flags & ConsoleFlags::SetFlagMask;
	if ( ( rAssignment.flags & ( ConsoleFlags::FlagMask | ConsoleFlags::StateMask ) ) != ConsoleFlags::Default ) {
		return ConsoleResult::ConsoleInvalid;
	}
	const bool bTrustedCode = eSource == ConsoleFlags::SetByCode;
	if ( SIRConsoleHasFlags( flags, ConsoleFlags::ReadOnly ) && !bTrustedCode ) {
		return ConsoleResult::ConsoleAccessDenied;
	}
	if ( SIRConsoleHasFlags( flags, ConsoleFlags::InitOnly ) && m_bSealed ) {
		return ConsoleResult::ConsoleAccessDenied;
	}
	if ( SIRConsoleHasFlags( flags, ConsoleFlags::DeveloperOnly ) && !m_Config.bDeveloper ) {
		return ConsoleResult::ConsoleAccessDenied;
	}
	if ( eSource == ConsoleFlags::SetByServer && !SIRConsoleHasFlags( flags, ConsoleFlags::Replicated ) ) {
		return ConsoleResult::ConsoleAccessDenied;
	}
	if ( eSource == ConsoleFlags::SetByScalability && !SIRConsoleHasFlags( flags, ConsoleFlags::Scalability ) ) {
		return ConsoleResult::ConsoleAccessDenied;
	}
	if ( eSource == ConsoleFlags::SetByPreview && ( !m_Config.bEditor || !SIRConsoleHasFlags( flags, ConsoleFlags::Preview ) ) ) {
		return ConsoleResult::ConsoleAccessDenied;
	}
	if ( ( options & ( ConsoleFlags::SetForce | ConsoleFlags::SetBypassLatch ) ) != ConsoleFlags::Default && !bTrustedCode ) {
		return ConsoleResult::ConsoleAccessDenied;
	}
	return ConsoleResult::ConsoleOk;
}

ConsoleResult SIRConsoleSystem::validateValue( SIRConsoleVariableBase& rVariable, uint64_t nBits ) noexcept
{
	// Delegate validation is a cold hook; prevent reentrant registry mutation.
	++m_nDispatchDepth;
	m_bNotifying = true;
	const ConsoleResult eResult = rVariable.validateValue( nBits );
	m_bNotifying = false;
	--m_nDispatchDepth;
	return eResult;
}

ConsoleResult SIRConsoleSystem::assignValue(
	SIRConsoleVariableBase& rVariable, uint64_t nBits, const SIRConsoleAssignment& rAssignment, ConsoleFlags eAliasFlags
) noexcept
{
	const ConsoleResult eThread = checkThread();
	if ( eThread != ConsoleResult::ConsoleOk ) {
		return eThread;
	}
	if ( m_bNotifying ) {
		return ConsoleResult::ConsoleBusy;
	}
	if ( !owns( rVariable ) ) {
		return ConsoleResult::ConsoleNotRegistered;
	}
	const ConsoleResult eAccess = checkAssignment( rVariable, rAssignment, eAliasFlags );
	if ( eAccess != ConsoleResult::ConsoleOk ) {
		return eAccess;
	}
	if ( rVariable.getValueType() == SIRConsoleValueType::String ) {
		SIRStringLease lease;
		if ( m_Config.pPool->acquire( unpackConsoleValue<SIRStringAtom>( nBits ), lease ) != SIRStringStatus::StringOk ) {
			return ConsoleResult::ConsoleInvalid;
		}
	}
	const ConsoleResult eValue = validateValue( rVariable, nBits );
	if ( eValue != ConsoleResult::ConsoleOk ) {
		return eValue;
	}
	return mutateHistory( rVariable, nBits, rAssignment, false );
}

ConsoleResult SIRConsoleSystem::unset( SIRConsoleVariableBase& rVariable, const SIRConsoleAssignment& rAssignment ) noexcept
{
	const ConsoleResult eThread = checkThread();
	if ( eThread != ConsoleResult::ConsoleOk ) {
		return eThread;
	}
	if ( m_bNotifying ) {
		return ConsoleResult::ConsoleBusy;
	}
	if ( !owns( rVariable ) ) {
		return ConsoleResult::ConsoleNotRegistered;
	}
	const ConsoleResult eAccess = checkAssignment( rVariable, rAssignment );
	if ( eAccess != ConsoleResult::ConsoleOk ) {
		return eAccess;
	}
	return mutateHistory( rVariable, 0, rAssignment, true );
}

ConsoleResult SIRConsoleSystem::mutateHistory( SIRConsoleVariableBase& rVariable, uint64_t nBits, const SIRConsoleAssignment& rAssignment, bool bRemove ) noexcept
{
	Entry& rEntry = m_Entries[rVariable.m_iSlot];
	const ConsoleFlags eSource = rAssignment.flags & ConsoleFlags::SetByMask;
	uint32_t *pLink = &rEntry.iOverride;
	while ( *pLink != INVALID_SLOT ) {
		const Override& rOverride = m_Overrides[*pLink];
		if ( rOverride.eSource == eSource && rOverride.nIssuer == rAssignment.nIssuerId ) {
			break;
		}
		pLink = &m_Overrides[*pLink].iNext;
	}
	uint32_t iSlot = *pLink;
	if ( iSlot != INVALID_SLOT ) {
		*pLink = m_Overrides[iSlot].iNext;
	} else if ( bRemove ) {
		return ConsoleResult::ConsoleNotFound;
	} else {
		iSlot = m_iFreeOverride;
		if ( iSlot == INVALID_SLOT ) {
			return ConsoleResult::ConsoleCapacity;
		}
		m_iFreeOverride = m_Overrides[iSlot].iNext;
	}
	Override& rOverride = m_Overrides[iSlot];
	if ( bRemove ) {
		rOverride.iNext = m_iFreeOverride;
		m_iFreeOverride = iSlot;
		if ( rEntry.iWinner == iSlot ) {
			refreshWinner( rEntry );
		}
	} else {
		rOverride = { nBits, rAssignment.nIssuerId, rEntry.iOverride, eSource };
		rEntry.iOverride = iSlot; // Most recent assignment wins ties.
		if ( rEntry.iWinner == INVALID_SLOT || SIRConsoleGetPriority( eSource ) >= SIRConsoleGetPriority( m_Overrides[rEntry.iWinner].eSource ) ) {
			rEntry.iWinner = iSlot;
		}
	}
	const bool bRestart = SIRConsoleHasFlags( rVariable.getFlags(), ConsoleFlags::RestartRequired );
	const bool bLatch = SIRConsoleHasFlags( rVariable.getFlags(), ConsoleFlags::Latch );
	const bool bBypass = SIRConsoleHasFlags( rAssignment.flags, ConsoleFlags::SetBypassLatch );
	if ( m_bSealed && ( bRestart || ( bLatch && !bBypass ) ) ) {
		rVariable.m_flags |= ConsoleFlags::Pending;
		return ConsoleResult::ConsoleOk;
	}
	const uint32_t iForced = !bRemove && SIRConsoleHasFlags( rAssignment.flags, ConsoleFlags::SetForce ) ? iSlot : INVALID_SLOT;
	applyWinner( rVariable, rAssignment.flags, iForced );
	return ConsoleResult::ConsoleOk;
}

void SIRConsoleSystem::refreshWinner( Entry& rEntry ) noexcept
{
	rEntry.iWinner = INVALID_SLOT;
	for ( uint32_t iSlot = rEntry.iOverride; iSlot != INVALID_SLOT; iSlot = m_Overrides[iSlot].iNext ) {
		if ( rEntry.iWinner == INVALID_SLOT || SIRConsoleGetPriority( m_Overrides[iSlot].eSource ) > SIRConsoleGetPriority( m_Overrides[rEntry.iWinner].eSource ) ) {
			rEntry.iWinner = iSlot;
		}
	}
}

void SIRConsoleSystem::applyWinner( SIRConsoleVariableBase& rVariable, ConsoleFlags eOptions, uint32_t iForced ) noexcept
{
	Entry& rEntry = m_Entries[rVariable.m_iSlot];
	const uint32_t iWinner = iForced == INVALID_SLOT ? rEntry.iWinner : iForced;
	const uint64_t nBits = iWinner == INVALID_SLOT ? rVariable.copyDefault() : m_Overrides[iWinner].nBits;
	const ConsoleFlags eSource = iWinner == INVALID_SLOT ? ConsoleFlags::SetByDefault : m_Overrides[iWinner].eSource;
	rVariable.m_flags &= ~( ConsoleFlags::SetByMask | ConsoleFlags::Pending );
	rVariable.m_flags |= eSource;
	// Identical object representations need no virtual commit or callback guard.
	// Different representations (including signed floating zero) retain typed equality.
	uint64_t nCurrent;
	memcpy( &nCurrent, m_MainValues[rVariable.m_iValueSlot].szBytes, sizeof( nCurrent ) );
	if ( nCurrent == nBits ) {
		return;
	}
	++m_nDispatchDepth;
	m_bNotifying = true;
	const bool bChanged = rVariable.commitValue( nBits );
	m_bNotifying = false;
	--m_nDispatchDepth;
	if ( !bChanged ) {
		return;
	}
	++rVariable.m_nRevision;
	rVariable.m_flags |= ConsoleFlags::Modified;
	if ( !rEntry.bDirty ) {
		const bool bAdded = m_DirtySlots.push_back( rVariable.m_iSlot );
		if ( !bAdded ) {
			abort(); // One reserved dirty slot per registered entry.
		}
		rEntry.bDirty = true;
	}
	if ( !SIRConsoleHasFlags( eOptions, ConsoleFlags::SetNoSink ) ) {
		m_bSinksDirty = true;
	}
	if ( rVariable.m_callback.pFunction && !SIRConsoleHasFlags( eOptions, ConsoleFlags::SetNoCallback ) ) {
		++m_nDispatchDepth;
		m_bNotifying = true;
		rVariable.m_callback.pFunction( rVariable.m_callback.pUserData, rVariable );
		m_bNotifying = false;
		--m_nDispatchDepth;
	}
}

void SIRConsoleSystem::sealInitialization( void ) noexcept
{
	if ( checkThread() == ConsoleResult::ConsoleOk ) {
		m_bSealed = true;
	}
}

void SIRConsoleSystem::applyLatched( SIRConsoleGroup *pGroup ) noexcept
{
	if ( checkThread() != ConsoleResult::ConsoleOk || m_nDispatchDepth != 0 ) {
		return;
	}
	for ( Entry& rEntry : m_Entries ) {
		if ( !rEntry.pObject || rEntry.pObject->getKind() != SIRConsoleObjectKind::Variable || rEntry.pObject->getGroup() != pGroup ) {
			continue;
		}
		SIRConsoleVariableBase& rVariable = *static_cast<SIRConsoleVariableBase *>( rEntry.pObject );
		if ( SIRConsoleHasFlags( rVariable.getFlags(), ConsoleFlags::Pending ) && !SIRConsoleHasFlags( rVariable.getFlags(), ConsoleFlags::RestartRequired ) ) {
			applyWinner( rVariable, ConsoleFlags::Default );
		}
	}
}

ConsoleResult SIRConsoleSystem::captureShadows( SIRSpan<SIRConsoleShadowUpdate> output, size_t& nWritten ) noexcept
{
	nWritten = 0;
	const ConsoleResult eThread = checkThread();
	if ( eThread != ConsoleResult::ConsoleOk ) {
		return eThread;
	}
	if ( m_nDispatchDepth != 0 ) {
		return ConsoleResult::ConsoleBusy;
	}
	if ( output.size() < m_DirtySlots.size() ) {
		nWritten = m_DirtySlots.size();
		return ConsoleResult::ConsoleCapacity;
	}
	for ( uint32_t iSlot : m_DirtySlots ) {
		Entry& rEntry = m_Entries[iSlot];
		SIRConsoleVariableBase *pVariable = static_cast<SIRConsoleVariableBase *>( rEntry.pObject );
		uint64_t nBits;
		memcpy( &nBits, m_MainValues[pVariable->m_iValueSlot].szBytes, sizeof( nBits ) );
		output[nWritten++] = { pVariable, nBits };
		rEntry.bDirty = false;
		pVariable->m_flags &= ~ConsoleFlags::Modified;
	}
	m_DirtySlots.clear();
	return ConsoleResult::ConsoleOk;
}

void SIRConsoleSystem::publishShadows( SIRSpan<const SIRConsoleShadowUpdate> updates, SIRConsoleGroup *pGroup ) noexcept
{
	for ( const SIRConsoleShadowUpdate& rUpdate : updates ) {
		SIRConsoleVariableBase& rVariable = *rUpdate.pVariable;
		if ( !pGroup ) {
			memcpy( rVariable.m_pRenderStorage, &rUpdate.nBits, valueBytes( rVariable.getValueType() ) );
		}
		for ( uint32_t iShadow = 0; iShadow < rVariable.getShadowCount(); ++iShadow ) {
			if ( rVariable.getShadowGroup( iShadow ) == pGroup ) {
				rVariable.publishShadow( iShadow, rUpdate.nBits );
			}
		}
	}
}

void SIRConsoleSystem::releaseOverrides( Entry& rEntry ) noexcept
{
	rEntry.iWinner = INVALID_SLOT;
	while ( rEntry.iOverride != INVALID_SLOT ) {
		const uint32_t iSlot = rEntry.iOverride;
		rEntry.iOverride = m_Overrides[iSlot].iNext;
		m_Overrides[iSlot].iNext = m_iFreeOverride;
		m_iFreeOverride = iSlot;
	}
}

void SIRConsoleSystem::detachObject( SIRConsoleObject& rObject, bool bKeepState ) noexcept
{
	const uint32_t iSlot = rObject.m_iSlot;
	Entry& rEntry = m_Entries[iSlot];
	if ( rEntry.bDirty ) {
		for ( uint32_t iDirty = 0; iDirty < m_DirtySlots.size(); ++iDirty ) {
			if ( m_DirtySlots[iDirty] == iSlot ) {
				static_cast<void>( m_DirtySlots.try_erase_swap( iDirty ) );
				break;
			}
		}
	}
	if ( rObject.getKind() == SIRConsoleObjectKind::Variable ) {
		SIRConsoleVariableBase& rVariable = static_cast<SIRConsoleVariableBase&>( rObject );
		rEntry.nRetainedValue = rVariable.copyValue();
		rEntry.eRetainedFlags = rVariable.getFlags();
		rVariable.unbindValues();
		static_cast<void>( m_FreeValues.push_back( rVariable.m_iValueSlot ) );
		rVariable.m_iValueSlot = INVALID_SLOT;
		rVariable.m_callback = {};
	} else {
		bKeepState = false;
	}
	rObject.m_iSlot = INVALID_SLOT;
	rObject.m_flags = ( rObject.m_flags & ConsoleFlags::FlagMask ) | ConsoleFlags::Unregistered;
	rEntry.pObject = nullptr;
	rEntry.pDestroy = nullptr;
	rEntry.pDeclaration = nullptr;
	rEntry.bDirty = false;
	rEntry.bRetained = bKeepState;
	if ( !bKeepState ) {
		releaseOverrides( rEntry );
		removeName( rEntry );
		rEntry = {};
		rEntry.iNext = m_iFreeEntry;
		m_iFreeEntry = iSlot;
	}
}

void SIRConsoleSystem::releaseEntry( uint32_t iSlot, bool bKeepState ) noexcept
{
	Entry& rEntry = m_Entries[iSlot];
	if ( rEntry.pDeclaration ) {
		rEntry.pDeclaration->deactivate( bKeepState );
		return;
	}
	SIRConsoleObject *pObject = rEntry.pObject;
	if ( pObject ) {
		void ( *pDestroy )( SIRConsoleSystem&, SIRConsoleObject& ) noexcept = rEntry.pDestroy;
		detachObject( *pObject, bKeepState );
		if ( pDestroy ) {
			pDestroy( *this, *pObject );
		}
	} else if ( rEntry.bRetained && !bKeepState ) {
		releaseOverrides( rEntry );
		removeName( rEntry );
		rEntry = {};
		rEntry.iNext = m_iFreeEntry;
		m_iFreeEntry = iSlot;
	}
}

ConsoleResult SIRConsoleSystem::unregisterObject( SIRConsoleObject& rObject, bool bKeepState ) noexcept
{
	const ConsoleResult eThread = checkThread();
	if ( eThread != ConsoleResult::ConsoleOk ) {
		return eThread;
	}
	if ( m_nDispatchDepth != 0 ) {
		return ConsoleResult::ConsoleBusy;
	}
	if ( !owns( rObject ) ) {
		return ConsoleResult::ConsoleNotRegistered;
	}
	releaseEntry( rObject.m_iSlot, bKeepState );
	return ConsoleResult::ConsoleOk;
}

ConsoleResult SIRConsoleSystem::unregisterModule( uint32_t nModuleId, bool bKeepState ) noexcept
{
	const ConsoleResult eThread = checkThread();
	if ( eThread != ConsoleResult::ConsoleOk ) {
		return eThread;
	}
	if ( nModuleId == 0 || m_nDispatchDepth != 0 ) {
		return ConsoleResult::ConsoleInvalid;
	}
	for ( uint32_t iSink = m_Sinks.size(); iSink != 0; ) {
		--iSink;
		if ( m_Sinks[iSink].nModuleId == nModuleId ) {
			static_cast<void>( m_Sinks.try_erase_ordered( iSink ) );
		}
	}
	for ( uint32_t iSlot = 0; iSlot < m_Entries.size(); ++iSlot ) {
		SIRConsoleObject *pObject = m_Entries[iSlot].pObject;
		if ( pObject && pObject->getKind() == SIRConsoleObjectKind::Variable ) {
			SIRConsoleVariableBase *pVariable = static_cast<SIRConsoleVariableBase *>( pObject );
			if ( pVariable->m_callback.nModuleId == nModuleId ) {
				pVariable->m_callback = {};
			}
		}
		if ( pObject && pObject->getModuleId() == nModuleId ) {
			releaseEntry( iSlot, bKeepState );
		} else if ( !bKeepState && m_Entries[iSlot].bRetained && m_Entries[iSlot].nModuleId == nModuleId ) {
			releaseEntry( iSlot, false );
		}
	}
	return ConsoleResult::ConsoleOk;
}

ConsoleResult SIRConsoleSystem::setChangeCallback( SIRConsoleVariableBase& rVariable, SIRConsoleChangeCallback callback ) noexcept
{
	const ConsoleResult eThread = checkThread();
	if ( eThread != ConsoleResult::ConsoleOk ) {
		return eThread;
	}
	if ( m_nDispatchDepth != 0 ) {
		return ConsoleResult::ConsoleBusy;
	}
	if ( !owns( rVariable ) ) {
		return ConsoleResult::ConsoleNotRegistered;
	}
	rVariable.m_callback = callback;
	return ConsoleResult::ConsoleOk;
}

ConsoleResult SIRConsoleSystem::addSink( SIRConsoleSink sink ) noexcept
{
	const ConsoleResult eThread = checkThread();
	if ( eThread != ConsoleResult::ConsoleOk ) {
		return eThread;
	}
	if ( !sink.pFunction || m_nDispatchDepth != 0 ) {
		return ConsoleResult::ConsoleInvalid;
	}
	for ( const SIRConsoleSink& rSink : m_Sinks ) {
		if ( rSink.pFunction == sink.pFunction && rSink.pUserData == sink.pUserData ) {
			return ConsoleResult::ConsoleBusy;
		}
	}
	if ( m_Sinks.size() == m_Config.nSinkCapacity || !m_Sinks.push_back( sink ) ) {
		return ConsoleResult::ConsoleCapacity;
	}
	m_bSinksDirty = true;
	return ConsoleResult::ConsoleOk;
}

ConsoleResult SIRConsoleSystem::removeSink( SIRConsoleSink sink ) noexcept
{
	const ConsoleResult eThread = checkThread();
	if ( eThread != ConsoleResult::ConsoleOk ) {
		return eThread;
	}
	if ( m_nDispatchDepth != 0 ) {
		return ConsoleResult::ConsoleBusy;
	}
	for ( uint32_t iSink = 0; iSink < m_Sinks.size(); ++iSink ) {
		if ( m_Sinks[iSink].pFunction == sink.pFunction && m_Sinks[iSink].pUserData == sink.pUserData ) {
			static_cast<void>( m_Sinks.try_erase_ordered( iSink ) );
			return ConsoleResult::ConsoleOk;
		}
	}
	return ConsoleResult::ConsoleNotFound;
}

void SIRConsoleSystem::callSinks( void ) noexcept
{
	if ( checkThread() != ConsoleResult::ConsoleOk || !m_bSinksDirty || m_nDispatchDepth != 0 ) {
		return;
	}
	m_bSinksDirty = false;
	++m_nDispatchDepth;
	m_bNotifying = true;
	for ( const SIRConsoleSink& rSink : m_Sinks ) {
		rSink.pFunction( rSink.pUserData );
	}
	m_bNotifying = false;
	--m_nDispatchDepth;
}

ConsoleResult SIRConsoleSystem::parseAndSet(
	SIRConsoleVariableBase& rVariable, SIRStringView value, const SIRConsoleInvocation& rInvocation, ConsoleFlags eAliasFlags
) noexcept
{
	const SIRConsoleAssignment assignment{ rInvocation.eSetBy, rInvocation.nIssuerId };
	if ( rVariable.getValueType() == SIRConsoleValueType::String ) {
		// Reject forbidden text before consuming permanent string-pool space.
		const ConsoleResult eAccess = checkAssignment( rVariable, assignment, eAliasFlags );
		if ( eAccess != ConsoleResult::ConsoleOk ) {
			return eAccess;
		}
		const SIRStringAtom atom = m_Config.pPool->intern( value.data(), value.size() );
		return atom.isValid() ? assignValue( rVariable, packConsoleValue( atom ), assignment, eAliasFlags ) : ConsoleResult::ConsoleCapacity;
	}
	if ( value.empty() || value.size() >= 128 || isspace( static_cast<unsigned char>( value[0] ) ) ) {
		return ConsoleResult::ConsoleInvalid;
	}
	char szValue[128];
	memcpy( szValue, value.data(), value.size() );
	szValue[value.size()] = '\0';
	char *pEnd = nullptr;
	uint64_t nBits = 0;
	errno = 0;
	switch ( rVariable.getValueType() ) {
	case SIRConsoleValueType::Bool:
		if ( value == SIRStringView( "true" ) || value == SIRStringView( "1" ) ) {
			nBits = packConsoleValue( true );
		} else if ( value == SIRStringView( "false" ) || value == SIRStringView( "0" ) ) {
			nBits = packConsoleValue( false );
		} else {
			return ConsoleResult::ConsoleInvalid;
		}
		pEnd = szValue + value.size();
		break;
	case SIRConsoleValueType::Int32: {
		const long long nValue = strtoll( szValue, &pEnd, 0 );
		if ( nValue < INT32_MIN || nValue > INT32_MAX ) {
			return ConsoleResult::ConsoleOutOfRange;
		}
		nBits = packConsoleValue( static_cast<int32_t>( nValue ) );
		break;
	}
	case SIRConsoleValueType::UInt32: {
		if ( szValue[0] == '-' ) {
			return ConsoleResult::ConsoleOutOfRange;
		}
		const unsigned long long nValue = strtoull( szValue, &pEnd, 0 );
		if ( nValue > UINT32_MAX ) {
			return ConsoleResult::ConsoleOutOfRange;
		}
		nBits = packConsoleValue( static_cast<uint32_t>( nValue ) );
		break;
	}
	case SIRConsoleValueType::Int64:
		nBits = packConsoleValue( static_cast<int64_t>( strtoll( szValue, &pEnd, 0 ) ) );
		break;
	case SIRConsoleValueType::UInt64:
		if ( szValue[0] == '-' ) {
			return ConsoleResult::ConsoleOutOfRange;
		}
		nBits = packConsoleValue( static_cast<uint64_t>( strtoull( szValue, &pEnd, 0 ) ) );
		break;
	case SIRConsoleValueType::Float:
		nBits = packConsoleValue( strtof( szValue, &pEnd ) );
		break;
	case SIRConsoleValueType::Double:
		nBits = packConsoleValue( strtod( szValue, &pEnd ) );
		break;
	default:
		return ConsoleResult::ConsoleTypeMismatch;
	}
	if ( errno == ERANGE ) {
		return ConsoleResult::ConsoleOutOfRange;
	}
	if ( pEnd != szValue + value.size() ) {
		return ConsoleResult::ConsoleInvalid;
	}
	return assignValue( rVariable, nBits, assignment, eAliasFlags );
}

void SIRConsoleSystem::printVariable( const SIRConsoleVariableBase& rVariable, SIRConsoleOutput output ) noexcept
{
	if ( !output.pWrite ) {
		return;
	}
	if ( SIRConsoleHasFlags( rVariable.getFlags(), ConsoleFlags::Sensitive ) ) {
		output.write( "<redacted>" );
		return;
	}
	const uint64_t nBits = rVariable.copyValue();
	char szValue[64];
	int nBytes = 0;
	switch ( rVariable.getValueType() ) {
	case SIRConsoleValueType::Bool:
		output.write( unpackConsoleValue<bool>( nBits ) ? SIRStringView( "true" ) : SIRStringView( "false" ) );
		return;
	case SIRConsoleValueType::Int32:
		nBytes = snprintf( szValue, sizeof( szValue ), "%" PRId32, unpackConsoleValue<int32_t>( nBits ) );
		break;
	case SIRConsoleValueType::UInt32:
		nBytes = snprintf( szValue, sizeof( szValue ), "%" PRIu32, unpackConsoleValue<uint32_t>( nBits ) );
		break;
	case SIRConsoleValueType::Int64:
		nBytes = snprintf( szValue, sizeof( szValue ), "%" PRId64, unpackConsoleValue<int64_t>( nBits ) );
		break;
	case SIRConsoleValueType::UInt64:
		nBytes = snprintf( szValue, sizeof( szValue ), "%" PRIu64, unpackConsoleValue<uint64_t>( nBits ) );
		break;
	case SIRConsoleValueType::Float:
		nBytes = snprintf( szValue, sizeof( szValue ), "%.9g", static_cast<double>( unpackConsoleValue<float>( nBits ) ) );
		break;
	case SIRConsoleValueType::Double:
		nBytes = snprintf( szValue, sizeof( szValue ), "%.17g", unpackConsoleValue<double>( nBits ) );
		break;
	case SIRConsoleValueType::String: {
		SIRStringLease lease;
		if ( m_Config.pPool->acquire( unpackConsoleValue<SIRStringAtom>( nBits ), lease ) == SIRStringStatus::StringOk ) {
			output.write( lease.getView() );
		}
		return;
	}
	}
	if ( nBytes > 0 && static_cast<size_t>( nBytes ) < sizeof( szValue ) ) {
		output.write( SIRStringView( szValue, static_cast<uint32_t>( nBytes ) ) );
	}
}


bool SIRConsoleSystem::canAccess( const SIRConsoleObject& rObject, const SIRConsoleInvocation& rInvocation ) const noexcept
{
	const ConsoleFlags eFlags = rObject.getFlags();
	if ( SIRConsoleHasFlags( eFlags, ConsoleFlags::DeveloperOnly ) && !m_Config.bDeveloper ) {
		return false;
	}
	if ( SIRConsoleHasFlags( eFlags, ConsoleFlags::EditorOnly ) && !m_Config.bEditor ) {
		return false;
	}
	if ( ( rInvocation.eOrigin & SIRConsoleOrigin::Script ) != SIRConsoleOrigin::Local && SIRConsoleHasFlags( eFlags, ConsoleFlags::NoScript ) ) {
		return false;
	}
	return ( rInvocation.eOrigin & SIRConsoleOrigin::Remote ) == SIRConsoleOrigin::Local || !SIRConsoleHasFlags( eFlags, ConsoleFlags::NoRemote );
}

ConsoleResult SIRConsoleSystem::resolveObject(
	SIRStringView name, const SIRConsoleInvocation& rInvocation, SIRConsoleObject *&pObject, ConsoleFlags *pAccessFlags
) const noexcept
{
	pObject = nullptr;
	if ( pAccessFlags ) {
		*pAccessFlags = ConsoleFlags::Default;
	}
	uint32_t iSlot = findName( name );
	for ( uint32_t iHop = 0; iHop < m_Entries.size(); ++iHop ) {
		if ( iSlot == INVALID_SLOT ) {
			return ConsoleResult::ConsoleNotFound;
		}
		SIRConsoleObject *pCandidate = m_Entries[iSlot].pObject;
		if ( !pCandidate ) {
			return ConsoleResult::ConsoleNotFound;
		}
		if ( !canAccess( *pCandidate, rInvocation ) ) {
			return ConsoleResult::ConsoleAccessDenied;
		}
		if ( pAccessFlags ) {
			*pAccessFlags |= pCandidate->getFlags() & ConsoleFlags::FlagMask;
		}
		if ( pCandidate->getKind() != SIRConsoleObjectKind::Alias ) {
			pObject = pCandidate;
			return ConsoleResult::ConsoleOk;
		}
		SIRStringLease lease;
		if ( m_Config.pPool->acquire( static_cast<SIRConsoleAlias *>( pCandidate )->getTarget(), lease ) != SIRStringStatus::StringOk ) {
			return ConsoleResult::ConsoleNotFound;
		}
		iSlot = findName( lease.getView() );
	}
	return ConsoleResult::ConsoleInvalid; // Alias cycle.
}

ConsoleResult SIRConsoleSystem::submit( SIRStringView text, const SIRConsoleInvocation& rInvocation ) noexcept
{
	// Lifecycle initialization is serialized against producer startup. The
	// thread identity stays fixed until every producer has retired.
	if ( isMainThread() && m_nDispatchDepth != 0 ) {
		return ConsoleResult::ConsoleBusy;
	}
	const ConsoleFlags eSource = rInvocation.eSetBy;
	if ( ( eSource & ~ConsoleFlags::SetByMask ) != ConsoleFlags::Default || eSource == ConsoleFlags::SetByCode || eSource == ConsoleFlags::SetByTemp ) {
		return ConsoleResult::ConsoleAccessDenied;
	}
	if ( eSource == ConsoleFlags::SetByServer || ( rInvocation.eOrigin & ~( SIRConsoleOrigin::Script | SIRConsoleOrigin::Remote ) ) != SIRConsoleOrigin::Local ) {
		return ConsoleResult::ConsoleAccessDenied;
	}
	SIRConsoleCommandRecord record{};
	record.invocation = rInvocation;
	return m_CommandBuffer.append( text, record, m_Config.nMaxStatementBytes );
}

ConsoleResult SIRConsoleSystem::append( SIRStringView text ) noexcept
{
	if ( isMainThread() && m_bExecutingText ) {
		return enqueueNested( text, false, false );
	}
	// Notification callbacks originating outside a text dispatch may append
	// ordinary local commands, but cannot submit a forged invocation.
	return m_CommandBuffer.append( text, {}, m_Config.nMaxStatementBytes );
}

ConsoleResult SIRConsoleSystem::insert( SIRStringView text ) noexcept
{
	const ConsoleResult eThread = checkThread();
	if ( eThread != ConsoleResult::ConsoleOk ) {
		return eThread;
	}
	return enqueueNested( text, true, false );
}

ConsoleResult SIRConsoleSystem::enqueueNested( SIRStringView text, bool bFront, bool bScript ) noexcept
{
	SIRConsoleCommandRecord record{};
	if ( m_bExecutingText ) {
		record = m_ActiveRecord;
		if ( record.nDepth >= MAX_EXPANSION_DEPTH ) {
			return ConsoleResult::ConsoleCapacity;
		}
		++record.nDepth;
	}
	if ( bScript ) {
		record.invocation.eOrigin |= SIRConsoleOrigin::Script;
	}
	return bFront ? m_CommandBuffer.insert( text, record, m_Config.nMaxStatementBytes ) : m_CommandBuffer.append( text, record, m_Config.nMaxStatementBytes );
}

ConsoleResult SIRConsoleSystem::executeNow( SIRStringView text, SIRConsoleOutput output ) noexcept
{
	const ConsoleResult eThread = checkThread();
	if ( eThread != ConsoleResult::ConsoleOk ) {
		return eThread;
	}
	if ( m_nDispatchDepth != 0 ) {
		return ConsoleResult::ConsoleBusy;
	}
	if ( text.empty() || !text.data() || memchr( text.data(), 0, text.size() ) ) {
		return ConsoleResult::ConsoleInvalid;
	}
	uint32_t iCursor = 0;
	SIRStringView statement;
	const ConsoleResult eFirst = SIRConsoleCommandBuffer::nextStatement( text, iCursor, statement );
	if ( eFirst != ConsoleResult::ConsoleOk || statement.empty() ) {
		return ConsoleResult::ConsoleInvalid;
	}
	SIRStringView trailing;
	const ConsoleResult eTrailing = SIRConsoleCommandBuffer::nextStatement( text, iCursor, trailing );
	if ( eTrailing != ConsoleResult::ConsoleOk || !trailing.empty() ) {
		return ConsoleResult::ConsoleInvalid;
	}
	if ( statement.size() > m_Config.nMaxStatementBytes ) {
		return ConsoleResult::ConsoleCapacity;
	}
	memcpy( m_CommandScratch.data(), statement.data(), statement.size() );
	m_bImmediate = true;
	const ConsoleResult eResult = dispatch( SIRStringView( m_CommandScratch.data(), statement.size() ), {}, output );
	m_bImmediate = false;
	return eResult;
}

ConsoleResult SIRConsoleSystem::dispatch( SIRStringView text, const SIRConsoleCommandRecord& rRecord, SIRConsoleOutput output ) noexcept
{
	SIRStringView szTokens[MAX_ARGUMENTS + 1];
	uint32_t nTokens = 0;
	const ConsoleResult eResult = SIRConsoleCommandBuffer::tokenize( SIRSpan<char>( m_CommandScratch.data(), text.size() ), SIRSpan<SIRStringView>( szTokens, MAX_ARGUMENTS + 1 ), nTokens );
	if ( eResult != ConsoleResult::ConsoleOk ) {
		return eResult;
	}
	if ( nTokens == 0 ) {
		return ConsoleResult::ConsoleOk;
	}
	if ( !output.pWrite ) {
		output = { &writeOutput, this };
	}
	m_ActiveRecord = rRecord;
	m_bExecutingText = true;
	++m_nDispatchDepth;
	const ConsoleResult eDispatch = dispatchObject( SIRSpan<const SIRStringView>( szTokens, nTokens ), output );
	--m_nDispatchDepth;
	m_bExecutingText = false;
	return eDispatch;
}

ConsoleResult SIRConsoleSystem::dispatchObject( SIRSpan<const SIRStringView> tokens, SIRConsoleOutput output ) noexcept
{
	SIRConsoleObject *pObject = nullptr;
	ConsoleFlags eAccessFlags = ConsoleFlags::Default;
	const ConsoleResult eResult = resolveObject( tokens[0], m_ActiveRecord.invocation, pObject, &eAccessFlags );
	if ( eResult != ConsoleResult::ConsoleOk ) {
		return eResult;
	}
	const bool bSensitive = SIRConsoleHasFlags( eAccessFlags, ConsoleFlags::Sensitive );
	if ( tokens.size() == 2 && tokens[1] == SIRStringView( "?" ) ) {
		printHelp( *pObject, output );
		return ConsoleResult::ConsoleOk;
	}
	if ( pObject->getKind() == SIRConsoleObjectKind::Command ) {
		const SIRConsoleCommandContext context{ *this, SIRSpan<const SIRStringView>( tokens.data() + 1, tokens.size() - 1 ), bSensitive ? SIRConsoleOutput{} : output, m_ActiveRecord.invocation };
		return static_cast<SIRConsoleCommand *>( pObject )->execute( context );
	}
	SIRConsoleVariableBase& rVariable = *static_cast<SIRConsoleVariableBase *>( pObject );
	if ( tokens.size() == 1 ) {
		if ( bSensitive ) {
			output.write( "<redacted>" );
		} else {
			printVariable( rVariable, output );
		}
		return ConsoleResult::ConsoleOk;
	}
	return tokens.size() == 2 ? parseAndSet( rVariable, tokens[1], m_ActiveRecord.invocation, eAccessFlags ) : ConsoleResult::ConsoleInvalid;
}

void SIRConsoleSystem::pumpCommands( void ) noexcept
{
	for ( uint32_t iCommand = 0; iCommand < m_Config.nCommandsPerUpdate && m_nFrame >= m_nResumeFrame; ++iCommand ) {
		SIRConsoleCommandRecord record;
		if ( !m_CommandBuffer.pop( SIRSpan<char>( m_CommandScratch.data(), m_Config.nMaxStatementBytes ), record ) ) {
			break;
		}
		const ConsoleResult eResult = dispatch( { m_CommandScratch.data(), record.nBytes }, record, {} );
		if ( eResult != ConsoleResult::ConsoleOk ) {
			// Never print submitted text or arguments: they may contain secrets.
			char szError[64];
			const int nBytes = snprintf( szError, sizeof( szError ), "Console command failed (%u)", static_cast<unsigned>( eResult ) );
			if ( nBytes > 0 && static_cast<size_t>( nBytes ) < sizeof( szError ) ) {
				writeOutput( this, { szError, static_cast<uint32_t>( nBytes ) } );
			}
		}
	}
}

void SIRConsoleSystem::writeOutput( void *pContext, SIRStringView text ) noexcept
{
	SIRConsoleSystem& rConsole = *static_cast<SIRConsoleSystem *>( pContext );
	if ( rConsole.m_Config.pLogger ) {
		SIR_LOG_INFO( LogConsole, "{}", fmt::string_view( text.data() ? text.data() : "", text.size() ) );
	}
}

uint32_t SIRConsoleSystem::drainLogs( SIRSpan<SIRConsoleLogRecord> output ) noexcept
{
	if ( checkThread() != ConsoleResult::ConsoleOk || !m_bLogAttached ) {
		return 0;
	}
	return m_LogSink.drain( output.data(), output.size() );
}

void SIRConsoleSystem::scheduleSinks( void ) noexcept
{
	if ( checkThread() == ConsoleResult::ConsoleOk ) {
		m_bSinksDirty = true;
	}
}

ConsoleResult SIRConsoleSystem::registerBuiltins( void ) noexcept
{
	struct Builtin
	{
		const char *pszName;
		const char *pszHelp;
		SIRConsoleCommand::Function pFunction;
	};
	constexpr Builtin szBuiltins[] = {
		{ "set", "set <name> <value>", &cmdSet },
		{ "reset", "reset <name>", &cmdReset },
		{ "wait", "wait [frames]", &cmdWait },
		{ "exec", "exec <virtual-path>", &cmdExec },
		{ "vstr", "vstr <name>", &cmdVstr },
		{ "echo", "echo <text...>", &cmdEcho },
		{ "help", "help [name]", &cmdHelp },
		{ "cmdlist", "cmdlist [prefix]", &cmdList },
		{ "cvarlist", "cvarlist [prefix]", &cvarList }
	};
	for ( const Builtin& rBuiltin : szBuiltins ) {
		const SIRConsoleObjectDesc desc{ canonicalName( rBuiltin.pszName, false ), m_Config.pPool->intern( rBuiltin.pszHelp ) };
		if ( !desc.name.isValid() || !desc.help.isValid() ) {
			return ConsoleResult::ConsoleCapacity;
		}
		void *pStorage = allocateObject( sizeof( SIRConsoleCommand ), alignof( SIRConsoleCommand ) );
		if ( !pStorage ) {
			return ConsoleResult::ConsoleCapacity;
		}
		SIRConsoleCommand *pCommand = ::new ( pStorage ) SIRConsoleCommand( desc, { rBuiltin.pFunction, nullptr } );
		const ConsoleResult eResult = registerObject( *pCommand );
		if ( eResult != ConsoleResult::ConsoleOk ) {
			destroyCommand( *this, *pCommand );
			return eResult;
		}
		m_Entries[pCommand->m_iSlot].pDestroy = &destroyCommand;
	}
	return ConsoleResult::ConsoleOk;
}

void SIRConsoleSystem::destroyCommand( SIRConsoleSystem& rSystem, SIRConsoleObject& rObject ) noexcept
{
	SIRConsoleCommand *pCommand = static_cast<SIRConsoleCommand *>( &rObject );
	pCommand->~SIRConsoleCommand();
	rSystem.freeObject( pCommand, sizeof( SIRConsoleCommand ), alignof( SIRConsoleCommand ) );
}

ConsoleResult SIRConsoleSystem::cmdSet( void *, const SIRConsoleCommandContext& rContext ) noexcept
{
	if ( rContext.arguments.size() != 2 ) {
		return ConsoleResult::ConsoleInvalid;
	}
	SIRConsoleObject *pObject = nullptr;
	SIRConsoleSystem& rConsole = rContext.rConsole;
	ConsoleFlags eAccessFlags = ConsoleFlags::Default;
	const ConsoleResult eResult = rConsole.resolveObject( rContext.arguments[0], rContext.invocation, pObject, &eAccessFlags );
	if ( eResult != ConsoleResult::ConsoleOk ) {
		return eResult;
	}
	if ( pObject->getKind() != SIRConsoleObjectKind::Variable ) {
		return ConsoleResult::ConsoleTypeMismatch;
	}
	return rConsole.parseAndSet( *static_cast<SIRConsoleVariableBase *>( pObject ), rContext.arguments[1], rContext.invocation, eAccessFlags );
}

ConsoleResult SIRConsoleSystem::cmdReset( void *, const SIRConsoleCommandContext& rContext ) noexcept
{
	if ( rContext.arguments.size() != 1 ) {
		return ConsoleResult::ConsoleInvalid;
	}
	SIRConsoleObject *pObject = nullptr;
	SIRConsoleSystem& rConsole = rContext.rConsole;
	ConsoleFlags eAccessFlags = ConsoleFlags::Default;
	const ConsoleResult eResult = rConsole.resolveObject( rContext.arguments[0], rContext.invocation, pObject, &eAccessFlags );
	if ( eResult != ConsoleResult::ConsoleOk ) {
		return eResult;
	}
	if ( pObject->getKind() != SIRConsoleObjectKind::Variable ) {
		return ConsoleResult::ConsoleTypeMismatch;
	}
	if ( SIRConsoleHasFlags( eAccessFlags, ConsoleFlags::NoReset ) ) {
		return ConsoleResult::ConsoleAccessDenied;
	}
	SIRConsoleVariableBase& rVariable = *static_cast<SIRConsoleVariableBase *>( pObject );
	const SIRConsoleAssignment assignment{ rContext.invocation.eSetBy, rContext.invocation.nIssuerId };
	const ConsoleResult eAccess = rConsole.checkAssignment( rVariable, assignment, eAccessFlags );
	return eAccess == ConsoleResult::ConsoleOk ? rConsole.unset( rVariable, assignment ) : eAccess;
}

ConsoleResult SIRConsoleSystem::cmdWait( void *, const SIRConsoleCommandContext& rContext ) noexcept
{
	SIRConsoleSystem& rConsole = rContext.rConsole;
	if ( rConsole.m_bImmediate || rContext.arguments.size() > 1 ) {
		return ConsoleResult::ConsoleInvalid;
	}
	uint64_t nFrames = 1;
	if ( !rContext.arguments.empty() ) {
		const SIRStringView value = rContext.arguments[0];
		if ( value.empty() ) {
			return ConsoleResult::ConsoleInvalid;
		}
		nFrames = 0;
		for ( char nChar : value ) {
			if ( nChar < '0' || nChar > '9' ) {
				return ConsoleResult::ConsoleInvalid;
			}
			const uint32_t nDigit = static_cast<uint32_t>( nChar - '0' );
			if ( nFrames > ( UINT64_MAX - nDigit ) / 10 ) {
				return ConsoleResult::ConsoleOutOfRange;
			}
			nFrames = nFrames * 10 + nDigit;
		}
	}
	if ( nFrames > UINT64_MAX - rConsole.m_nFrame ) {
		return ConsoleResult::ConsoleOutOfRange;
	}
	rConsole.m_nResumeFrame = rConsole.m_nFrame + nFrames;
	return ConsoleResult::ConsoleOk;
}

ConsoleResult SIRConsoleSystem::executeScript( SIRStringView path ) noexcept
{
	if ( !m_Config.pVFS ) {
		return ConsoleResult::ConsoleNotReady;
	}
	SIRVFSPath canonical;
	if ( canonical.tryAssign( path ) != SIRVFSPathResult::VfsPathOk ) {
		return ConsoleResult::ConsoleInvalid;
	}
	SIRVFSFile *pFile = nullptr;
	const SIRFileResult eOpen = m_Config.pVFS->open( canonical, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ), &pFile );
	if ( eOpen != SIRFileResult::FileOk ) {
		return eOpen == SIRFileResult::FileNotFound ? ConsoleResult::ConsoleNotFound : ConsoleResult::ConsoleIoError;
	}
	uint64_t nBytes = 0;
	SIRVector<char> script( m_Config.pAllocator );
	ConsoleResult eResult = ConsoleResult::ConsoleOk;
	if ( pFile->getSize( &nBytes ) != SIRFileResult::FileOk ) {
		eResult = ConsoleResult::ConsoleIoError;
	} else if ( nBytes > m_Config.nMaxScriptBytes ) {
		eResult = ConsoleResult::ConsoleCapacity;
	} else if ( nBytes != 0 && !script.resize( static_cast<uint32_t>( nBytes ) ) ) {
		eResult = ConsoleResult::ConsoleCapacity;
	} else if ( nBytes != 0 ) {
		uint64_t nRead = 0;
		if ( pFile->read( script.data(), nBytes, &nRead ) != SIRFileResult::FileOk || nRead != nBytes ) {
			eResult = ConsoleResult::ConsoleIoError;
		}
	}
	if ( m_Config.pVFS->close( &pFile ) != SIRVFSResult::VfsOk ) {
		return ConsoleResult::ConsoleIoError;
	}
	if ( eResult != ConsoleResult::ConsoleOk ) {
		return eResult;
	}
	return enqueueNested( { script.data(), static_cast<uint32_t>( nBytes ) }, true, true );
}

ConsoleResult SIRConsoleSystem::cmdExec( void *, const SIRConsoleCommandContext& rContext ) noexcept
{
	return rContext.arguments.size() == 1 ? rContext.rConsole.executeScript( rContext.arguments[0] ) : ConsoleResult::ConsoleInvalid;
}

ConsoleResult SIRConsoleSystem::cmdVstr( void *, const SIRConsoleCommandContext& rContext ) noexcept
{
	if ( rContext.arguments.size() != 1 ) {
		return ConsoleResult::ConsoleInvalid;
	}
	SIRConsoleSystem& rConsole = rContext.rConsole;
	SIRConsoleObject *pObject = nullptr;
	ConsoleFlags eAccessFlags = ConsoleFlags::Default;
	const ConsoleResult eResult = rConsole.resolveObject( rContext.arguments[0], rContext.invocation, pObject, &eAccessFlags );
	if ( eResult != ConsoleResult::ConsoleOk ) {
		return eResult;
	}
	if ( SIRConsoleHasFlags( eAccessFlags, ConsoleFlags::Sensitive ) ) {
		return ConsoleResult::ConsoleAccessDenied;
	}
	if ( pObject->getKind() != SIRConsoleObjectKind::Variable ) {
		return ConsoleResult::ConsoleTypeMismatch;
	}
	SIRConsoleVariableBase *pVariable = static_cast<SIRConsoleVariableBase *>( pObject );
	if ( pVariable->getValueType() != SIRConsoleValueType::String ) {
		return ConsoleResult::ConsoleTypeMismatch;
	}
	SIRStringLease lease;
	if ( rConsole.m_Config.pPool->acquire( unpackConsoleValue<SIRStringAtom>( pVariable->copyValue() ), lease ) != SIRStringStatus::StringOk ) {
		return ConsoleResult::ConsoleInvalid;
	}
	return rConsole.enqueueNested( lease.getView(), true, true );
}

ConsoleResult SIRConsoleSystem::cmdEcho( void *, const SIRConsoleCommandContext& rContext ) noexcept
{
	// The lexer compacts argument bytes into command scratch, leaving room for
	// one separating space per adjacent argument (each had a separator).
	uint32_t nBytes = 0;
	for ( uint32_t iArg = 0; iArg < rContext.arguments.size(); ++iArg ) {
		const SIRStringView arg = rContext.arguments[iArg];
		// Arguments are packed together. Move from the back below to avoid
		// overwriting a later argument when reinserting spaces.
		nBytes += arg.size();
	}
	const uint32_t nArgs = rContext.arguments.size();
	if ( nArgs == 0 ) {
		rContext.output.write( "" );
		return ConsoleResult::ConsoleOk;
	}
	// Start at the first argument's address (past command name); the original
	// raw statement has enough space for all separators. No new allocation.
	char *pText = const_cast<char *>( rContext.arguments[0].data() );
	nBytes += nArgs - 1;
	uint32_t iWrite = nBytes;
	for ( uint32_t iArg = nArgs; iArg != 0; ) {
		--iArg;
		const SIRStringView arg = rContext.arguments[iArg];
		iWrite -= arg.size();
		memmove( pText + iWrite, arg.data(), arg.size() );
		if ( iArg != 0 ) {
			pText[--iWrite] = ' ';
		}
	}
	rContext.output.write( { pText, nBytes } );
	return ConsoleResult::ConsoleOk;
}

void SIRConsoleSystem::printHelp( const SIRConsoleObject& rObject, SIRConsoleOutput output ) noexcept
{
	SIRStringLease lease;
	if ( m_Config.pPool->acquire( rObject.getHelp(), lease ) == SIRStringStatus::StringOk ) {
		output.write( lease.getView() );
	} else {
		output.write( "No help available" );
	}
}

ConsoleResult SIRConsoleSystem::listObjects( const SIRConsoleCommandContext& rContext, SIRConsoleObjectKind eKind, bool bAll ) noexcept
{
	if ( rContext.arguments.size() > 1 ) {
		return ConsoleResult::ConsoleInvalid;
	}
	const SIRStringView prefix = rContext.arguments.empty() ? SIRStringView{} : rContext.arguments[0];
	for ( const Entry& rEntry : m_Entries ) {
		const SIRConsoleObject *pObject = rEntry.pObject;
		if ( !pObject || ( !bAll && pObject->getKind() != eKind ) ) {
			continue;
		}
		if ( SIRConsoleHasFlags( pObject->getFlags(), ConsoleFlags::Hidden ) || !canAccess( *pObject, rContext.invocation ) ) {
			continue;
		}
		// An alias must not reveal an inaccessible target in enumeration.
		SIRStringLease lease;
		if ( m_Config.pPool->acquire( pObject->getName(), lease ) != SIRStringStatus::StringOk ) {
			continue;
		}
		const SIRStringView name = lease.getView();
		if ( name.starts_with( prefix ) ) {
			SIRConsoleObject *pResolved = nullptr;
			ConsoleFlags eAccessFlags = ConsoleFlags::Default;
			const ConsoleResult eResult = resolveObject( name, rContext.invocation, pResolved, &eAccessFlags );
			if ( eResult == ConsoleResult::ConsoleOk && !SIRConsoleHasFlags( eAccessFlags, ConsoleFlags::Hidden ) ) {
				rContext.output.write( name );
			}
		}
	}
	return ConsoleResult::ConsoleOk;
}

ConsoleResult SIRConsoleSystem::cmdHelp( void *, const SIRConsoleCommandContext& rContext ) noexcept
{
	SIRConsoleSystem& rConsole = rContext.rConsole;
	if ( rContext.arguments.empty() ) {
		return rConsole.listObjects( rContext, SIRConsoleObjectKind::Command, true );
	}
	if ( rContext.arguments.size() != 1 ) {
		return ConsoleResult::ConsoleInvalid;
	}
	SIRConsoleObject *pObject = nullptr;
	const ConsoleResult eResult = rConsole.resolveObject( rContext.arguments[0], rContext.invocation, pObject );
	if ( eResult == ConsoleResult::ConsoleOk ) {
		rConsole.printHelp( *pObject, rContext.output );
	}
	return eResult;
}

ConsoleResult SIRConsoleSystem::cmdList( void *, const SIRConsoleCommandContext& rContext ) noexcept
{
	return rContext.rConsole.listObjects( rContext, SIRConsoleObjectKind::Command, false );
}

ConsoleResult SIRConsoleSystem::cvarList( void *, const SIRConsoleCommandContext& rContext ) noexcept
{
	return rContext.rConsole.listObjects( rContext, SIRConsoleObjectKind::Variable, false );
}
