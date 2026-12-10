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

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Console/SIRConsoleTypes.h>
#include <Core/Platform/SIREnums.h>
#include <Core/Containers/Views/SIRSpan.h>
#include <Core/Strings/Interning/SIRStringPool.h>

class SIRConsoleSystem;
struct SIRConsoleGroup
{
	SIRStringAtom name{};
};
class SIRConsoleVariableBase;

// Type erasure is used only by registry mutations and ordered publication.
// The value itself has its exact C++ type in the packed hot storage.
template <typename T>
uint64_t packConsoleValue( const T& rValue ) noexcept
{
	static_assert( sizeof( T ) <= sizeof( uint64_t ) && std::is_trivially_copyable_v<T> );
	uint64_t nBits = 0;
	memcpy( &nBits, &rValue, sizeof( T ) );
	return nBits;
}

template <typename T>
T unpackConsoleValue( uint64_t nBits ) noexcept
{
	static_assert( sizeof( T ) <= sizeof( uint64_t ) && std::is_trivially_copyable_v<T> );
	T value{};
	memcpy( &value, &nBits, sizeof( T ) );
	return value;
}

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

	[[nodiscard]] SIRStringAtom getName( void ) const noexcept
	{
		return m_name;
	}

	[[nodiscard]] SIRStringAtom getHelp( void ) const noexcept
	{
		return m_help;
	}

	[[nodiscard]] SIRConsoleObjectKind getKind( void ) const noexcept
	{
		return m_eKind;
	}

	[[nodiscard]] SIRConsoleObjectFlags getFlags( void ) const noexcept
	{
		return m_flags;
	}

	[[nodiscard]] SIRConsoleGroup *getGroup( void ) const noexcept
	{
		return m_pGroup;
	}

	[[nodiscard]] uint32_t getModuleId( void ) const noexcept
	{
		return m_nModuleId;
	}

	[[nodiscard]] bool isRegistered( void ) const noexcept
	{
		return !SIRConsoleHasFlags( m_flags, SIRConsoleObjectFlags::Unregistered );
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
	friend class SIRAutoConsoleObjectBase;
	uint32_t m_iSlot{ UINT32_MAX };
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
	uint32_t nModuleId{};
};

/**
 * Type-erased registry interface. Typed reads do not use these virtual methods.
 * Only the registry may validate, commit and publish values. Pending values,
 * per-issuer priority history and access checks belong to SIRConsoleSystem.
 */
class SIRConsoleVariableBase : public SIRConsoleObject
{
public:
	[[nodiscard]] SIRConsoleValueType getValueType( void ) const noexcept
	{
		return m_eValueType;
	}

	[[nodiscard]] uint64_t getRevision( void ) const noexcept
	{
		return m_nRevision;
	}

	[[nodiscard]] uint32_t getShadowCount( void ) const noexcept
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
	friend struct SIRConsoleGroup;
	friend class SIRAutoConsoleObjectBase;
	template <typename> friend class SIRConsoleVariable;

	// Registry-only operations on validated, typed value representations.
	virtual uint64_t copyValue( void ) const noexcept = 0;
	virtual uint64_t copyDefault( void ) const noexcept = 0;
	virtual SIRConsoleResult validateValue( uint64_t nBits ) const noexcept = 0;
	virtual bool commitValue( uint64_t nBits ) noexcept = 0;
	virtual void bindValues( void *pMain, void *pRender ) noexcept = 0;
	virtual void unbindValues( void ) noexcept = 0;
	virtual void publishRender( uint64_t nBits ) noexcept = 0;
	virtual SIRConsoleGroup *getShadowGroup( uint32_t nSlot ) const noexcept = 0;
	virtual void publishShadow( uint32_t nSlot, uint64_t nBits ) noexcept = 0;

	uint64_t m_nRevision{};
	uint32_t m_iValueSlot{ UINT32_MAX };
	void *m_pRenderStorage{};
	SIRConsoleChangeCallback m_callback{};
	uint32_t m_nShadowCount;
	SIRConsoleValueType m_eValueType;
};

/**
 * Preallocated slot for one consuming execution domain. The registry resolves
 * group-to-slot mappings during registration. A domain writes its own slot at
 * an ordered synchronization boundary, before its worker jobs begin reading.
 */
template <typename T>
struct SIRConsoleShadowValue
{
	SIRConsoleGroup *pGroup{};
	T value{};
};

