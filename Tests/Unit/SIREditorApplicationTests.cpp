#include <Editor/SIREditorSystem.h>
#include <assert.h>

int main( void )
{
	SIREditorSystem editor;
	assert( editor.initialize() == SIRSystemResult::SystemOk );
	assert( editor.initialize() == SIRSystemResult::SystemError );
	editor.update( 0.016F );
	editor.fixedUpdate( 0.016F );
	assert( editor.shutdown() == SIRSystemResult::SystemOk );
	assert( editor.shutdown() == SIRSystemResult::SystemOk );
	return 0;
}
