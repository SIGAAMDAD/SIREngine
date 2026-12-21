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

#include <Core/Diagnostics/Logging/SIRLogCategoryRegistry.h>
#include <Core/Algorithms/SIRStringOps.h>
#include <Core/Config/Formats/INI/SIRIni.h>

bool SIRLogCategoryRegistry::initialize( uint32_t nCapacity ) noexcept
{
	if ( !m_Categories.initialize( nCapacity ) ) {
		return false;
	}

	for ( SIRLogCategoryBase *pCategory = SIRLogCategoryBase::first(); pCategory != nullptr; pCategory = pCategory->next() ) {
		if ( m_nCount == nCapacity ) {
			clear();
			return false;
		}
		SIRLogCategoryBase *pShared = find( pCategory->getName() );
		m_Categories[m_nCount++] = pCategory;
		pCategory->m_pState = pShared == nullptr ? pCategory : pShared->getState();
		pCategory->m_nId.store( pShared == nullptr ? m_nCount : pShared->getId(), std::memory_order_relaxed );
	}

	return true;
}

void SIRLogCategoryRegistry::clear( void ) noexcept
{
	for ( uint32_t i = 0; i < m_nCount; ++i ) {
		SIRLogCategoryBase *pCategory = m_Categories[i];
		pCategory->m_pState = pCategory;
		pCategory->m_BootDefault.store( pCategory->m_Default, std::memory_order_relaxed );
		pCategory->m_LastEnabled.store(
			pCategory->m_Default == SIRLogSeverity::LogOff ? SIRLogSeverity::LogTrace : pCategory->m_Default,
			std::memory_order_relaxed
		);
		pCategory->reset();
		pCategory->m_nId.store( 0, std::memory_order_relaxed );
	}
	m_nCount = 0;
	m_Categories.clear();
}

SIRLogCategoryBase *SIRLogCategoryRegistry::find( SIRStringView name ) const noexcept
{
	for ( uint32_t i = 0; i < m_nCount; ++i ) {
		const SIRStringView candidate = m_Categories[i]->getName();
		if ( SIRStringOps::equalsAsciiInsensitive( candidate, name ) ) {
			return m_Categories[i];
		}
	}
	return nullptr;
}

bool SIRLogCategoryRegistry::setSeverity( SIRStringView name, SIRLogSeverity eSeverity ) const noexcept
{
	SIRLogCategoryBase *pCategory = find( name );
	return pCategory != nullptr && pCategory->setSeverity( eSeverity );
}

void SIRLogCategoryRegistry::setGlobal( SIRLogSeverity eSeverity ) noexcept
{
	if ( eSeverity > SIRLogSeverity::LogOff ) {
		return;
	}
	for ( uint32_t i = 0; i < m_nCount; ++i ) {
		SIRLogCategoryBase *pCategory = m_Categories[i];
		static_cast<void>( pCategory->setSeverity( eSeverity ) );
	}
}

void SIRLogCategoryRegistry::reset( void ) noexcept
{
	for ( uint32_t i = 0; i < m_nCount; ++i ) {
		m_Categories[i]->reset();
	}
}

static bool sirParseSeverity( SIRStringView value, SIRLogSeverity& rSeverity ) noexcept
{
	if ( SIRStringOps::equalsAsciiInsensitive( value, "All" ) ) {
		rSeverity = SIRLogSeverity::LogTrace;
		return true;
	}
	if ( SIRStringOps::equalsAsciiInsensitive( value, "None" ) ) {
		rSeverity = SIRLogSeverity::LogOff;
		return true;
	}
	for ( uint8_t i = 0; i <= static_cast<uint8_t>( SIRLogSeverity::LogOff ); ++i ) {
		const SIRLogSeverity e = static_cast<SIRLogSeverity>( i );
		if ( SIRStringOps::equalsAsciiInsensitive( value, sirLogSeverityName( e ) ) ) {
			rSeverity = e;
			return true;
		}
	}
	return false;
}

bool SIRLogCategoryRegistry::setSeverity( SIRStringView name, SIRStringView value ) noexcept
{
	return applyToken( name, value, false );
}

