#include <UI/SIRControlTree.h>
#include <assert.h>

int main( void )
{
	SIRUIControl szControls[16] = {};
	uint32_t szStack[16] = {};
	SIRControlTree ui;
	assert( ui.initialize( szControls, szStack, 16 ) == UiOk );
	SIRUIHandle root = {}, a = {}, b = {}, child = {};
	assert( ui.create( nullptr, { 0, 0, 0, 0 }, UiLayoutVertical, false, true, &root ) == UiOk );
	assert( ui.create( &root, { 0, 0, 0, 40 }, UiLayoutAbsolute, true, true, &a ) == UiOk );
	assert( ui.create( &root, { 0, 0, 0, 60 }, UiLayoutAbsolute, true, true, &b ) == UiOk );
	assert( ui.create( &a, { 5, 5, 40, 20 }, UiLayoutAbsolute, true, true, &child ) == UiOk );
	assert( ui.layout( { 0, 0, 200, 120 } ) == UiOk );
	SIRUIRect rect = {};
	assert( ui.getBounds( a, &rect ) == UiOk && rect.nWidth == 200 && rect.iY == 0 );
	assert( ui.getBounds( b, &rect ) == UiOk && rect.iY == 40 && rect.nHeight == 60 );
	assert( ui.getBounds( child, &rect ) == UiOk && rect.iX == 5 && rect.iY == 5 );
	SIRUIHandle hit = {};
	assert( ui.hitTest( 7, 7, &hit ) == UiOk && hit.iSlot == child.iSlot );
	assert( ui.hitTest( 50, 70, &hit ) == UiOk && hit.iSlot == b.iSlot );
	const uint64_t nPaintBefore = ui.getPaintEpoch();
	assert( ui.dispatch( { UiInputPointerDown, 7, 7, 0 }, &hit ) == UiOk );
	assert( ui.getFocus().iSlot == child.iSlot && ui.getPaintEpoch() > nPaintBefore );
	assert( ui.dispatch( { UiInputKeyDown, 0, 0, 65 }, &hit ) == UiOk && hit.iSlot == child.iSlot );
	assert( ui.setVisible( a, false ) == UiOk );
	assert( ui.getFocus().iSlot == UINT32_MAX );
	assert( ui.hitTest( 7, 7, &hit ) == UiOk && hit.iSlot == root.iSlot );
	assert( ui.setVisible( a, true ) == UiOk );
	assert( ui.remove( a ) == UiOk );
	assert( ui.getCount() == 2 );
	assert( ui.getFocus().iSlot == UINT32_MAX );
	assert( ui.getBounds( child, &rect ) == UiStaleHandle );
	SIRUIHandle replacement = {};
	assert( ui.create( &root, { 0, 0, 0, 10 }, UiLayoutAbsolute, true, false, &replacement ) == UiOk );
	assert( replacement.iSlot == a.iSlot && replacement.nGeneration != a.nGeneration );
	assert( ui.layout( { 0, 0, 200, 120 } ) == UiOk );
	assert( ui.remove( root ) == UiOk );
	assert( ui.getCount() == 0 );
	ui.shutdown();
	return 0;
}
