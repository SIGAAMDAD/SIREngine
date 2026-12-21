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

#ifndef __SIR_CONSOLE_OBJECT_H__
#define __SIR_CONSOLE_OBJECT_H__

#include "Core/Platform/SIRCompiler.h"
#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include <Core/Console/SIRConsoleTypes.h>
#include <Core/Base/SIRSpan.h>
#include <Core/Strings/Interning/SIRStringPool.h>

/**
 * Shared 32-bit console object representation. Properties occupy bits 0-19,
 * registry state bits 20-23, transient assignment options bits 24-27, and
 * assignment precedence bits 28-31. Only properties, state and the effective
 * value's precedence are retained in an object. Set options belong to a request.
 * SetBy values form an ordered enumeration, not independent flags.
 */
enum class SIRConsoleObjectFlags : uint32_t
{
	/** No special properties or restrictions. */
	Default = 0,

	/** Extracts persistent object properties. */
	FlagMask = 0x000FFFFFu,

	/** Extracts registry-managed object state. */
	StateMask = 0x00F00000u,

	/** Extracts temporary assignment operation options. */
	SetFlagMask = 0x0F000000u,

	/** Extracts the ordered assignment precedence field. */
	SetByMask = 0xF0000000u,

	// Persistent object properties
	/** Prevents external modification. Trusted engine assignments remain subject to lifecycle and
	 * authority checks.
	 */
	ReadOnly = 1u << 0U,

	/** Accepts assignments only before the owning subsystem completes initialization. */
	InitOnly = 1u << 1U,

	/** Restricts access to explicitly enabled developer environments. */
	DeveloperOnly = 1u << 2U,

	/** Restricts registration and access to editor configurations. */
	EditorOnly = 1u << 3U,

	/** Omits the object from listings, discovery and autocompletion; exact-name access still requires
	 * permission.
	 */
	Hidden = 1u << 4U,

	/** Prohibits reads, assignments and execution through scripting interfaces. */
	NoScript = 1u << 5U,

	/** Prohibits access through remote console and remote debugging interfaces. */
	NoRemote = 1u << 6U,

	/** Redacts values and arguments from diagnostic output and history; excludes ordinary persistence
	 * and replication.
	 */
	Sensitive = 1u << 7U,

	/** Persists the user configuration layer, including pending latched or restart values, without
	 * saving temporary overrides.
	 */
	Archive = 1u << 8U,

	/** Omits archived values equal to the registered default; meaningful only with Archive. */
	NoDefault = 1u << 9U,

	/** Preserves the value during bulk registry or group resets. */
	NoReset = 1u << 10U,

	/** Stages an assignment until the owning subsystem reaches its reinitialization boundary. */
	Latch = 1u << 11U,

	/** Permits assignments originating from a registered scalability preset. */
	Scalability = 1u << 12U,

	/** Selects a predefined collection of dependent CVar values. The registry applies them as a batch. */
	ScalabilityGroup = 1u << 13U,

	/** Includes the effective value in applicable shader specialization or shader-cache identity. */
	ShaderChange = 1u << 14U,

	/** Permits temporary overrides from editor platform, device or quality previews. */
	Preview = 1u << 15U,

	/** Exposes permitted client-owned information to the connected server. */
	UserInfo = 1u << 16U,

	/** Exposes permitted server-owned information to clients or server discovery. */
	ServerInfo = 1u << 17U,

	/** Synchronizes a server-authoritative value with clients under network authority rules. */
	Replicated = 1u << 18U,

	/** Stages a value for the next process startup; subsystem reinitialization cannot commit it. */
	RestartRequired = 1u << 19U,

	// Registry-managed state
	/** Inactive registry entry retaining compatible value and identity state. No callbacks or module
	 * bindings may remain live.
	 */
	Unregistered = 1u << 20U,

	/** Configuration placeholder created before its actual declaration is registered. */
	PreRegistered = 1u << 21U,

	/** The authoritative effective value changed since the registry last acknowledged modification. */
	Modified = 1u << 22U,

	/** A requested value is waiting for a latch or process-restart boundary. */
	Pending = 1u << 23U,

	// Transient set options
	/** Suppresses the individual change callback for this request; dirty tracking and shadow
	 * propagation remain active.
	 */
	SetNoCallback = 1u << 24U,

	/** Defers scheduling aggregate notifications for this request; the batch owner must dispatch them
	 * later.
	 */
	SetNoSink = 1u << 25U,

	/** Allows a trusted issuer to bypass precedence, but not access, authority, type or lifecycle
	 * restrictions.
	 */
	SetForce = 1u << 26U,

