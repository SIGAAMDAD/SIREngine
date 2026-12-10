#include <Core/Objects/SIRObjectRegistry.h>
#include <assert.h>
#include <string.h>

int main( void )
{
	SIRObjectTypeDescriptor szTypes[4] = {};
	SIRObjectPropertyDescriptor szProperties[4] = {};
	SIRObjectRegistry types;
	assert( types.initialize( szTypes, 4, szProperties, 4 ) == ObjectOk );
	assert( types.registerType( { 2, 1, 22 } ) == ObjectNotFound );
	assert( types.registerType( { 1, 0, 11 } ) == ObjectOk );
	assert( types.registerType( { 1, 0, 11 } ) == ObjectDuplicateId );
	assert( types.registerType( { 2, 1, 22 } ) == ObjectOk );
	assert( types.registerProperty( { 5, 1, 55, PropertyBool, {} } ) == ObjectOk );
	assert( types.registerProperty( { 6, 2, 66, PropertyReal64, {} } ) == ObjectOk );
	assert( types.registerProperty( { 5, 2, 55, PropertyBool, {} } ) == ObjectDuplicateId );
	SIRPropertyValue value = { PropertyBool, {}, 1 };
	assert( types.validateProperty( 2, 5, value ) == ObjectOk );
	value.nPayload = 2;
	assert( types.validateProperty( 2, 5, value ) == ObjectInvalidArgument );
	value = { PropertyInt64, {}, 1 };
	assert( types.validateProperty( 2, 5, value ) == ObjectTypeMismatch );
	value = { PropertyReal64, {}, 0 };
	double fValue = 2.5;
	memcpy( &value.nPayload, &fValue, sizeof( fValue ) );
	assert( types.validateProperty( 2, 6, value ) == ObjectOk );
	assert( types.seal() == ObjectOk );
	assert( types.registerType( { 3, 1, 33 } ) == ObjectSealed );

	SIRObjectSlot szSlots[2] = {};
	SIRObjectStore objects;
	assert( objects.initialize( szSlots, 2, &types ) == ObjectOk );
	SIRObjectHandle first = {}, second = {};
	assert( objects.create( 42, 2, &first ) == ObjectOk );
	assert( objects.create( 42, 2, &second ) == ObjectDuplicateId );
	assert( objects.create( 43, 1, &second ) == ObjectOk );
	assert( objects.create( 44, 1, &second ) == ObjectOutOfCapacity );
	SIRObjectSlot observed = {};
	assert( objects.resolve( first, &observed ) == ObjectOk && observed.nTypeId == 2 );
	assert( objects.destroy( first ) == ObjectOk );
	assert( objects.resolve( first, &observed ) == ObjectStaleHandle );
	SIRObjectHandle replacement = {};
	assert( objects.create( 44, 1, &replacement ) == ObjectOk );
	assert( replacement.iSlot == first.iSlot && replacement.nGeneration != first.nGeneration );
	assert( objects.getCount() == 2 );
	objects.shutdown();
	types.shutdown();
	return 0;
}