/**
 * Standard typed CVar. Reads are plain loads and require the caller's domain
 * synchronization contract. get( void ) is for the main/registry domain; getShadow( void )
 * and cached shadow addresses are for the matching consuming domain only.
 * The registry owns writes and retains the exact value in each queued update.
 */
template <typename T>
class SIRConsoleVariable : public SIRConsoleVariableBase
{
public:
	using ValueType = T;
	static constexpr bool IsSupported = std::is_same_v<T, bool> || std::is_same_v<T, int32_t> || std::is_same_v<T, uint32_t> || std::is_same_v<T, int64_t> ||
										std::is_same_v<T, uint64_t> || std::is_same_v<T, float> || std::is_same_v<T, double> ||
										std::is_same_v<T, SIRStringAtom>;
	static_assert( IsSupported, "Unsupported console variable value type" );

	SIRConsoleVariable( const SIRConsoleObjectDesc& desc, const T& initialValue, SIRSpan<SIRConsoleShadowValue<T>> shadows = {} ) noexcept
		: SIRConsoleVariableBase( desc, valueType(), static_cast<uint32_t>( shadows.size() ) ),
		  m_defaultValue( initialValue ),
		  m_shadows( shadows )
	{
	}

	[[nodiscard]] T get( void ) const noexcept
	{
		return *m_pValue;
	}

	[[nodiscard]] T getDefault( void ) const noexcept
	{
		return m_defaultValue;
	}

	// Resolve these addresses once at registration/initialization. They remain
	// stable until unregistration; reads are ordinary typed loads in that domain.
	[[nodiscard]] const T *getValueAddress( void ) const noexcept
	{
		return m_pValue;
	}

	[[nodiscard]] const T *getRenderValueAddress( void ) const noexcept
	{
		return static_cast<const T *>( m_pRenderStorage );
	}

	[[nodiscard]] T getValueOnMainThread( void ) const noexcept
	{
		return *m_pValue;
	}

	[[nodiscard]] T getValueOnRenderThread( void ) const noexcept
	{
		return *static_cast<const T *>( m_pRenderStorage );
	}

	[[nodiscard]] T getShadow( uint32_t nSlot ) const noexcept
	{
		return m_shadows[nSlot].value;
	}

	[[nodiscard]] const T *getShadowAddress( uint32_t nSlot ) const noexcept
	{
		return &m_shadows[nSlot].value;
	}

	[[nodiscard]] static constexpr SIRConsoleValueType valueType( void ) noexcept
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
	virtual SIRConsoleResult validate( const T& value ) const noexcept
	{
		if constexpr ( std::is_floating_point_v<T> ) {
			if ( !std::isfinite( value ) ) {
				return SIRConsoleResult::ConsoleOutOfRange;
			}
		}
		return SIRConsoleResult::ConsoleOk;
	}

	virtual void apply( const T& ) noexcept
	{
	}

private:
	uint64_t copyValue( void ) const noexcept final
	{
		return packConsoleValue( *m_pValue );
	}

	uint64_t copyDefault( void ) const noexcept final
	{
		return packConsoleValue( m_defaultValue );
	}

	SIRConsoleResult validateValue( uint64_t nBits ) const noexcept final
	{
		return validate( unpackConsoleValue<T>( nBits ) );
	}

	bool commitValue( uint64_t nBits ) noexcept final
	{
		const T value = unpackConsoleValue<T>( nBits );
		if ( *m_pValue == value ) {
			return false;
		}

		*m_pValue = value;
		apply( value );
		return true;
	}

	void bindValues( void *pMain, void *pRender ) noexcept final
	{
		m_pValue = ::new ( pMain ) T( m_defaultValue );
		m_pRenderStorage = ::new ( pRender ) T( m_defaultValue );
		for ( SIRConsoleShadowValue<T>& rShadow : m_shadows ) {
			rShadow.value = m_defaultValue;
		}
	}

	void unbindValues( void ) noexcept final
	{
		m_pValue = nullptr;
		m_pRenderStorage = nullptr;
	}

	void publishRender( uint64_t nBits ) noexcept final
	{
		*static_cast<T *>( m_pRenderStorage ) = unpackConsoleValue<T>( nBits );
	}