	/** Allows a trusted issuer to commit at a valid subsystem boundary; never bypasses RestartRequired. */
	SetBypassLatch = 1u << 27U,

	// Assignment precedence (ordered, not combinable)
	/** Registered declaration default. */
	SetByDefault = 0x0u << 28U,

	/** Engine configuration. */
	SetByEngine = 0x1u << 28U,

	/** Plugin default configuration. */
	SetByPlugin = 0x2u << 28U,

	/** Project configuration. */
	SetByProject = 0x3u << 28U,

	/** Scalability preset or group. */
	SetByScalability = 0x4u << 28U,

	/** Hardware or platform profile. */
	SetByDevice = 0x5u << 28U,

	/** Explicit plugin override. */
	SetByPluginOverride = 0x6u << 28U,

	/** Persistent user configuration. */
	SetByUser = 0x7u << 28U,

	/** Current application session. */
	SetBySession = 0x8u << 28U,

	/** Deployed configuration correction. */
	SetByHotfix = 0x9u << 28U,

	/** Temporary editor preview. */
	SetByPreview = 0xAu << 28U,

	/** Process startup arguments. */
	SetByCommandLine = 0xBu << 28U,

	/** Explicit engine-code override. */
	SetByCode = 0xCu << 28U,

	/** Interactive console assignment. */
	SetByConsole = 0xDu << 28U,

	/** Connected server authority; permitted only for applicable replicated variables. */
	SetByServer = 0xEu << 28U,

	/** Scoped highest-priority override; removal restores the next eligible assignment. */
	SetByTemp = 0xFu << 28U,
};

static_assert( sizeof( SIRConsoleObjectFlags ) == sizeof( uint32_t ), "Console flags must remain 32-bit" );
static_assert( ( 0x000FFFFFu | 0x00F00000u | 0x0F000000u | 0xF0000000u ) == UINT32_MAX, "All console flag bits must be covered" );

/** Only use this predicate for independent property, state or operation bits. */
constexpr bool SIRConsoleHasFlags( SIRConsoleObjectFlags flags, SIRConsoleObjectFlags mask ) noexcept
{
	return ( flags & mask ) == mask;
}

constexpr uint32_t SIRConsoleGetPriority( SIRConsoleObjectFlags flags ) noexcept
{
	return static_cast<uint32_t>( flags & SIRConsoleObjectFlags::SetByMask ) >> 28U;
}

class SIRConsoleSystem;
class SIRConsoleGroup;
class SIRConsoleVariableBase;

/** Registered objects share names and metadata, but not value/execution semantics. */
enum class SIRConsoleObjectKind : uint8_t
{
	Variable,
	Command,
	Alias
};

/** String values use immutable, pool-owned atoms, not borrowed text. */
enum class SIRConsoleValueType : uint8_t
{
	Bool,
	Int32,
	UInt32,
	Int64,
	UInt64,
	Float,
	Double,
	String
};

/**
 * Name and help are canonical string-pool identities. Group pointers and
 * object storage must remain valid until registration and queued work end.
 * A null primary group means the main/registry execution domain.
 */
struct SIRConsoleObjectDesc
{
	SIRStringAtom name{};
	SIRStringAtom help{};
	SIRConsoleGroup *pGroup{};
	SIRConsoleObjectFlags flags{ SIRConsoleObjectFlags::Default };
	uint32_t nModuleId{};
};

/** Caller identity and one source priority; transient Set options may be combined. */
struct SIRConsoleAssignment
{
	SIRConsoleObjectFlags flags{ SIRConsoleObjectFlags::SetByCode };
	uint32_t nIssuerId{};
};

/** Registry-owned identity; not copyable because queued work may retain its address. */
class SIRConsoleObject
{
public:
	SIRConsoleObject( const SIRConsoleObject& ) = delete;
	SIRConsoleObject( SIRConsoleObject&& ) = delete;
	virtual ~SIRConsoleObject() noexcept = default;

	SIRConsoleObject& operator=( const SIRConsoleObject& ) = delete;
	SIRConsoleObject& operator=( SIRConsoleObject&& ) = delete;

	SIR_NODISCARD SIRStringAtom getName( void ) const noexcept
	{
		return m_name;
	}

	SIR_NODISCARD SIRStringAtom getHelp( void ) const noexcept
	{
		return m_help;
	}

	SIR_NODISCARD SIRConsoleObjectKind getKind( void ) const noexcept
	{
		return m_eKind;
	}

