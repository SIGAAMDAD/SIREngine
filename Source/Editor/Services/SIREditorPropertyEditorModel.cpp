/* MPL-2.0; see repository LICENSE. */
#include "SIREditorPropertyEditorModel.h"
#include "SIREditorPropertyEditorDetail.h"
#include "SIREditorNumericExpression.h"
#include <cmath>
#include <cstring>

using namespace SIREditorPropertyDetail;

namespace
{
// A suffix after the entire expression sets its unit, for example "(12 + 3) cm".
struct UnitSpec
{
	const char *name;
	Unit unit;
	uint8_t dimension;
	double factor;
};

constexpr UnitSpec Units[] = { { "", Unit::None, 0, 1 },
	{ "m", Unit::Meters, 1, 1 },
	{ "cm", Unit::Centimeters, 1, 0.01 },
	{ "s", Unit::Seconds, 2, 1 },
	{ "ms", Unit::Milliseconds, 2, 0.001 },
	{ "deg", Unit::Degrees, 3, 1 },
	{ "rad", Unit::Radians, 3, 57.29577951308232 } };

Result parseNumber( const char *text, Unit target, double& out ) noexcept
{
	if ( text == nullptr || target > Unit::Radians ) {
		return Result::InvalidArgument;
	}
	char expression[257]{};
	size_t length = 0;
	while ( length < sizeof( expression ) && text[length] != 0 ) {
		++length;
	}
	if ( length == sizeof( expression ) ) {
		return Result::CapacityExceeded;
	}
	while ( length && ( text[length - 1] == ' ' || text[length - 1] == '\t' ) ) {
		--length;
	}
	size_t end = length;
	while ( end && text[end - 1] >= 'a' && text[end - 1] <= 'z' ) {
		--end;
	}
	const UnitSpec& dest = Units[static_cast<uint32_t>( target )];
	double factor = 1.0;
	if ( end < length ) {
		const UnitSpec *found = nullptr;
		for ( const UnitSpec& unit : Units ) {
			if ( std::strlen( unit.name ) == length - end && std::memcmp( unit.name, text + end, length - end ) == 0 ) {
				found = &unit;
				break;
			}
		}
		if ( found == nullptr || found->dimension != dest.dimension ) {
			return Result::ForeignSchema;
		}
		factor = found->factor / dest.factor;
	}
	std::memcpy( expression, text, end );
	SIREditorNumericExpressionOutput value{};
	if ( SIREditorNumericExpression::evaluate( expression, &value ) != SIREditorNumericExpressionResult::Ok ) {
		return Result::InvalidArgument;
	}
	out = value.fValue * factor;
	return std::isfinite( out ) ? Result::Ok : Result::InvalidArgument;
}

constexpr uint32_t ClipboardSchema = 0x53505231; // SPR1: process-local typed property values

struct ClipboardField
{
	uint64_t nProjectEpoch;
	SIREditorPropertyKey Key;
	SIREditorPropertyData Value;
};

Result editInteger( SIREditorPropertyData& value, Kind kind, double input, bool relative ) noexcept
{
	// Expression results are doubles. Keep the operand in the exact integer range and
	// do relative arithmetic on the original 64-bit baseline without rounding it.
	if ( std::trunc( input ) != input || std::abs( input ) > 9007199254740991.0 ) {
		return Result::InvalidArgument;
	}
	const int64_t operand = static_cast<int64_t>( input );
	if ( kind == Kind::PropertyInt64 ) {
		int64_t baseline = 0;
		if ( relative ) {
			std::memcpy( &baseline, &value.Lanes[0], sizeof( baseline ) );
		}
		if ( ( operand > 0 && baseline > INT64_MAX - operand ) || ( operand < 0 && baseline < INT64_MIN - operand ) ) {
			return Result::InvalidArgument;
		}
		const int64_t after = baseline + operand;
		std::memcpy( &value.Lanes[0], &after, sizeof( after ) );
	} else {
		const uint64_t baseline = relative ? value.Lanes[0] : 0;
		const uint64_t amount = static_cast<uint64_t>( operand < 0 ? -operand : operand );
		if ( ( operand < 0 && baseline < amount ) || ( operand > 0 && baseline > UINT64_MAX - amount ) ) {
			return Result::InvalidArgument;
		}
		value.Lanes[0] = operand < 0 ? baseline - amount : baseline + amount;
	}
	return Result::Ok;
}
}

SIREditorPropertyData SIREditorPropertyData::real( double x, double y, double z, double w ) noexcept
{
	static_assert( sizeof( double ) == sizeof( uint64_t ), "PropertyReal64 requires a 64-bit double" );
	const double values[4]{ x, y, z, w };
	SIREditorPropertyData result{};
	std::memcpy( result.Lanes, values, sizeof( values ) );
	return result;
}