	SIRConsoleGroup *getShadowGroup( uint32_t nSlot ) const noexcept final
	{
		return m_shadows[nSlot].pGroup;
	}

	void publishShadow( uint32_t nSlot, uint64_t nBits ) noexcept final
	{
		m_shadows[nSlot].value = unpackConsoleValue<T>( nBits );
	}

	const T m_defaultValue;
	T *m_pValue{};
	SIRSpan<SIRConsoleShadowValue<T>> m_shadows;
};

/** A CVar exposing external storage. All mutations must pass through the registry. */
template <typename T>
class SIRConsoleVariableRef final : public SIRConsoleVariable<T>
{
public:
	/** Borrowed reference; the referent must outlive activation and queued work. */
	struct Binding
	{
		Binding( T& rValue ) noexcept
			: m_pValue( &rValue )
		{
		}

	private:
		friend class SIRConsoleVariableRef<T>;
		T *m_pValue;
	};

	SIRConsoleVariableRef( const SIRConsoleObjectDesc& rDesc, const Binding& rBinding ) noexcept
		: SIRConsoleVariableRef( rDesc, *rBinding.m_pValue )
	{
	}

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
template <typename T>
class SIRConsoleVariableRanged final : public SIRConsoleVariable<T>
{
public:
	static_assert( std::is_arithmetic_v<T> && !std::is_same_v<T, bool>, "A ranged CVar requires a numeric type" );

	struct Range
	{
		T minimum;
		T maximum;
	};

	struct Initializer
	{
		T initialValue;
		Range range;
	};

	SIRConsoleVariableRanged( const SIRConsoleObjectDesc& rDesc, const Initializer& rInitializer ) noexcept
		: SIRConsoleVariableRanged( rDesc, rInitializer.initialValue, rInitializer.range )
	{
	}

	SIRConsoleVariableRanged(
		const SIRConsoleObjectDesc& desc,
		const T& initialValue,
		const Range& range,
		SIRSpan<SIRConsoleShadowValue<T>> shadows = {}
	) noexcept
		: SIRConsoleVariable<T>( desc, initialValue, shadows ),
		  m_range( range )
	{
		assert( validate( initialValue ) == SIRConsoleResult::ConsoleOk );
	}