bool SIRLogCategoryRegistry::applyToken( SIRStringView name, SIRStringView value, bool bBoot ) noexcept
{
	const bool bGlobal = SIRStringOps::equalsAsciiInsensitive( name, "Global" );
	if ( !bBoot && value.isEmpty() && SIRStringOps::equalsAsciiInsensitive( name, "Reset" ) ) {
		reset();
		return true;
	}

	SIRLogSeverity eSeverity{};
	const bool bSeverity = sirParseSeverity( value, eSeverity );
	const bool bDefault = SIRStringOps::equalsAsciiInsensitive( value, "Default" );
	const bool bOn = SIRStringOps::equalsAsciiInsensitive( value, "On" );
	const bool bBreak = SIRStringOps::equalsAsciiInsensitive( value, "Break" );
	const bool bToggle = value.isEmpty() || SIRStringOps::equalsAsciiInsensitive( value, "Toggle" );
	if ( !bSeverity && !bBreak && ( bBoot || ( !bDefault && !bOn && !bToggle ) ) ) {
		return false;
	}

	bool bFound = false;
	for ( uint32_t i = 0; i < m_nCount; ++i ) {
		SIRLogCategoryBase *pCategory = m_Categories[i];
		if ( pCategory->getState() != pCategory || ( !bGlobal && !SIRStringOps::equalsAsciiInsensitive( pCategory->getName(), name ) ) ) {
			continue;
		}
		bFound = true;
		if ( bSeverity ) {
			static_cast<void>( bBoot ? pCategory->setBootSeverity( eSeverity ) : pCategory->setSeverity( eSeverity ) );
		} else if ( bBreak ) {
			pCategory->setBreakOnLog( !pCategory->getBreakOnLog() );
		} else if ( bDefault ) {
			pCategory->reset();
		} else if ( bOn ) {
			pCategory->enable();
		} else {
			pCategory->toggle();
		}
	}
	return bFound;
}

bool SIRLogCategoryRegistry::applyIni( SIRSpan<const SIRIniEntry> entries ) noexcept
{
	bool bOk = true;
	// Global level first; category overrides win regardless of file ordering.
	for ( uint32_t nPass = 0; nPass < 2; ++nPass ) {
		for ( size_t i = 0; i < entries.size(); ++i ) {
			const SIRIniEntry& entry = entries[i];
			if ( !SIRStringOps::equalsAsciiInsensitive( SIRStringView::fromCString( entry.szSection, sizeof( entry.szSection ) ), "Logging" ) &&
				 !SIRStringOps::equalsAsciiInsensitive( SIRStringView::fromCString( entry.szSection, sizeof( entry.szSection ) ), "Core.Log" ) ) {
				continue;
			}
			const SIRStringView key = SIRStringView::fromCString( entry.szKey, sizeof( entry.szKey ) );
			if ( SIRStringOps::equalsAsciiInsensitive( key, "Global" ) != ( nPass == 0 ) ) {
				continue;
			}
			if ( entry.pszValue == nullptr || !applyToken( key, { entry.pszValue, entry.nValueBytes }, true ) ) {
				bOk = false;
			}
		}
	}
	return bOk;
}

static bool sirLogSpace( char nByte ) noexcept
{
	return nByte == ' ' || nByte == '\t' || nByte == '\r' || nByte == '\n';
}

bool SIRLogCategoryRegistry::applyCommands( SIRStringView commands, bool bBoot ) noexcept
{
	uint32_t i = 0;
	bool bOk = true;
	while ( i < commands.getSize() ) {
		while ( i < commands.getSize() && ( sirLogSpace( commands.at( i ) ) || commands.at( i ) == ',' ) ) {
			++i;
		}
		if ( i == commands.getSize() ) {
			break;
		}
		uint32_t iName = i;
		while ( i < commands.getSize() && !sirLogSpace( commands.at( i ) ) && commands.at( i ) != ',' ) {
			++i;
		}
		SIRStringView name = commands.substr( iName, i - iName );
		while ( i < commands.getSize() && sirLogSpace( commands.at( i ) ) ) {
			++i;
		}
		if ( SIRStringOps::equalsAsciiInsensitive( name, "Log" ) ) {
			iName = i;
			while ( i < commands.getSize() && !sirLogSpace( commands.at( i ) ) && commands.at( i ) != ',' ) {
				++i;
			}
			name = commands.substr( iName, i - iName );
			while ( i < commands.getSize() && sirLogSpace( commands.at( i ) ) ) {
				++i;
			}
		}
		if ( i == commands.getSize() || commands.at( i ) == ',' ) {
			if ( !applyToken( name, {}, bBoot ) ) {
				bOk = false;
			}
			continue;
		}
		while ( i < commands.getSize() && commands.at( i ) != ',' ) {
			const uint32_t iValue = i;
			while ( i < commands.getSize() && commands.at( i ) != ',' && !sirLogSpace( commands.at( i ) ) ) {
				++i;
			}
			if ( !applyToken( name, commands.substr( iValue, i - iValue ), bBoot ) ) {
				bOk = false;
			}
			while ( i < commands.getSize() && sirLogSpace( commands.at( i ) ) ) {
				++i;
			}
		}
	}
	return bOk;
}
