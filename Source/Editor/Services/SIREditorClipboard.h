/* MPL-2.0; see repository LICENSE. */
#ifndef __SIR_EDITOR_CLIPBOARD_H__
#define __SIR_EDITOR_CLIPBOARD_H__
#include <Core/SIRPCH.h>
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include "SIREditorPersistenceTypes.h"
enum class SIREditorClipboardKind : uint32_t
{
	None = 0,
	ObjectValues,
	PropertyValues,
	Text
};

struct SIREditorClipboardDesc
{
	uint8_t *pStorage{};
	uint32_t nCapacity{};
};

struct SIREditorClipboardPayload
{
	SIREditorClipboardKind Kind{ SIREditorClipboardKind::None };
	uint32_t nSchema{};
	const uint8_t *pBytes{};
	uint32_t nBytes{};
};

class SIREditorClipboard final
{
public:
	SIREditorClipboard( void ) noexcept;
	SIREditorClipboard( const SIREditorClipboard& ) = delete;
	SIREditorClipboard& operator=( const SIREditorClipboard& ) = delete;
	SIREditorPersistenceResult initialize( const SIREditorClipboardDesc& ) noexcept;
	void shutdown( void ) noexcept;
	SIREditorPersistenceResult copy( const SIREditorClipboardPayload& ) noexcept;
	SIREditorPersistenceResult read( SIREditorClipboardKind, uint32_t, uint8_t *, uint32_t, uint32_t * ) const noexcept;
	void clear( void ) noexcept;
	bool isAvailable( void ) const noexcept;

	SIREditorClipboardKind getKind( void ) const noexcept
	{
		return m_Kind;
	}

	uint32_t getSchema( void ) const noexcept
	{
		return m_nSchema;
	}

private:
	uint8_t *m_pStorage;
	uint32_t m_nCapacity;
	uint32_t m_nBytes;
	uint32_t m_nSchema;
	SIREditorClipboardKind m_Kind;
	bool m_bInitialized;
};
#endif