double SIREditorPropertyData::component( uint32_t axis ) const noexcept
{
	double value = 0;
	if ( axis < 4 ) {
		std::memcpy( &value, &Lanes[axis], sizeof( value ) );
	}
	return value;
}

Result SIREditorPropertyEditorModel::build( const SIREditorPropertyView& view, const uint64_t *targets, uint32_t count, SIREditorHistory *history ) noexcept
{
	if ( view.Provider == SIREditorPropertyProvider::Unavailable ) {
		return Result::Unsupported;
	}
	if ( view.Provider > SIREditorPropertyProvider::Live || view.Document.nProjectEpoch == 0 || view.Document.nDocumentId == 0 || ( count && !targets ) ||
		 ( view.nCount && !view.pObjects ) ) {
		return Result::InvalidArgument;
	}
	if ( count > MaxTargets ) {
		return Result::CapacityExceeded;
	}
	const SIREditorPropertyObject *objects[MaxTargets]{};
	for ( uint32_t t = 0; t < count; ++t ) {
		if ( targets[t] == 0 ) {
			return Result::InvalidArgument;
		}
		for ( uint32_t prev = 0; prev < t; ++prev ) {
			if ( targets[t] == targets[prev] ) {
				return Result::Duplicate;
			}
		}
		for ( uint32_t i = 0; i < view.nCount; ++i ) {
			if ( view.pObjects[i].nStableId == targets[t] ) {
				if ( objects[t] != nullptr ) {
					return Result::Duplicate;
				}
				objects[t] = &view.pObjects[i];
			}
		}
		if ( objects[t] == nullptr ) {
			return Result::NotFound;
		}
		const Result valid = validateObject( *objects[t] );
		if ( valid != Result::Ok ) {
			return valid;
		}
	}
	uint32_t shared[MaxRows]{}, rows = 0;
	for ( uint32_t i = 0; count && i < objects[0]->nCount; ++i ) {
		const SIREditorPropertyField& field = objects[0]->pFields[i];
		uint32_t t = 1;
		while ( t < count && findField( *objects[t], field.Key ) != nullptr ) {
			++t;
		}
		if ( t == count ) {
			shared[rows++] = i;
		}
	}
	if ( rows * count > MaxCells ) {
		return Result::CapacityExceeded;
	}
	for ( uint32_t r = 0; r < rows; ++r ) {
		const SIREditorPropertyField& first = objects[0]->pFields[shared[r]];
		SIREditorPropertyRow& rowView = m_Rows[r];
		rowView = {};
		rowView.Key = first.Key;
		rowView.nCategory = first.nCategory;
		std::memcpy( rowView.Label, first.Label, sizeof( first.Label ) );
		rowView.Value = first.Value;
		rowView.bWritable = history != nullptr;
		rowView.bHasDefaults = true;
		for ( uint32_t t = 0; t < count; ++t ) {
			const SIREditorPropertyField& field = *findField( *objects[t], first.Key );
			m_Cells[r * count + t] = { field.Value, field.Default };
			rowView.bMixed |= !sameData( first.Value, field.Value, first.Key );
			rowView.bWritable &= field.bWritable;
			rowView.bHasDefaults &= field.bHasDefault;
			rowView.bModified |= field.bHasDefault && !sameData( field.Value, field.Default, first.Key );
		}
	}
	if ( count ) {
		std::memcpy( m_Targets, targets, count * sizeof( *targets ) );
	}
	m_nRows = rows;
	m_nTargets = count;
	m_nRevision = view.nRevision;
	m_Document = view.Document;
	m_Provider = view.Provider;
	m_pHistory = history;
	m_bNeedsRefresh = false;
	return Result::Ok;
}

void SIREditorPropertyEditorModel::clear() noexcept
{
	m_nTargets = m_nRows = 0;
	m_nRevision = 0;
	m_Document = {};
	m_Provider = SIREditorPropertyProvider::Unavailable;
	m_pHistory = nullptr;
	m_bNeedsRefresh = false;
}

const SIREditorPropertyRow *SIREditorPropertyEditorModel::row( uint32_t index ) const noexcept
{
	return index < m_nRows ? &m_Rows[index] : nullptr;
}

int32_t SIREditorPropertyEditorModel::findRow( const SIREditorPropertyKey& key ) const noexcept
{
	for ( uint32_t i = 0; i < m_nRows; ++i ) {
		if ( sameKey( key, m_Rows[i].Key ) ) {
			return static_cast<int32_t>( i );
		}
	}
	return -1;
}

