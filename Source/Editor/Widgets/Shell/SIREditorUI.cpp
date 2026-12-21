#include "SIREditorUI.h"

SIREditorUI::SIREditorUI( void ) noexcept
	: m_Tree(),
	  m_Shell(),
	  m_Theme(),
	  m_Animations(),
	  m_Services(),
	  m_bServicesInitialized( false ),
	  m_bInitialized( false )
{
}

SIREditorUI::~SIREditorUI( void ) noexcept
{
	shutdown();
}

SIREditorUIResult SIREditorUI::initialize( const SIREditorUIDesc& desc ) noexcept
{
	if ( m_bInitialized ) {
		return SIREditorUIResult::InvalidState;
	}
	if ( desc.pAnimationEntries == nullptr || desc.nAnimationCapacity == 0 || !m_Theme.apply( desc.eTheme, desc.fScale ) ) {
		return SIREditorUIResult::InvalidArgument;
	}
	if ( m_Tree.initialize( desc.tree ) != SIREditorWidgetTreeResult::Ok ) {
		return SIREditorUIResult::TreeFailure;
	}
	if ( !m_Animations.initialize( desc.pAnimationEntries, desc.nAnimationCapacity ) ) {
		m_Tree.shutdown();
		return SIREditorUIResult::AnimationFailure;
	}
	if ( desc.bEnableServices ) {
		if ( m_Services.initialize( desc.services ) != SIREditorServiceResult::Ok ) {
			m_Animations.shutdown();
			m_Tree.shutdown();
			return SIREditorUIResult::ServiceFailure;
		}
		m_bServicesInitialized = true;
	}
	m_Tree.setAnimationStore( &m_Animations );
	if ( m_Shell.build( m_Tree ) != SIREditorShellResult::Ok ) {
		m_Shell.shutdown();
		m_Animations.shutdown();
		m_Services.shutdown();
		m_bServicesInitialized = false;
		m_Tree.shutdown();
		return SIREditorUIResult::ShellFailure;
	}
	m_bInitialized = true;
	return SIREditorUIResult::Ok;
}

SIREditorUIResult SIREditorUI::draw( SIREditorUIFrame& frame ) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorUIResult::InvalidState;
	}
	SIREditorWidgetTree *pPreviousTree = frame.pTree;
	const SIREditorTheme *pPreviousTheme = frame.pTheme;
	SIREditorAnimationStore *pPreviousAnimations = frame.pAnimations;
	SIREditorServices *pPreviousServices = frame.pServices;
	frame.pTree = &m_Tree;
	frame.pTheme = &m_Theme;
	frame.pAnimations = &m_Animations;
	frame.pServices = m_bServicesInitialized ? &m_Services : nullptr;
	m_Tree.drawRoot( frame );
	frame.pTree = pPreviousTree;
	frame.pTheme = pPreviousTheme;
	frame.pAnimations = pPreviousAnimations;
	frame.pServices = pPreviousServices;
	return SIREditorUIResult::Ok;
}

void SIREditorUI::shutdown( void ) noexcept
{
	if ( !m_bInitialized && m_Tree.getLiveCount() == 0 ) {
		return;
	}
	m_Shell.shutdown();
	m_Tree.shutdown();
	m_Animations.shutdown();
	m_Services.shutdown();
	m_bServicesInitialized = false;
	m_bInitialized = false;
}

bool SIREditorUI::isInitialized( void ) const noexcept
{
	return m_bInitialized;
}

SIREditorWidgetTree& SIREditorUI::getTree( void ) noexcept
{
	return m_Tree;
}

SIREditorShell& SIREditorUI::getShell( void ) noexcept
{
	return m_Shell;
}

SIREditorTheme& SIREditorUI::getTheme( void ) noexcept
{
	return m_Theme;
}

SIREditorAnimationStore& SIREditorUI::getAnimations( void ) noexcept
{
	return m_Animations;
}

SIREditorServices& SIREditorUI::getServices( void ) noexcept
{
	return m_Services;
}