	SIR_NODISCARD SIRConsoleObjectFlags getFlags( void ) const noexcept
	{
		return m_flags;
	}

	SIR_NODISCARD SIRConsoleGroup *getGroup( void ) const noexcept
	{
		return m_pGroup;
	}

	SIR_NODISCARD uint32_t getModuleId( void ) const noexcept
	{
		return m_nModuleId;
	}

	SIR_NODISCARD bool isRegistered( void ) const noexcept
	{
		return ( m_flags & SIRConsoleObjectFlags::Unregistered ) != static_cast<SIRConsoleObjectFlags>( 0 );
	}

protected:
	SIRConsoleObject( const SIRConsoleObjectDesc& desc, SIRConsoleObjectKind eKind ) noexcept
		: m_name( desc.name ),
		  m_help( desc.help ),
		  m_pGroup( desc.pGroup ),
		  m_flags( ( desc.flags & SIRConsoleObjectFlags::FlagMask ) | SIRConsoleObjectFlags::Unregistered ),
		  m_nModuleId( desc.nModuleId ),
		  m_eKind( eKind )
	{
	}

private:
	friend class SIRConsoleSystem;
	SIRStringAtom m_name;
	SIRStringAtom m_help;
	SIRConsoleGroup *m_pGroup;
	SIRConsoleObjectFlags m_flags;
	uint32_t m_nModuleId;
	SIRConsoleObjectKind m_eKind;
};

/** Non-owning callback binding; the registry drains outstanding calls before unloading its owner. */
struct SIRConsoleChangeCallback
{
	using Function = void ( * )( void *, const SIRConsoleVariableBase& ) noexcept;
	Function pFunction{};
	void *pUserData{};
};

/**
 * Type-erased registry interface. Typed reads do not use these virtual methods.
 * Only the registry may validate, commit and publish values. Pending values,
 * per-issuer priority history and access checks belong to SIRConsoleSystem.
 */
class SIRConsoleVariableBase : public SIRConsoleObject
{
public:
	SIR_NODISCARD SIRConsoleValueType getValueType( void ) const noexcept
	{
		return m_eValueType;
	}

	SIR_NODISCARD uint64_t getRevision( void ) const noexcept
	{
		return m_nRevision;
	}

	SIR_NODISCARD uint32_t getShadowCount( void ) const noexcept
	{
		return m_nShadowCount;
	}

protected:
	SIRConsoleVariableBase( const SIRConsoleObjectDesc& desc, SIRConsoleValueType eType, uint32_t nShadowCount ) noexcept
		: SIRConsoleObject( desc, SIRConsoleObjectKind::Variable ),
		  m_nShadowCount( nShadowCount ),
		  m_eValueType( eType )
	{
	}

private:
	friend class SIRConsoleSystem;
	friend class SIRConsoleGroup;

	// Arguments are exact, live objects of getValueType( void ), checked by the registry.
	virtual void copyValue( void *pValue ) const noexcept = 0;
	virtual void copyDefault( void *pValue ) const noexcept = 0;
	virtual SIRConsoleResult validateValue( const void *pValue ) const noexcept = 0;
	virtual bool commitValue( const void *pValue ) noexcept = 0;
	virtual SIRConsoleGroup *getShadowGroup( uint32_t nSlot ) const noexcept = 0;
	virtual void publishShadow( uint32_t nSlot, const void *pValue ) noexcept = 0;

	uint64_t m_nRevision{};
	SIRConsoleChangeCallback m_callback{};
	uint32_t m_nShadowCount;
	SIRConsoleValueType m_eValueType;
};

/**
 * Preallocated slot for one consuming execution domain. The registry resolves
 * group-to-slot mappings during registration. A domain writes its own slot at
 * an ordered synchronization boundary, before its worker jobs begin reading.
 */
template<typename T>
struct SIRConsoleShadowValue
{
	SIRConsoleGroup *pGroup{};
	T value{};
};

/** Shared storage for owned, reference-backed, bounded and delegated CVars. */
template<typename T>
class SIRConsoleVariableData
{
public:
	SIRConsoleVariableData( const T& initialValue, SIRSpan<SIRConsoleShadowValue<T>> shadows ) noexcept
		: m_defaultValue( initialValue ),
		  m_value( initialValue ),
		  m_shadows( shadows )
	{
		for ( size_t i = 0; i < m_shadows.size(); ++i ) {
			m_shadows[i].value = initialValue;
		}
	}

	SIR_NODISCARD T get( void ) const noexcept
	{
		return m_value;
	}

