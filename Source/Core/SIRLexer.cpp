#include "SIRLexer.h"

SIRLexer::SIRLexer( const SIRContainerAllocator *pAllocator ) noexcept
	: m_Tokens( pAllocator )
{
}

SIRLexer::~SIRLexer() noexcept = default;

void SIRLexer::clear( void ) noexcept
{
	m_Tokens.clear();
}

uint32_t SIRLexer::getTokenCount( void ) const noexcept
{
	return m_Tokens.size();
}

const SIRVector<SIRToken>& SIRLexer::getTokens( void ) const noexcept
{
	return m_Tokens;
}
