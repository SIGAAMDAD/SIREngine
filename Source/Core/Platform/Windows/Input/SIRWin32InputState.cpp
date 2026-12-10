#include <Core/Platform/Windows/Input/SIRWin32InputState.h>
#include <Core/Platform/Windows/Window/SIRNativeEventPublisherWin32.h>

bool SIRWin32InputStateReconciler::reconcileGamepad(
	const SIRWin32GamepadState& rDesired,
	SIRWin32GamepadState& rPublished,
	const SIRWin32GamepadOrder& rOrder,
	const SIRWin32ReconcileContext& rContext
) noexcept
{
	if ( rOrder.pButtons == nullptr || rOrder.nCount > static_cast<uint32_t>( SIRGamepadButton::Count ) || rContext.pPublisher == nullptr ) {
		return false;
	}

	for ( uint32_t iButton = 0; iButton < rOrder.nCount; ++iButton ) {
		const SIRGamepadButton eButton = rOrder.pButtons[iButton];
		const uint32_t nIndex = static_cast<uint32_t>( eButton );
		if ( nIndex >= static_cast<uint32_t>( SIRGamepadButton::Count ) ) {
			return false;
		}
		const uint32_t nMask = 1U << nIndex;
		const bool bPrevious = ( rPublished.nButtons & nMask ) != 0;
		const bool bDown = ( rDesired.nButtons & nMask ) != 0;
		if ( bPrevious == bDown ) {
			continue;
		}
		if ( rContext.pPublisher->emitGamepadButton( rContext.nDeviceId, eButton, bDown, rContext.nTimestampNs ) != SIRWindowResult::Ok ) {
			return false;
		}
		rPublished.nButtons = ( rPublished.nButtons & ~nMask ) | ( rDesired.nButtons & nMask );
	}

	for ( uint32_t iAxis = 0; iAxis < 6; ++iAxis ) {
		const int16_t nValue = rDesired.nAxes[iAxis];
		if ( rPublished.nAxes[iAxis] == nValue ) {
			continue;
		}
		if ( rContext.pPublisher->emitGamepadAxis( rContext.nDeviceId, static_cast<SIRGamepadAxis>( iAxis ), nValue, rContext.nTimestampNs ) !=
			 SIRWindowResult::Ok ) {
			return false;
		}
		rPublished.nAxes[iAxis] = nValue;
	}

	return true;
}

bool SIRWin32InputStateReconciler::reconcileJoystick(
	const SIRWin32JoystickState& rDesired,
	SIRWin32JoystickState& rPublished,
	const SIRWin32JoystickLimits& rLimits,
	const SIRWin32ReconcileContext& rContext
) noexcept
{
	if ( rLimits.nButtons > 128 || rLimits.nHats > 4 || rContext.pPublisher == nullptr ) {
		return false;
	}

	for ( uint32_t iButton = 0; iButton < rLimits.nButtons; ++iButton ) {
		const bool bDown = rDesired.szButtons[iButton] != 0;
		if ( ( rPublished.szButtons[iButton] != 0 ) == bDown ) {
			continue;
		}
		if ( rContext.pPublisher->emitJoystickButton( rContext.nDeviceId, static_cast<uint8_t>( iButton ), bDown, rContext.nTimestampNs ) !=
			 SIRWindowResult::Ok ) {
			return false;
		}
		rPublished.szButtons[iButton] = bDown ? 1 : 0;
	}

	for ( uint32_t iAxis = 0; iAxis < 8; ++iAxis ) {
		if ( ( rLimits.nAxisMask & ( 1U << iAxis ) ) == 0 ) {
			continue;
		}
		if ( rPublished.szAxes[iAxis] == rDesired.szAxes[iAxis] ) {
			continue;
		}
		if ( rContext.pPublisher->emitJoystickAxis( rContext.nDeviceId, static_cast<uint8_t>( iAxis ), rDesired.szAxes[iAxis], rContext.nTimestampNs ) !=
			 SIRWindowResult::Ok ) {
			return false;
		}
		rPublished.szAxes[iAxis] = rDesired.szAxes[iAxis];
	}

	for ( uint32_t iHat = 0; iHat < rLimits.nHats; ++iHat ) {
		if ( rPublished.eHats[iHat] == rDesired.eHats[iHat] ) {
			continue;
		}
		if ( rContext.pPublisher->emitJoystickHat( rContext.nDeviceId, static_cast<uint8_t>( iHat ), rDesired.eHats[iHat], rContext.nTimestampNs ) !=
			 SIRWindowResult::Ok ) {
			return false;
		}
		rPublished.eHats[iHat] = rDesired.eHats[iHat];
	}

	return true;
}