	SIR_NODISCARD T getDefault( void ) const noexcept
	{
		return m_defaultValue;
	}

	SIR_NODISCARD T getShadow( uint32_t nSlot ) const noexcept
	{
		return m_shadows[nSlot].value;
	}

	SIR_NODISCARD const T *getShadowAddress( uint32_t nSlot ) const noexcept
	{
		return &m_shadows[nSlot].value;
	}

	SIR_NODISCARD SIRConsoleGroup *getShadowGroup( uint32_t nSlot ) const noexcept
	{
		return m_shadows[nSlot].pGroup;
	}

private:
	template<typename>
	friend class SIRConsoleVariable;
	const T m_defaultValue;
	T m_value;
	SIRSpan<SIRConsoleShadowValue<T>> m_shadows;
};

/**
 * Standard typed CVar. Reads are plain loads and require the caller's domain
 * synchronization contract. get( void ) is for the main/registry domain; getShadow( void )
 * and cached shadow addresses are for the matching consuming domain only.
 * The registry owns writes and retains the exact value in each queued update.
 */
template<typename T>
class SIRConsoleVariable : public SIRConsoleVariableBase
{
public:
	static constexpr bool IsSupported = std::is_same_v<T, bool> || std::is_same_v<T, int32_t> || std::is_same_v<T, uint32_t> || std::is_same_v<T, int64_t> ||
		std::is_same_v<T, uint64_t> || std::is_same_v<T, float> || std::is_same_v<T, double> || std::is_same_v<T, SIRStringAtom>;
	static_assert( IsSupported, "Unsupported console variable value type" );

	SIRConsoleVariable( const SIRConsoleObjectDesc& desc, const T& initialValue, SIRSpan<SIRConsoleShadowValue<T>> shadows = {} ) noexcept
		: SIRConsoleVariableBase( desc, valueType(), static_cast<uint32_t>( shadows.size() ) ),
		  m_data( initialValue, shadows )
	{
	}

	SIR_NODISCARD T get( void ) const noexcept
	{
		return m_data.get();
	}

	SIR_NODISCARD T getDefault( void ) const noexcept
	{
		return m_data.getDefault();
	}

	SIR_NODISCARD T getShadow( uint32_t nSlot ) const noexcept
	{
		return m_data.getShadow( nSlot );
	}

	SIR_NODISCARD const T *getShadowAddress( uint32_t nSlot ) const noexcept
	{
		return m_data.getShadowAddress( nSlot );
	}

	SIR_NODISCARD static constexpr SIRConsoleValueType valueType( void ) noexcept
	{
		if constexpr ( std::is_same_v<T, bool> ) {
			return SIRConsoleValueType::Bool;
		} else if constexpr ( std::is_same_v<T, int32_t> ) {
			return SIRConsoleValueType::Int32;
		} else if constexpr ( std::is_same_v<T, uint32_t> ) {
			return SIRConsoleValueType::UInt32;
		} else if constexpr ( std::is_same_v<T, int64_t> ) {
			return SIRConsoleValueType::Int64;
		} else if constexpr ( std::is_same_v<T, uint64_t> ) {
			return SIRConsoleValueType::UInt64;
		} else if constexpr ( std::is_same_v<T, float> ) {
			return SIRConsoleValueType::Float;
		} else if constexpr ( std::is_same_v<T, double> ) {
			return SIRConsoleValueType::Double;
		} else {
			return SIRConsoleValueType::String;
		}
	}

protected:
	// Cold-path extension points. Validation is side-effect-free; apply cannot fail.
	SIR_NODISCARD virtual SIRConsoleResult validate( const T& value ) const noexcept
	{
		if constexpr ( std::is_floating_point_v<T> ) {
			if ( !std::isfinite( value ) ) {
				return SIRConsoleResult::OutOfRange;
			}
		}
		return SIRConsoleResult::Ok;
	}

	virtual void apply( const T& ) noexcept
	{
	}

private:
	void copyValue( void *pValue ) const noexcept final
	{
		*static_cast<T *>( pValue ) = m_data.get();
	}

	void copyDefault( void *pValue ) const noexcept final
	{
		*static_cast<T *>( pValue ) = m_data.getDefault();
	}

	SIRConsoleResult validateValue( const void *pValue ) const noexcept final
	{
		return validate( *static_cast<const T *>( pValue ) );
	}

	SIR_NODISCARD bool commitValue( const void *pValue ) noexcept final
	{
		const T& value = *static_cast<const T *>( pValue );
		if ( m_data.m_value == value ) {
			return false;
		}
		m_data.m_value = value;
		apply( value );
		return true;
	}

