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

#include <Core/Strings/Interning/SIRStringEpoch.h>

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>
#include <Core/Strings/SIRStringOps.h>

SIRStringEpochLease::SIRStringEpochLease( SIRStringEpochLease&& other ) noexcept
	: m_pEpoch( other.m_pEpoch )
{
	other.m_pEpoch = nullptr;
}

SIRStringEpochLease::~SIRStringEpochLease() noexcept
{
	reset();
}

SIRStringEpochLease& SIRStringEpochLease::operator=( SIRStringEpochLease&& other ) noexcept
{
	if ( this != &other ) {
		reset();
		m_pEpoch = other.m_pEpoch;
		other.m_pEpoch = nullptr;
	}
	return *this;
}

bool SIRStringEpochLease::isValid( void ) const noexcept
{
	return m_pEpoch != nullptr;
}

void SIRStringEpochLease::reset( void ) noexcept
{
	if ( m_pEpoch != nullptr ) {
		m_pEpoch->leave();
		m_pEpoch = nullptr;
	}
}

bool SIRStringEpoch::tryEnter( SIRStringEpochLease& lease ) noexcept
{
	if ( lease.isValid() ) {
		return false;
	}
	uint32_t nState = m_nState.load( std::memory_order_relaxed );
	for ( ;; ) {
		if ( ( nState & CLOSED ) != 0 ) {
			return false;
		}
		if ( nState == CLOSED - 1 ) {
			return false;
		}
		if ( m_nState.compare_exchange_weak( nState, nState + 1, std::memory_order_acquire, std::memory_order_relaxed ) ) {
			lease.m_pEpoch = this;
			return true;
		}
	}
}

void SIRStringEpoch::leave( void ) noexcept
{
	m_nState.fetch_sub( 1, std::memory_order_release );
}

bool SIRStringEpoch::close( void ) noexcept
{
	return ( m_nState.fetch_or( CLOSED, std::memory_order_acq_rel ) & ~CLOSED ) == 0;
}

bool SIRStringEpoch::isQuiescent( void ) const noexcept
{
	return m_nState.load( std::memory_order_acquire ) == CLOSED;
}

bool SIRStringEpoch::reopen( void ) noexcept
{
	uint32_t nExpected = CLOSED;
	return m_nState.compare_exchange_strong( nExpected, 0, std::memory_order_release, std::memory_order_relaxed );
}

SIRBiasedString::SIRBiasedString() noexcept
	: m_bOpen( false )
{
	static_cast<void>( m_Epoch.close() );
}

SIRBiasedString::~SIRBiasedString() noexcept
{
	if ( !tryRetire() ) {
		SIR_CHECK( false );
	}
}

SIRBiasedStringLease::~SIRBiasedStringLease() noexcept
{
	reset();
}

SIRStringView SIRBiasedStringLease::getView( void ) const noexcept
{
	return m_pOwner == nullptr ? SIRStringView{ nullptr, 0 } : m_pOwner->m_String.getView();
}

void SIRBiasedStringLease::reset( void ) noexcept
{
	if ( m_pOwner != nullptr ) {
		if ( m_Remote.isValid() ) {
			m_Remote.reset();
		} else {
			--m_pOwner->m_nLocal;
		}
		m_pOwner = nullptr;
	}
}

bool SIRBiasedString::tryAssign( const SIRContainerAllocator *pAllocator, SIRStringView view ) noexcept
{
	if ( m_bOpen || m_nLocal != 0 || !m_Epoch.isQuiescent() ) {
		return false;
	}
	const bool eResult = m_String.tryAssign( pAllocator, view );
	if ( eResult ) {
		m_bOpen = m_Epoch.reopen();
	}
	return eResult;
}

bool SIRBiasedString::tryAcquireLocal( SIRBiasedStringLease& lease ) noexcept
{
	if ( lease.m_pOwner != nullptr ) {
		return false;
	}
	if ( !m_bOpen ) {
		return false;
	}
	if ( m_nLocal == UINT32_MAX ) {
		return false;
	}
	++m_nLocal;
	lease.m_pOwner = this;
	return true;
}

bool SIRBiasedString::tryAcquireRemote( SIRBiasedStringLease& lease ) noexcept
{
	if ( lease.m_pOwner != nullptr ) {
		return false;
	}
	const bool eResult = m_Epoch.tryEnter( lease.m_Remote );
	if ( eResult ) {
		lease.m_pOwner = this;
	}
	return eResult;
}

bool SIRBiasedString::tryRetire( void ) noexcept
{
	m_bOpen = false;
	const bool bDrained = m_Epoch.close();
	if ( !bDrained || m_nLocal != 0 ) {
		return false;
	}
	m_String.reset();
	return true;
}
