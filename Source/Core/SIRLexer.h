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

#ifndef __SIR_LEXER_H__
#define __SIR_LEXER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Strings/SIRString.h>
#include <Core/Containers/Sequences/SIRVector.h>

enum class SIRTokenType : uint32_t
{
};

struct SIRToken
{
	SIRStringView data;
	SIRTokenType eType;
};

class SIRLexer
{
public:
	explicit SIRLexer( const SIRContainerAllocator *pAllocator ) noexcept;
	~SIRLexer() noexcept;

	bool parse( const SIRString& text ) noexcept;
	void clear( void ) noexcept;

	uint32_t getTokenCount( void ) const noexcept;
	const SIRVector<SIRToken>& getTokens( void ) const noexcept;

private:
	SIRVector<SIRToken> m_Tokens;
};

#endif // __SIR_LEXER_H__