	SIR_NODISCARD SIRConsoleGroup *getShadowGroup( uint32_t nSlot ) const noexcept final
	{
		return m_data.getShadowGroup( nSlot );
	}

	void publishShadow( uint32_t nSlot, const void *pValue ) noexcept final
	{
		m_data.m_shadows[nSlot].value = *static_cast<const T *>( pValue );
	}

	SIRConsoleVariableData<T> m_data;
};

/** A CVar exposing external storage. All mutations must pass through the registry. */
template<typename T>
class SIRConsoleVariableRef final : public SIRConsoleVariable<T>
{
public:
	SIRConsoleVariableRef( const SIRConsoleObjectDesc& desc, T& value, SIRSpan<SIRConsoleShadowValue<T>> shadows = {} ) noexcept
		: SIRConsoleVariable<T>( desc, value, shadows ),
		  m_pValue( &value )
	{
	}

protected:
	void apply( const T& value ) noexcept override
	{
		*m_pValue = value;
	}

private:
	T *m_pValue;
};

/** Inclusive numeric range. Invalid values are rejected, never silently clamped. */
template<typename T>
class SIRConsoleVariableRanged final : public SIRConsoleVariable<T>
{
public:
	static_assert( std::is_arithmetic_v<T> && !std::is_same_v<T, bool>, "A ranged CVar requires a numeric type" );

	struct Range
	{
		T minimum;
		T maximum;
	};

	SIRConsoleVariableRanged(
		const SIRConsoleObjectDesc& desc,
		const T& initialValue,
		const Range& range,
		SIRSpan<SIRConsoleShadowValue<T>> shadows = {}
	) noexcept
		: SIRConsoleVariable<T>( desc, initialValue, shadows ),
		  m_range( range )
	{
		assert( validate( initialValue ) == SIRConsoleResult::Ok );
	}

	SIR_NODISCARD const Range& getRange( void ) const noexcept
	{
		return m_range;
	}

protected:
	SIRConsoleResult validate( const T& value ) const noexcept override
	{
		if ( SIRConsoleVariable<T>::validate( value ) != SIRConsoleResult::Ok ) {
			return SIRConsoleResult::OutOfRange;
		}
		return value >= m_range.minimum && value <= m_range.maximum ? SIRConsoleResult::Ok : SIRConsoleResult::OutOfRange;
	}

private:
	Range m_range;
};

/** Boolean view over one bit in a main-domain, externally owned integer. */
class SIRConsoleVariableBitRef final : public SIRConsoleVariable<bool>
{
public:
	struct Binding
	{
		uint32_t *pBits;
		uint32_t nMask;
	};

	SIRConsoleVariableBitRef( const SIRConsoleObjectDesc& desc, const Binding& binding, SIRSpan<SIRConsoleShadowValue<bool>> shadows = {} ) noexcept
		: SIRConsoleVariable<bool>( desc, read( binding ), shadows ),
		  m_binding( binding )
	{
	}

protected:
	void apply( const bool& value ) noexcept override
	{
		if ( value ) {
			*m_binding.pBits |= m_binding.nMask;
		} else {
			*m_binding.pBits &= ~m_binding.nMask;
		}
	}

private:
	static bool read( const Binding& binding ) noexcept
	{
		assert( binding.pBits != nullptr );
		assert( binding.nMask != 0 && ( binding.nMask & ( binding.nMask - 1 ) ) == 0 );
		return ( *binding.pBits & binding.nMask ) != 0;
	}

	Binding m_binding;
};

/**
 * Delegated storage for custom engine properties. The getter supplies the
 * initial value; subsequent reads use the cached typed snapshot. Optional
 * validation is side-effect-free; the setter is a non-failing commit hook.
 * External changes must be submitted through the registry as assignments.
 */
template<typename T>
class SIRConsoleVariableDelegated final : public SIRConsoleVariable<T>
{
public:
	struct Binding
	{
		T ( *pGet )( void * ) noexcept {};
		void ( *pSet )( void *, const T& ) noexcept {};
		SIRConsoleResult ( *pValidate )( void *, const T& ) noexcept {};
		void *pUserData{};
	};

