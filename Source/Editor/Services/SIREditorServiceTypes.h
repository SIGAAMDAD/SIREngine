/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#ifndef __SIR_EDITOR_SERVICE_TYPES_H__
#define __SIR_EDITOR_SERVICE_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <stdint.h>

enum class SIREditorServiceResult : uint32_t
{
	Ok = 0,
	InvalidArgument,
	InvalidState,
	CapacityExceeded,
	Duplicate,
	NotFound,
	Unsupported,
	Stale,
	Conflict,
	Forbidden,
	Cancelled,
	Busy,
	IoError
};

enum class SIREditorCommandScope : uint32_t
{
	Global = 0,
	Workspace,
	Panel,
	FocusedWidget,
	Modal
};

enum class SIREditorCommandRoute : uint32_t
{
	UIAction = 0,
	ModelCommand
};

struct SIREditorObjectKey
{
	uint64_t nProjectEpoch;
	uint64_t nDocumentId;
	uint64_t nObjectId;
	uint32_t nGeneration;
	uint32_t nKind;
};

struct SIREditorActionContext
{
	uint64_t nProjectEpoch;
	uint64_t nViewRevision;
	uint64_t nCapabilities;
	uint32_t nFocusedScope;
	const SIREditorObjectKey *pSelected;
	uint32_t nSelectedCount;
};

struct SIREditorActionRequest;
struct SIREditorActionReceipt;
typedef bool ( *SIREditorCommandHandler )( const void *pUser, const SIREditorActionRequest& request, SIREditorActionReceipt& receipt ) noexcept;

struct SIREditorKeyEvent
{
	uint16_t nKey;
	uint16_t nModifiers;
	bool bPressed;
	bool bRepeat;
	bool bTextCapture;
	bool bModalCapture;
	bool bFocusedWidgetCapture;
	bool bPanelCapture;
};

struct SIREditorSearchHit
{
	char szProvider[32];
	char szStableKey[96];
	char szLabel[128];
	uint32_t nMatchBegin;
	uint32_t nMatchLength;
	int32_t nScore;
	uint64_t nRevision;
	bool bOccupied;
};

enum class SIREditorSearchOperator : uint8_t
{
	Contains = 0,
	Exact,
	Prefix,
	Less,
	LessEqual,
	Greater,
	GreaterEqual
};

enum class SIREditorSearchLiteral : uint8_t
{
	Text = 0,
	Unsigned,
	Date,
	Today,
	Flag
};

enum class SIREditorSearchFlag : uint8_t
{
	None = 0,
	Pinned,
	Symlink,
	Unused
};

enum class SIREditorSearchParseErrorCode : uint8_t
{
	None = 0,
	NullInput,
	QueryTooLong,
	TooManyTokens,
	ValueTooLong,
	MissingField,
	MissingValue,
	UnterminatedQuote,
	UnexpectedCharacter,
	UnknownField,
	UnsupportedOperator,
	InvalidValue
};

struct SIREditorSearchParseError
{
	SIREditorSearchParseErrorCode eCode;
	uint32_t nOffset;
};

struct SIREditorSearchToken
{
	char szField[24];
	char szValue[128];
	uint32_t nOffset;
	SIREditorSearchOperator eOperator;
	SIREditorSearchLiteral eLiteral;
	SIREditorSearchFlag eFlag;
	bool bNegated;
	uint64_t nLiteral; // Byte count, dimension in pixels, or local calendar date as YYYYMMDD.
};

struct SIREditorSearchQuery
{
	SIREditorSearchToken tokens[64];
	uint32_t nTokenCount;
	char szNormalized[512];
	uint32_t nErrorOffset;
	bool bValid;
};

struct SIREditorSearchRequest
{
	uint64_t nProjectEpoch;
	uint64_t nProviderGeneration;
	uint64_t nRequestId;
	uint64_t nSourceRevision;
	uint32_t nScope;
	uint32_t nLimit;
	uint64_t nCursor;
	SIREditorSearchQuery query;
};

struct SIREditorSearchResult
{
	uint64_t nProjectEpoch;
	uint64_t nProviderGeneration;
	uint64_t nRequestId;
	uint64_t nSourceRevision;
	SIREditorServiceResult eResult;
	SIREditorSearchHit *pHits;
	uint32_t nHitCount;
	uint64_t nNextCursor;
	bool bComplete;
};

struct SIREditorNotification
{
	uint64_t nId;
	uint64_t nCreatedFrame;
	uint32_t nSeverity;
	uint32_t nActionCount;
	char szText[256];
	char szActionKeys[2][64];
	bool bDismissed;
	bool bOccupied;
};

struct SIREditorTaskStatus
{
	uint64_t nId;
	uint32_t nGeneration;
	uint64_t nProjectEpoch;
	uint64_t nCompleted;
	uint64_t nTotal;
	uint32_t nStage;
	uint32_t nState;
	uint32_t nDiagnosticId;
	char szLabel[96];
	bool bIndeterminate;
	bool bCanCancel;
	bool bOccupied;
};

struct SIREditorActionRequest
{
	char szCommandKey[64];
	uint64_t nSequence;
	uint64_t nProjectEpoch;
	uint64_t nExpectedRevision;
	uint32_t nPayloadBytes;
	uint8_t payload[64];
};

struct SIREditorActionReceipt
{
	uint64_t nSequence;
	uint64_t nObservedRevision;
	uint64_t nNewRevision;
	SIREditorServiceResult eResult;
	char szReason[96];
};

struct SIREditorCommandDesc
{
	const char *pszStableKey;
	const char *pszLabel;
	const char *pszCategory;
	SIREditorCommandScope eScope;
	SIREditorCommandRoute eRoute;
	uint64_t nRequiredCapabilities;
	uint32_t nFlags;
	SIREditorCommandHandler pfnHandler;
	uint64_t nOwnerId;
	const void *pUser;
};

struct SIREditorCommandRecord
{
	char szStableKey[64];
	char szLabel[96];
	char szCategory[64];
	char szDisabledReason[96];
	SIREditorCommandScope eScope;
	SIREditorCommandRoute eRoute;
	uint64_t nRequiredCapabilities;
	uint32_t nFlags;
	SIREditorCommandHandler pfnHandler;
	uint64_t nOwnerId;
	const void *pUser;
	bool bEnabled;
	bool bChecked;
	bool bOccupied;
};

struct SIREditorShortcutBinding
{
	char szCommandKey[64];
	uint16_t nKey;
	uint16_t nModifiers;
	SIREditorCommandScope eScope;
	bool bRepeatable;
};

#endif // __SIR_EDITOR_SERVICE_TYPES_H__