	[[nodiscard]] const Range& getRange( void ) const noexcept
	{
		return m_range;
	}

protected:
	SIRConsoleResult validate( const T& value ) const noexcept override
	{
		if ( SIRConsoleVariable<T>::validate( value ) != SIRConsoleResult::ConsoleOk ) {
			return SIRConsoleResult::ConsoleOutOfRange;
		}
		return value >= m_range.minimum && value <= m_range.maximum ? SIRConsoleResult::ConsoleOk : SIRConsoleResult::ConsoleOutOfRange;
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
template <typename T>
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
		if ( eResult != SIRConsoleResult::ConsoleOk ) {
			return eResult;
		}
		return m_binding.pValidate ? m_binding.pValidate( m_binding.pUserData, value ) : SIRConsoleResult::ConsoleOk;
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
	SIRConsoleSystem& rConsole;
	SIRSpan<const SIRStringView> arguments{};
	SIRConsoleOutput output{};
	SIRConsoleInvocation invocation{};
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

	template <typename TOwner, SIRConsoleResult ( TOwner::*Method )( const SIRConsoleCommandContext& ) noexcept>
	[[nodiscard]] static Binding bind( TOwner& owner ) noexcept
	{
		return { &invoke<TOwner, Method>, &owner };
	}

private:
	friend class SIRConsoleSystem;
	friend struct SIRConsoleGroup;

	[[nodiscard]] SIRConsoleResult execute( const SIRConsoleCommandContext& context ) const noexcept
	{
		return m_binding.pFunction( m_binding.pUserData, context );
	}

	template <typename TOwner, SIRConsoleResult ( TOwner::*Method )( const SIRConsoleCommandContext& ) noexcept>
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
	/** Target text is borrowed until declaration activation. */
	struct Initializer
	{
		SIRStringView target;
		bool bDeprecated{};
	};

	SIRConsoleAlias( const SIRConsoleObjectDesc& desc, SIRStringAtom target, bool bDeprecated = false ) noexcept
		: SIRConsoleObject( desc, SIRConsoleObjectKind::Alias ),
		  m_target( target ),
		  m_bDeprecated( bDeprecated )
	{
	}

	[[nodiscard]] SIRStringAtom getTarget( void ) const noexcept
	{
		return m_target;
	}

	[[nodiscard]] bool isDeprecated( void ) const noexcept
	{
		return m_bDeprecated;
	}

private:
	template <typename, typename> friend class SIRAutoConsoleObject;
	static SIRConsoleAlias *constructAutomatic( void *pStorage, const SIRConsoleObjectDesc& rDesc, const Initializer& rInitializer,
		SIRConsoleSystem& rSystem ) noexcept;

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

/** Static declarations contain metadata and a pointer, never object storage.
 * Activation/deactivation are registry-thread operations. The factory must construct
 * exactly one object at the supplied aligned address, or return nullptr.
 */
class SIRAutoConsoleObjectBase
{
public:
	SIRAutoConsoleObjectBase( const SIRAutoConsoleObjectBase& ) = delete;
	SIRAutoConsoleObjectBase& operator=( const SIRAutoConsoleObjectBase& ) = delete;
	SIRAutoConsoleObjectBase( SIRAutoConsoleObjectBase&& ) = delete;
	SIRAutoConsoleObjectBase& operator=( SIRAutoConsoleObjectBase&& ) = delete;

	[[nodiscard]] static SIRAutoConsoleObjectBase *getFirst( void ) noexcept
	{
		return s_pFirst;
	}
	[[nodiscard]] SIRAutoConsoleObjectBase *getNext( void ) const noexcept
	{
		return m_pNext;
	}
	[[nodiscard]] const SIRAutoConsoleObjectDesc& getDesc( void ) const noexcept
	{
		return m_desc;
	}
	[[nodiscard]] SIRConsoleObject *getObject( void ) noexcept
	{
		return m_pObject;
	}
	[[nodiscard]] const SIRConsoleObject *getObject( void ) const noexcept
	{
		return m_pObject;
	}
	[[nodiscard]] bool isActive( void ) const noexcept
	{
		return m_pObject != nullptr;
	}

	[[nodiscard]] SIRConsoleResult activate( const SIRConsoleObjectDesc& rDesc, SIRConsoleSystem& rSystem ) noexcept;
	void deactivate( void ) noexcept;

protected:
	[[nodiscard]] const void *getMainValueAddress( void ) const noexcept
	{
		return m_pMainValue;
	}
	[[nodiscard]] const void *getRenderValueAddress( void ) const noexcept
	{
		return m_pRenderValue;
	}
	explicit SIRAutoConsoleObjectBase( const SIRAutoConsoleObjectDesc& rDesc ) noexcept;
	virtual ~SIRAutoConsoleObjectBase( void ) noexcept;

private:
	friend class SIRConsoleSystem;
	virtual size_t getStorageSize( void ) const noexcept = 0;
	virtual size_t getStorageAlignment( void ) const noexcept = 0;
	virtual SIRConsoleObject *constructObject( void *pStorage, const SIRConsoleObjectDesc& rDesc, SIRConsoleSystem& rSystem ) noexcept = 0;
	virtual void *destroyObject( SIRConsoleObject& rObject ) noexcept = 0;
	void deactivate( bool bKeepState ) noexcept;

	inline static SIRAutoConsoleObjectBase *s_pFirst = nullptr;
	SIRAutoConsoleObjectDesc m_desc;
	SIRAutoConsoleObjectBase *m_pNext{};
	SIRConsoleObject *m_pObject{};
	SIRConsoleSystem *m_pSystem{};
	const void *m_pMainValue{};
	const void *m_pRenderValue{};
};

template <typename TObject, typename TInitializer = const void *>
class SIRAutoConsoleObject final : public SIRAutoConsoleObjectBase
{
public:
	static_assert( std::is_base_of_v<SIRConsoleObject, TObject> && !std::is_abstract_v<TObject>, "A concrete console object is required" );
	static_assert( std::is_trivially_copyable_v<TInitializer> && std::is_nothrow_copy_constructible_v<TInitializer> );
	static_assert( std::is_nothrow_destructible_v<TObject> );

	using Factory = TObject *( * )( void *, const SIRConsoleObjectDesc&, TInitializer&, SIRConsoleSystem& ) noexcept;

	SIRAutoConsoleObject( const SIRAutoConsoleObjectDesc& rDesc, const TInitializer& rInitializer, Factory pFactory = &construct ) noexcept
		: SIRAutoConsoleObjectBase( rDesc ), m_initializer( rInitializer ), m_pFactory( pFactory )
	{
	}

	~SIRAutoConsoleObject( void ) noexcept override
	{
		deactivate();
	}

	[[nodiscard]] TObject *get( void ) noexcept
	{
		return static_cast<TObject *>( getObject() );
	}
	[[nodiscard]] const TObject *get( void ) const noexcept
	{
		return static_cast<const TObject *>( getObject() );
	}
	[[nodiscard]] TObject *operator->( void ) noexcept
	{
		assert( isActive() );
		return get();
	}
	[[nodiscard]] const TObject *operator->( void ) const noexcept
	{
		assert( isActive() );
		return get();
	}

	template <typename TVariable = TObject>
	[[nodiscard]] typename TVariable::ValueType getValueOnMainThread( void ) const noexcept
	{
		return *std::launder( static_cast<const typename TVariable::ValueType *>( getMainValueAddress() ) );
	}

	template <typename TVariable = TObject>
	[[nodiscard]] typename TVariable::ValueType getValueOnRenderThread( void ) const noexcept
	{
		return *std::launder( static_cast<const typename TVariable::ValueType *>( getRenderValueAddress() ) );
	}

private:
	static TObject *construct( void *pStorage, const SIRConsoleObjectDesc& rDesc, TInitializer& rInitializer, SIRConsoleSystem& rSystem ) noexcept
	{
		if constexpr ( std::is_same_v<TObject, SIRConsoleAlias> && std::is_same_v<TInitializer, SIRConsoleAlias::Initializer> ) {
			return SIRConsoleAlias::constructAutomatic( pStorage, rDesc, rInitializer, rSystem );
		} else {
			static_assert( std::is_nothrow_constructible_v<TObject, const SIRConsoleObjectDesc&, TInitializer&>, "Supply a factory for this initializer" );
			return ::new ( pStorage ) TObject( rDesc, rInitializer );
		}
	}

	size_t getStorageSize( void ) const noexcept override
	{
		return sizeof( TObject );
	}
	size_t getStorageAlignment( void ) const noexcept override
	{
		return alignof( TObject );
	}

	SIRConsoleObject *constructObject( void *pStorage, const SIRConsoleObjectDesc& rDesc, SIRConsoleSystem& rSystem ) noexcept override
	{
		TObject *pObject = m_pFactory ? m_pFactory( pStorage, rDesc, m_initializer, rSystem ) : nullptr;
		if ( pObject && static_cast<void *>( pObject ) != pStorage ) {
			abort(); // The factory contract requires construction in the supplied storage.
		}
		return pObject;
	}

	void *destroyObject( SIRConsoleObject& rObject ) noexcept override
	{
		TObject *pObject = static_cast<TObject *>( &rObject );
		void *pStorage = pObject;
		pObject->~TObject();
		return pStorage;
	}

	TInitializer m_initializer;
	Factory m_pFactory;
};

/** Common declaration aliases; specialized objects use the same generic wrapper. */
template <typename T>
using SIRAutoConsoleVariable = SIRAutoConsoleObject<SIRConsoleVariable<T>, T>;

template <typename T>
using SIRAutoConsoleVariableRef = SIRAutoConsoleObject<SIRConsoleVariableRef<T>, typename SIRConsoleVariableRef<T>::Binding>;

template <typename T>
using SIRAutoConsoleVariableRanged = SIRAutoConsoleObject<SIRConsoleVariableRanged<T>, typename SIRConsoleVariableRanged<T>::Initializer>;

using SIRAutoConsoleVariableBitRef = SIRAutoConsoleObject<SIRConsoleVariableBitRef, SIRConsoleVariableBitRef::Binding>;

template <typename T>
using SIRAutoConsoleVariableDelegated = SIRAutoConsoleObject<SIRConsoleVariableDelegated<T>, typename SIRConsoleVariableDelegated<T>::Binding>;

using SIRAutoConsoleCommand = SIRAutoConsoleObject<SIRConsoleCommand, SIRConsoleCommand::Binding>;
using SIRAutoConsoleAlias = SIRAutoConsoleObject<SIRConsoleAlias, SIRConsoleAlias::Initializer>;

#endif // __SIR_CONSOLE_OBJECT_H__