	SIRConsoleVariableDelegated( const SIRConsoleObjectDesc& desc, const Binding& binding, SIRSpan<SIRConsoleShadowValue<T>> shadows = {} ) noexcept
		: SIRConsoleVariable<T>( desc, read( binding ), shadows ),
		  m_binding( binding )
	{
		assert( m_binding.pSet != nullptr );
	}

protected:
	SIRConsoleResult validate( const T& value ) const noexcept override
	{
		const SIRConsoleResult eResult = SIRConsoleVariable<T>::validate( value );
		if ( eResult != SIRConsoleResult::Ok ) {
			return eResult;
		}
		return m_binding.pValidate ? m_binding.pValidate( m_binding.pUserData, value ) : SIRConsoleResult::Ok;
	}

	void apply( const T& value ) noexcept override
	{
		m_binding.pSet( m_binding.pUserData, value );
	}

private:
	static T read( const Binding& binding ) noexcept
	{
		assert( binding.pGet != nullptr );
		return binding.pGet( binding.pUserData );
	}

	Binding m_binding;
};

using SIRConsoleStringVariable = SIRConsoleVariable<SIRStringAtom>;

/** Borrowed output route; valid only while a command is executing. */
struct SIRConsoleOutput
{
	using Function = void ( * )( void *, SIRStringView ) noexcept;
	Function pWrite{};
	void *pUserData{};

	void write( SIRStringView text ) const noexcept
	{
		if ( pWrite ) {
			pWrite( pUserData, text );
		}
	}
};

/**
 * Unified callback context for commands with or without arguments or output.
 * Queued dispatch must own argument bytes until execution completes. Context
 * and argument views must not be retained by the command implementation.
 */
struct SIRConsoleCommandContext
{
	SIRSpan<const SIRStringView> arguments{};
	SIRConsoleOutput output{};
	SIRConsoleGroup *pGroup{};
	uint32_t nIssuerId{};
};

/** One command implementation covers free functions and bound member functions. */
class SIRConsoleCommand final : public SIRConsoleObject
{
public:
	using Function = SIRConsoleResult ( * )( void *, const SIRConsoleCommandContext& ) noexcept;

	struct Binding
	{
		Function pFunction{};
		void *pUserData{};
	};

	SIRConsoleCommand( const SIRConsoleObjectDesc& desc, const Binding& binding ) noexcept
		: SIRConsoleObject( desc, SIRConsoleObjectKind::Command ),
		  m_binding( binding )
	{
		assert( m_binding.pFunction != nullptr );
	}

	template<typename TOwner, SIRConsoleResult ( TOwner::*Method )( const SIRConsoleCommandContext& ) noexcept>
	SIR_NODISCARD static Binding bind( TOwner& owner ) noexcept
	{
		return { &invoke<TOwner, Method>, &owner };
	}

private:
	friend class SIRConsoleSystem;
	friend class SIRConsoleGroup;

	SIR_NODISCARD SIRConsoleResult execute( const SIRConsoleCommandContext& context ) const noexcept
	{
		return m_binding.pFunction( m_binding.pUserData, context );
	}

	template<typename TOwner, SIRConsoleResult ( TOwner::*Method )( const SIRConsoleCommandContext& ) noexcept>
	static SIRConsoleResult invoke( void *pOwner, const SIRConsoleCommandContext& context ) noexcept
	{
		return ( static_cast<TOwner *>( pOwner )->*Method )( context );
	}

	Binding m_binding;
};

/**
 * Alternate name for a command or CVar. Resolve by canonical name through the
 * registry to avoid retaining an address across unregistration. The target's
 * permissions still apply; deprecated aliases may emit a diagnostic.
 */
class SIRConsoleAlias final : public SIRConsoleObject
{
public:
	SIRConsoleAlias( const SIRConsoleObjectDesc& desc, SIRStringAtom target, bool bDeprecated = false ) noexcept
		: SIRConsoleObject( desc, SIRConsoleObjectKind::Alias ),
		  m_target( target ),
		  m_bDeprecated( bDeprecated )
	{
	}

	SIR_NODISCARD SIRStringAtom getTarget( void ) const noexcept
	{
		return m_target;
	}

	SIR_NODISCARD bool isDeprecated( void ) const noexcept
	{
		return m_bDeprecated;
	}

private:
	SIRStringAtom m_target;
	bool m_bDeprecated;
};

/**
 * Static registration metadata. Text is borrowed for the declaration lifetime;
 * use string literals for static objects. The registry resolves these views to
 * atoms and the named group only after Core initialization.
 */
struct SIRAutoConsoleObjectDesc
{
	SIRStringView name{};
	SIRStringView help{};
	SIRStringView group{};
	SIRConsoleObjectFlags flags{ SIRConsoleObjectFlags::Default };
	uint32_t nModuleId{};
};