Result SIREditorPropertyEditorModel::append( uint32_t r, uint32_t t, const SIREditorPropertyData& value, uint32_t& count ) noexcept
{
	if ( m_bNeedsRefresh ) {
		return Result::Conflict;
	}
	if ( !canEdit() ) {
		return Result::Unsupported;
	}
	const SIREditorPropertyRow& item = m_Rows[r];
	if ( !item.bWritable ) {
		return Result::Forbidden;
	}
	if ( !validData( value, item.Key ) ) {
		return Result::InvalidArgument;
	}
	const SIREditorPropertyData& before = m_Cells[r * m_nTargets + t].Value;
	if ( count >= MaxCells ) {
		return Result::CapacityExceeded;
	}
	m_Forward[count] = { m_Targets[t], item.Key, before, value };
	m_Inverse[count] = { m_Targets[t], item.Key, value, before };
	++count;
	return Result::Ok;
}

Result SIREditorPropertyEditorModel::commit( uint32_t count ) noexcept
{
	bool changed = false;
	for ( uint32_t i = 0; i < count; ++i ) {
		const SIREditorPropertyChange& change = m_Forward[i];
		if ( !sameData( change.Before, change.After, change.Key ) ) {
			changed = true;
			break;
		}
	}
	if ( !changed ) {
		return Result::Ok;
	}
	if ( m_nRevision == UINT64_MAX ) {
		return Result::CapacityExceeded;
	}
	const uint32_t bytes = count * sizeof( SIREditorPropertyChange );
	const Result result = m_pHistory->commit(
		m_Document, m_nRevision, m_nRevision + 1, reinterpret_cast<const uint8_t *>( m_Forward ), bytes, reinterpret_cast<const uint8_t *>( m_Inverse ), bytes
	);
	if ( result == Result::Ok || result == Result::Conflict ) {
		m_bNeedsRefresh = true;
	}
	return result;
}

Result SIREditorPropertyEditorModel::edit( const SIREditorPropertyKey& key, const SIREditorPropertyData& value ) noexcept
{
	const int32_t r = findRow( key );
	if ( r < 0 ) {
		return Result::NotFound;
	}
	uint32_t count = 0;
	for ( uint32_t t = 0; t < m_nTargets; ++t ) {
		const Result result = append( r, t, value, count );
		if ( result != Result::Ok ) {
			return result;
		}
	}
	return commit( count );
}

Result SIREditorPropertyEditorModel::editNumber(
	const SIREditorPropertyKey& key,
	uint32_t axis,
	const char *expression,
	bool relative,
	SIREditorPropertyAxisMode mode
) noexcept
{
	const int32_t r = findRow( key );
	if ( r < 0 ) {
		return Result::NotFound;
	}
	const bool integer = key.Kind == Kind::PropertyInt64 || key.Kind == Kind::PropertyUint64;
	if ( ( !integer && key.Kind != Kind::PropertyReal64 ) || axis >= key.nComponents || mode > SIREditorPropertyAxisMode::Ratio ) {
		return Result::InvalidArgument;
	}
	double input = 0;
	const Result parsed = parseNumber( expression, key.Unit, input );
	if ( parsed != Result::Ok ) {
		return parsed;
	}
	uint32_t count = 0;
	for ( uint32_t t = 0; t < m_nTargets; ++t ) {
		SIREditorPropertyData next = m_Cells[r * m_nTargets + t].Value;
		if ( integer ) {
			const Result converted = editInteger( next, key.Kind, input, relative );
			if ( converted != Result::Ok ) {
				return converted;
			}
			const Result added = append( r, t, next, count );
			if ( added != Result::Ok ) {
				return added;
			}
			continue;
		}
		const double baseline = next.component( axis );
		const double target = relative ? baseline + input : input;
		for ( uint32_t a = 0; a < key.nComponents; ++a ) {
			double value = target;
			if ( a != axis ) {
				if ( mode == SIREditorPropertyAxisMode::Independent ) {
					continue;
				}
				if ( mode == SIREditorPropertyAxisMode::Ratio ) {
					if ( target == baseline ) {
						continue;
					}
					if ( baseline == 0 ) {
						return Result::InvalidArgument;
					}
					value = next.component( a ) * ( target / baseline );
				}
			}
			std::memcpy( &next.Lanes[a], &value, sizeof( value ) );
		}
		const Result result = append( r, t, next, count );
		if ( result != Result::Ok ) {
			return result;
		}
	}
	return commit( count );
}

Result SIREditorPropertyEditorModel::reset( const SIREditorPropertyKey& key ) noexcept
{
	const int32_t r = findRow( key );
	if ( r < 0 ) {
		return Result::NotFound;
	}
	if ( !m_Rows[r].bHasDefaults ) {
		return Result::Unsupported;
	}
	uint32_t count = 0;
	for ( uint32_t t = 0; t < m_nTargets; ++t ) {
		const Result result = append( r, t, m_Cells[r * m_nTargets + t].Default, count );
		if ( result != Result::Ok ) {
			return result;
		}
	}
	return commit( count );
}

