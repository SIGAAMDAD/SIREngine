/* MPL-2.0; see repository LICENSE. */
#ifndef SIR_EDITOR_PROPERTY_EDITOR_DETAIL_H
#define SIR_EDITOR_PROPERTY_EDITOR_DETAIL_H
#include "SIREditorPropertyEditorModel.h"
#include <cmath>
#include <cstring>

namespace SIREditorPropertyDetail
{
using Result = SIREditorPersistenceResult;
using Unit = SIREditorPropertyUnit;
using Kind = SIRPropertyKind;

inline bool sameKey( const SIREditorPropertyKey& a, const SIREditorPropertyKey& b ) noexcept
{
	return a.nSchema == b.nSchema && a.nProperty == b.nProperty && a.Kind == b.Kind && a.Unit == b.Unit && a.nComponents == b.nComponents;
}

inline bool sameData( const SIREditorPropertyData& a, const SIREditorPropertyData& b, const SIREditorPropertyKey& key ) noexcept
{
	for ( uint32_t i = 0; i < key.nComponents; ++i ) {
		if ( key.Kind == Kind::PropertyReal64 ) {
			if ( a.component( i ) != b.component( i ) ) {
				return false;
			}
		} else if ( a.Lanes[i] != b.Lanes[i] ) {
			return false;
		}
	}
	return true;
}

inline bool validData( const SIREditorPropertyData& value, const SIREditorPropertyKey& key ) noexcept
{
	if ( key.nSchema == 0 || key.nProperty == 0 || key.nComponents == 0 || key.nComponents > 4 || key.Unit > Unit::Radians || key.Kind < Kind::PropertyBool ||
		 key.Kind > Kind::PropertyResourceId ) {
		return false;
	}
	if ( key.Kind != Kind::PropertyReal64 ) {
		if ( key.nComponents != 1 || key.Unit != Unit::None ) {
			return false;
		}
		return key.Kind != Kind::PropertyBool || value.Lanes[0] <= 1;
	}
	for ( uint32_t axis = 0; axis < key.nComponents; ++axis ) {
		if ( !std::isfinite( value.component( axis ) ) ) {
			return false;
		}
	}
	return true;
}

inline const SIREditorPropertyField *findField( const SIREditorPropertyObject& object, const SIREditorPropertyKey& key ) noexcept
{
	for ( uint32_t i = 0; i < object.nCount; ++i ) {
		if ( sameKey( object.pFields[i].Key, key ) ) {
			return &object.pFields[i];
		}
	}
	return nullptr;
}

inline Result validateObject( const SIREditorPropertyObject& object ) noexcept
{
	if ( object.nCount > SIREditorPropertyEditorModel::MaxRows ) {
		return Result::CapacityExceeded;
	}
	if ( object.nCount != 0 && object.pFields == nullptr ) {
		return Result::InvalidArgument;
	}
	for ( uint32_t i = 0; i < object.nCount; ++i ) {
		const SIREditorPropertyField& field = object.pFields[i];
		if ( !validData( field.Value, field.Key ) || ( field.bHasDefault && !validData( field.Default, field.Key ) ) ||
			 std::memchr( field.Label, 0, sizeof( field.Label ) ) == nullptr ) {
			return Result::InvalidArgument;
		}
		for ( uint32_t j = 0; j < i; ++j ) {
			const SIREditorPropertyKey& key = object.pFields[j].Key;
			if ( key.nProperty == field.Key.nProperty && key.nSchema == field.Key.nSchema ) {
				return Result::Duplicate;
			}
		}
	}
	return Result::Ok;
}

}
#endif
