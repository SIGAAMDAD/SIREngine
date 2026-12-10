#include "SIRResourceLease.h"

SIRResourceLease::SIRResourceLease( SIRResourceLease&& o ) noexcept
{
	*this = std::move( o );
}

SIRResourceLease& SIRResourceLease::operator=( SIRResourceLease&& o ) noexcept
{
	if ( this != &o ) {
		reset();
		m_graph = o.m_graph;
		m_handle = o.m_handle;
		m_slot = o.m_slot;
		m_version = o.m_version;
		o.m_graph = nullptr;
	}
	return *this;
}

void SIRResourceLease::reset() noexcept
{
	if ( m_graph ) {
		m_graph->unlease( m_handle, m_slot, m_version );
	}
	m_graph = nullptr;
	m_handle = {};
	m_slot = UINT32_MAX;
	m_version = 0;
}