Result SIREditorPropertyEditorModel::resetCategory( uint32_t category ) noexcept
{
	uint32_t count = 0;
	bool found = false;
	for ( uint32_t r = 0; r < m_nRows; ++r ) {
		if ( m_Rows[r].nCategory != category ) {
			continue;
		}
		found = true;
		if ( !m_Rows[r].bHasDefaults ) {
			return Result::Unsupported;
		}
		for ( uint32_t t = 0; t < m_nTargets; ++t ) {
			const Result result = append( r, t, m_Cells[r * m_nTargets + t].Default, count );
			if ( result != Result::Ok ) {
				return result;
			}
		}
	}
	return found ? commit( count ) : Result::NotFound;
}

Result SIREditorPropertyEditorModel::copy( const SIREditorPropertyKey& key, SIREditorClipboard& clipboard ) const noexcept
{
	const int32_t r = findRow( key );
	if ( r < 0 ) {
		return Result::NotFound;
	}
	if ( m_bNeedsRefresh || m_Rows[r].bMixed ) {
		return Result::Conflict;
	}
	const ClipboardField field{ m_Document.nProjectEpoch, key, m_Rows[r].Value };
	return clipboard.copy( { SIREditorClipboardKind::PropertyValues, ClipboardSchema, reinterpret_cast<const uint8_t *>( &field ), sizeof( field ) } );
}

Result SIREditorPropertyEditorModel::paste( const SIREditorPropertyKey& key, const SIREditorClipboard& clipboard ) noexcept
{
	ClipboardField field{};
	uint32_t bytes = 0;
	const Result read =
		clipboard.read( SIREditorClipboardKind::PropertyValues, ClipboardSchema, reinterpret_cast<uint8_t *>( &field ), sizeof( field ), &bytes );
	if ( read != Result::Ok ) {
		return read;
	}
	if ( bytes != sizeof( field ) || field.Key.nSchema != key.nSchema || field.Key.Kind != key.Kind || field.Key.Unit != key.Unit ||
		 field.Key.nComponents != key.nComponents ) {
		return Result::ForeignSchema;
	}
	if ( field.nProjectEpoch != m_Document.nProjectEpoch ) {
		return Result::ForeignProject;
	}
	return edit( key, field.Value );
}

Result SIREditorPropertyEditorModel::copyCategory( uint32_t category, SIREditorClipboard& clipboard ) const noexcept
{
	if ( m_bNeedsRefresh ) {
		return Result::Conflict;
	}
	ClipboardField fields[MaxRows]{};
	uint32_t count = 0;
	for ( uint32_t r = 0; r < m_nRows; ++r ) {
		const SIREditorPropertyRow& item = m_Rows[r];
		if ( item.nCategory != category ) {
			continue;
		}
		if ( item.bMixed ) {
			return Result::Conflict;
		}
		fields[count++] = { m_Document.nProjectEpoch, item.Key, item.Value };
	}
	if ( count == 0 ) {
		return Result::NotFound;
	}
	const uint32_t bytes = count * sizeof( ClipboardField );
	return clipboard.copy( { SIREditorClipboardKind::PropertyValues, ClipboardSchema + 1, reinterpret_cast<const uint8_t *>( fields ), bytes } );
}

Result SIREditorPropertyEditorModel::pasteCategory( uint32_t category, const SIREditorClipboard& clipboard ) noexcept
{
	ClipboardField fields[MaxRows]{};
	uint32_t bytes = 0;
	const Result read =
		clipboard.read( SIREditorClipboardKind::PropertyValues, ClipboardSchema + 1, reinterpret_cast<uint8_t *>( fields ), sizeof( fields ), &bytes );
	if ( read != Result::Ok ) {
		return read;
	}
	if ( bytes == 0 || bytes % sizeof( ClipboardField ) != 0 ) {
		return Result::CorruptData;
	}
	bool seen[MaxRows]{};
	uint32_t count = 0;
	for ( uint32_t i = 0; i < bytes / sizeof( ClipboardField ); ++i ) {
		if ( fields[i].nProjectEpoch != m_Document.nProjectEpoch ) {
			return Result::ForeignProject;
		}
		const int32_t r = findRow( fields[i].Key );
		if ( r < 0 || m_Rows[r].nCategory != category || seen[r] ) {
			return Result::ForeignSchema;
		}
		seen[r] = true;
		for ( uint32_t t = 0; t < m_nTargets; ++t ) {
			const Result result = append( r, t, fields[i].Value, count );
			if ( result != Result::Ok ) {
				return result;
			}
		}
	}
	return commit( count );
}
