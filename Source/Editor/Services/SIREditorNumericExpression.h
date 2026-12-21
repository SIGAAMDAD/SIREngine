/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/

#ifndef __SIR_EDITOR_NUMERIC_EXPRESSION_H__
#define __SIR_EDITOR_NUMERIC_EXPRESSION_H__
#include <Core/SIRPCH.h>
// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
// clang-format on
#include <stdint.h>

enum class SIREditorNumericExpressionResult : uint32_t
{
	Ok = 0,
	InvalidArgument,
	InvalidSyntax,
	DivideByZero,
	Overflow,
	TooComplex
};

struct SIREditorNumericExpressionOutput
{
	double fValue;
	uint32_t nErrorOffset;
	uint32_t nOperationCount;
};

class SIREditorNumericExpression final
{
public:
	static SIREditorNumericExpressionResult evaluate( const char *pszExpression, SIREditorNumericExpressionOutput *pOutput ) noexcept;
};
#endif
