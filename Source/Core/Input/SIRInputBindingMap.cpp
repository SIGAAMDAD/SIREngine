#include "SIRInputBindingMap.h"

SIRInputBindingMap::SIRInputBindingMap( void ) noexcept
	: m_Binds( nullptr ),
	  m_RebuildScratch( nullptr )
{
}

SIRInputBindingMap::~SIRInputBindingMap() noexcept = default;

bool SIRInputBindingMap::initialize( const SIRContainerAllocator& rAllocator, uint32_t nCapacity ) noexcept
{
	if ( m_nCapacity != 0 || nCapacity == 0 ) {
		return false;
	}
	SIRVector<SIRInputBinding> scratch( &rAllocator );
	if ( !m_Binds.bind_allocator( rAllocator ) || scratch.reserve( nCapacity ) != true || m_Binds.reserve( nCapacity ) != true ) {
		return false;
	}
	m_RebuildScratch = static_cast<SIRVector<SIRInputBinding>&&>( scratch );
	m_nCapacity = nCapacity;
	return true;
}

bool SIRInputBindingMap::addBind( const SIRInputBinding& binding ) noexcept
{
	if ( !binding.bindName.isValid() || m_Binds.size() >= m_nCapacity || m_Binds.find( binding.bindName.getId() ) ) {
		return false;
	}
	if ( m_Binds.try_insert_or_assign_prepared( binding.bindName.getId(), binding ) == true ) {
		return true;
	}
	m_RebuildScratch.clear();
	for ( const std::pair<uint32_t, SIRInputBinding>& rEntry : m_Binds ) {
		if ( m_RebuildScratch.push_back( rEntry.second ) != true ) {
			return false;
		}
	}
	m_Binds.clear();
	for ( const SIRInputBinding& rBinding : m_RebuildScratch ) {
		if ( m_Binds.try_insert_or_assign_prepared( rBinding.bindName.getId(), rBinding ) != true ) {
			return false;
		}
	}
	m_RebuildScratch.clear();
	return m_Binds.try_insert_or_assign_prepared( binding.bindName.getId(), binding ) == true;
}

bool SIRInputBindingMap::removeBind( const SIRStringAtom& bindName ) noexcept
{
	return m_Binds.erase( bindName.getId() );
}

const SIRInputBinding *SIRInputBindingMap::getBind( const SIRStringAtom& bindName ) const noexcept
{
	return m_Binds.find( bindName.getId() );
}