/**
 * Object-registry integration. Registration borrows the object; on failure it
 * must retain no reference to it. Unregistration synchronously drains queued
 * work, removes all bindings and references, and never destroys the object.
 * Retained CVar state must be stored separately from the wrapper's storage.
 * The system must deactivate its declarations before the system is destroyed.
 */
struct SIRAutoConsoleRegistration
{
	SIRConsoleSystem *pSystem{};
	SIRConsoleResult ( *pRegister )( SIRConsoleSystem&, SIRConsoleObject& ) noexcept {};
	void ( *pUnregister )( SIRConsoleSystem&, SIRConsoleObject& ) noexcept {};
};

/**
 * Intrusive, allocation-free list of deferred console declarations. Static
 * construction links metadata only. The console system walks the list after
 * initialization, resolves descriptors, and activates each object. Late module
 * declarations are activated explicitly by the module loader. List operations,
 * activation and destruction are serialized on the registry/lifecycle thread;
 * registration callbacks must not recursively change this declaration's lifetime.
 */
class SIRAutoConsoleObjectBase
{
public:
	SIRAutoConsoleObjectBase( const SIRAutoConsoleObjectBase& ) = delete;
	SIRAutoConsoleObjectBase& operator=( const SIRAutoConsoleObjectBase& ) = delete;
	SIRAutoConsoleObjectBase( SIRAutoConsoleObjectBase&& ) = delete;
	SIRAutoConsoleObjectBase& operator=( SIRAutoConsoleObjectBase&& ) = delete;

	SIR_NODISCARD static SIRAutoConsoleObjectBase *getFirst( void ) noexcept
	{
		return s_pFirst;
	}

	SIR_NODISCARD SIRAutoConsoleObjectBase *getNext( void ) const noexcept
	{
		return m_pNext;
	}

	SIR_NODISCARD const SIRAutoConsoleObjectDesc& getDesc( void ) const noexcept
	{
		return m_desc;
	}

	SIR_NODISCARD SIRConsoleObject *getObject( void ) noexcept
	{
		return m_pObject;
	}

	SIR_NODISCARD const SIRConsoleObject *getObject( void ) const noexcept
	{
		return m_pObject;
	}

	SIR_NODISCARD bool isActive( void ) const noexcept
	{
		return m_pObject != nullptr;
	}

	/** The resolved descriptor must correspond to getDesc( void ). Failed activation is retryable. */
	SIR_NODISCARD SIRConsoleResult activate( const SIRConsoleObjectDesc& rDesc, const SIRAutoConsoleRegistration& rRegistration ) noexcept
	{
		if ( m_pObject != nullptr ) {
			return SIRConsoleResult::ConsoleBusy;
		}
		if ( rRegistration.pSystem == nullptr || rRegistration.pRegister == nullptr || rRegistration.pUnregister == nullptr ) {
			return SIRConsoleResult::Invalid;
		}

		SIRConsoleObject *pObject = constructObject( rDesc, *rRegistration.pSystem );
		if ( pObject == nullptr ) {
			return SIRConsoleResult::Invalid;
		}

		const SIRConsoleResult eResult = rRegistration.pRegister( *rRegistration.pSystem, *pObject );
		if ( eResult != SIRConsoleResult::Ok ) {
			destroyObject( *pObject );
			return eResult;
		}

		m_registration = rRegistration;
		m_pObject = pObject;
		return SIRConsoleResult::Ok;
	}

	/** Idempotent. The registry must quiesce all consumers before destruction. */
	void deactivate( void ) noexcept
	{
		if ( m_pObject == nullptr ) {
			return;
		}

		m_registration.pUnregister( *m_registration.pSystem, *m_pObject );
		destroyObject( *m_pObject );
		m_pObject = nullptr;
		m_registration = {};
	}

protected:
	explicit SIRAutoConsoleObjectBase( const SIRAutoConsoleObjectDesc& rDesc ) noexcept
		: m_desc( rDesc ),
		  m_pNext( s_pFirst )
	{
		if ( m_pNext != nullptr ) {
			m_pNext->m_pPrevious = this;
		}
		s_pFirst = this;
	}

	/** Derived destructors must deactivate before their typed storage is destroyed. */
	virtual ~SIRAutoConsoleObjectBase( void ) noexcept
	{
		assert( m_pObject == nullptr );
		if ( m_pPrevious != nullptr ) {
			m_pPrevious->m_pNext = m_pNext;
		} else {
			s_pFirst = m_pNext;
		}
		if ( m_pNext != nullptr ) {
			m_pNext->m_pPrevious = m_pPrevious;
		}
	}

private:
	virtual SIRConsoleObject *constructObject( const SIRConsoleObjectDesc& rDesc, SIRConsoleSystem& rSystem ) noexcept = 0;
	virtual void destroyObject( SIRConsoleObject& rObject ) noexcept = 0;

