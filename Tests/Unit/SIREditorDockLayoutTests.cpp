#include <Editor/Widgets/Shell/SIREditorDockLayout.h>
#include <assert.h>
#include <stdio.h>

int main( void )
{
	SIREditorDockLayout dock;
	SIREditorDockNode nodes[9] = {};
	uint32_t stack[9] = {};
	uint32_t root = UINT32_MAX;
	assert( dock.createPanel( 1, &root ) == EditorDockNotInitialized );
	assert( dock.initialize( nodes, stack, 9 ) == EditorDockOk );
	assert( dock.createPanel( 1, &root ) == EditorDockOk && root == 0 );
	assert( dock.split( 0, EditorDockSplitHorizontal, 300, 2 ) == EditorDockOk );
	assert( dock.split( 2, EditorDockSplitVertical, 500, 3 ) == EditorDockOk );
	assert( dock.split( 0, EditorDockSplitHorizontal, 500, 4 ) == EditorDockInvalidArgument );
	assert( dock.split( 1, EditorDockSplitVertical, 500, 2 ) == EditorDockInvalidArgument );
	assert( dock.layout( { 0, 0, 1000, 800 }, 32 ) == EditorDockOk );
	SIRUIRect bounds = {};
	assert( dock.getPanelBounds( 1, &bounds ) == EditorDockOk );
	assert( bounds.iX == 0 && bounds.nWidth == 300 && bounds.nHeight == 800 );
	assert( dock.getPanelBounds( 2, &bounds ) == EditorDockOk );
	assert( bounds.iX == 300 && bounds.nWidth == 700 && bounds.nHeight == 400 );
	assert( dock.getPanelBounds( 3, &bounds ) == EditorDockOk );
	assert( bounds.iX == 300 && bounds.iY == 400 && bounds.nWidth == 700 && bounds.nHeight == 400 );
	assert( dock.layout( { 0, 0, 10, 10 }, 32 ) == EditorDockTooSmall );
	dock.shutdown();
	assert( dock.getPanelBounds( 1, &bounds ) == EditorDockNotInitialized );
	puts( "PASS: retained editor docking algorithm" );
	return 0;
}
