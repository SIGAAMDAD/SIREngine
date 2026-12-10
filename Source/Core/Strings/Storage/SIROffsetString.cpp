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

#include <Core/Strings/Storage/SIROffsetString.h>
#include <Core/Strings/SIRStringOps.h>

bool SIROffsetString::tryResolve( SIRStringView table, SIRStringView& view ) const noexcept
{
	if ( !SIRStringOps::isValid( table ) || m_iOffset > table.getSize() ) {
		return false;
	}
	if ( m_nBytes > table.getSize() - m_iOffset ) {
		return false;
	}
	view = { table.getData() == nullptr ? nullptr : table.getData() + m_iOffset, m_nBytes };
	return true;
}

bool SIROffsetString::tryFromBoundaries( uint32_t iBegin, uint32_t iEnd, SIROffsetString& output ) noexcept
{
	if ( iEnd < iBegin ) {
		return false;
	}
	output = SIROffsetString( iBegin, iEnd - iBegin );
	return true;
}