	static inline SIRAutoConsoleObjectBase *s_pFirst = nullptr;
	SIRAutoConsoleObjectDesc m_desc;
	SIRAutoConsoleObjectBase *m_pPrevious{};
	SIRAutoConsoleObjectBase *m_pNext{};
	SIRConsoleObject *m_pObject{};
	SIRAutoConsoleRegistration m_registration{};
};

/**
 * Generic automatic registration for any concrete console object. The wrapper
 * owns fixed, aligned storage for TObject and a copy of a trivial initializer.
 * Construction is deferred until activation; no allocation, string interning,
 * external getter or subsystem access occurs during static initialization.
 *
 * The default factory calls TObject(resolvedDesc, initializer). Supply a
 * custom factory for multiple constructor arguments, reference bindings,
 * shadow spans or values requiring an initialized string pool. A factory must
 * construct exactly one TObject in the supplied storage and return its address,
 * or return nullptr without constructing anything. Borrowed initializer data
 * and external bindings must outlive activation and all registered work.
 */
template<typename TObject, typename TInitializer = const void *>
class SIRAutoConsoleObject final : public SIRAutoConsoleObjectBase
{
public:
	static_assert( std::is_base_of_v<SIRConsoleObject, TObject> && !std::is_abstract_v<TObject>, "A concrete console object is required" );
	static_assert(
		std::is_trivially_copyable_v<TInitializer> && std::is_nothrow_copy_constructible_v<TInitializer>,
		"The initializer must be a trivial, nonthrowing payload"
	);
	static_assert( std::is_nothrow_destructible_v<TObject>, "Console object destruction must not throw" );

	using Factory = TObject *( * )( void *, const SIRConsoleObjectDesc&, TInitializer&, SIRConsoleSystem& ) noexcept;

	SIRAutoConsoleObject( const SIRAutoConsoleObjectDesc& rDesc, const TInitializer& rInitializer, Factory pFactory = &construct ) noexcept
		: SIRAutoConsoleObjectBase( rDesc ),
		  m_initializer( rInitializer ),
		  m_pFactory( pFactory )
	{
	}

	~SIRAutoConsoleObject( void ) noexcept override
	{
		deactivate();
	}

	/** Returns nullptr until activation succeeds. */
	SIR_NODISCARD TObject *get( void ) noexcept
	{
		return static_cast<TObject *>( getObject() );
	}

	SIR_NODISCARD const TObject *get( void ) const noexcept
	{
		return static_cast<const TObject *>( getObject() );
	}

	SIR_NODISCARD TObject *operator->( void ) noexcept
	{
		assert( isActive() );
		return get();
	}

	SIR_NODISCARD const TObject *operator->( void ) const noexcept
	{
		assert( isActive() );
		return get();
	}

private:
	static TObject *construct( void *pStorage, const SIRConsoleObjectDesc& rDesc, TInitializer& rInitializer, SIRConsoleSystem& ) noexcept
	{
		static_assert( std::is_nothrow_constructible_v<TObject, const SIRConsoleObjectDesc&, TInitializer&>, "Supply a factory for this initializer" );
		return ::new ( pStorage ) TObject( rDesc, rInitializer );
	}

	SIRConsoleObject *constructObject( const SIRConsoleObjectDesc& rDesc, SIRConsoleSystem& rSystem ) noexcept override
	{
		if ( m_pFactory == nullptr ) {
			return nullptr;
		}
		return m_pFactory( m_storage, rDesc, m_initializer, rSystem );
	}

	void destroyObject( SIRConsoleObject& rObject ) noexcept override
	{
		static_cast<TObject&>( rObject ).~TObject();
	}

	TInitializer m_initializer;
	Factory m_pFactory;
	alignas( TObject ) unsigned char m_storage[sizeof( TObject )];
};

/** Common declaration aliases; specialized objects use the same generic wrapper. */
template<typename T>
using SIRAutoConsoleVariable = SIRAutoConsoleObject<SIRConsoleVariable<T>, T>;

using SIRAutoConsoleCommand = SIRAutoConsoleObject<SIRConsoleCommand, SIRConsoleCommand::Binding>;

#endif // __SIR_CONSOLE_OBJECT_H__
