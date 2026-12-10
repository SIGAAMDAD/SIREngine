#include "SIRNativeEventPublisherWin32.h"

SIRNativeEventPublisherWin32::SIRNativeEventPublisherWin32( SIRSPSCEventRing<SIREventData, 0>& eventQueue, SIRSpan<SIREventData> pending ) noexcept
	: m_EventQueue( eventQueue ),
	  m_PendingEvents( pending )
{
}

SIRSPSCEventRing<SIREventData, 0>& SIRNativeEventPublisherWin32::eventQueue( void ) noexcept
{
	return m_EventQueue;
}

SIRWindowResult SIRNativeEventPublisherWin32::publish( const SIREventData& event ) noexcept
{
	if ( m_EventQueue.isStopped() ) {
		return SIRWindowResult::Stopped;
	}
	if ( m_nPendingCount != 0 ) {
		if ( m_nPendingCount == m_PendingEvents.size() ) {
			++m_nDroppedEventCount;
			return SIRWindowResult::Busy;
		}
		m_PendingEvents[m_nPendingCount++] = event;
		return SIRWindowResult::Ok;
	}

	const SIREventEnqueueStatus eResult = m_EventQueue.tryEnqueue( event );
	if ( eResult == SIREventEnqueueStatus::EventEnqueueStopped ) {
		return SIRWindowResult::Stopped;
	}
	if ( eResult == SIREventEnqueueStatus::EventEnqueueOk ) {
		return SIRWindowResult::Ok;
	}

	if ( m_nPendingCount >= m_PendingEvents.size() ) {
		++m_nDroppedEventCount;
		return SIRWindowResult::Busy;
	}
	m_PendingEvents[m_nPendingCount++] = event;
	return SIRWindowResult::Ok;
}

SIRWindowResult SIRNativeEventPublisherWin32::flushPendingEvents( void ) noexcept
{
	uint32_t nPublished = 0;
	while ( nPublished < m_nPendingCount ) {
		const SIREventEnqueueStatus eResult = m_EventQueue.tryEnqueue( m_PendingEvents[nPublished] );
		if ( eResult == SIREventEnqueueStatus::EventEnqueueStopped ) {
			return SIRWindowResult::Stopped;
		}
		if ( eResult != SIREventEnqueueStatus::EventEnqueueOk ) {
			break;
		}
		++nPublished;
	}
	if ( nPublished != 0 ) {
		m_nPendingCount = m_nPendingCount - nPublished;
		for ( uint32_t iEvent = 0; iEvent < m_nPendingCount; ++iEvent ) {
			m_PendingEvents[iEvent] = m_PendingEvents[iEvent + nPublished];
		}
	}
	return m_nPendingCount == 0 ? SIRWindowResult::Ok : SIRWindowResult::Busy;
}

uint32_t SIRNativeEventPublisherWin32::droppedEventCount( void ) const noexcept
{
	return m_nDroppedEventCount;
}

SIRWindowResult SIRNativeEventPublisherWin32::emitGamepadDevice( SIREventType eType, uint32_t nDeviceId, uint64_t nTimestampNs ) noexcept
{
	if ( eType != SIREventType::GamepadAdded && eType != SIREventType::GamepadRemoved ) {
		return SIRWindowResult::InvalidArgument;
	}
	SIREventData event{};
	event.type = eType;
	event.timestamp = nTimestampNs;
	event.gdevice.deviceId = nDeviceId;
	return publish( event );
}

SIRWindowResult SIRNativeEventPublisherWin32::emitGamepadButton( uint32_t nDeviceId, SIRGamepadButton eButton, bool bDown, uint64_t nTimestampNs ) noexcept
{
	SIREventData event{};
	event.type = bDown ? SIREventType::GamepadButtonDown : SIREventType::GamepadButtonUp;
	event.timestamp = nTimestampNs;
	event.gbutton.deviceId = nDeviceId;
	event.gbutton.button = eButton;
	event.gbutton.down = bDown;
	return publish( event );
}

SIRWindowResult SIRNativeEventPublisherWin32::emitGamepadAxis( uint32_t nDeviceId, SIRGamepadAxis eAxis, int16_t nValue, uint64_t nTimestampNs ) noexcept
{
	SIREventData event{};
	event.type = SIREventType::GamepadAxisMotion;
	event.timestamp = nTimestampNs;
	event.gaxis.deviceId = nDeviceId;
	event.gaxis.axis = eAxis;
	event.gaxis.value = nValue;
	return publish( event );
}

SIRWindowResult SIRNativeEventPublisherWin32::emitJoystickDevice( SIREventType eType, uint32_t nDeviceId, uint64_t nTimestampNs ) noexcept
{
	if ( eType != SIREventType::JoystickAdded && eType != SIREventType::JoystickRemoved ) {
		return SIRWindowResult::InvalidArgument;
	}
	SIREventData event{};
	event.type = eType;
	event.timestamp = nTimestampNs;
	event.jdevice.deviceId = nDeviceId;
	return publish( event );
}

SIRWindowResult SIRNativeEventPublisherWin32::emitJoystickButton( uint32_t nDeviceId, uint8_t nButton, bool bDown, uint64_t nTimestampNs ) noexcept
{
	SIREventData event{};
	event.type = bDown ? SIREventType::JoystickButtonDown : SIREventType::JoystickButtonUp;
	event.timestamp = nTimestampNs;
	event.jbutton.deviceId = nDeviceId;
	event.jbutton.button = nButton;
	event.jbutton.down = bDown;
	return publish( event );
}

SIRWindowResult SIRNativeEventPublisherWin32::emitJoystickAxis( uint32_t nDeviceId, uint8_t nAxis, int16_t nValue, uint64_t nTimestampNs ) noexcept
{
	SIREventData event{};
	event.type = SIREventType::JoystickAxisMotion;
	event.timestamp = nTimestampNs;
	event.jaxis.deviceId = nDeviceId;
	event.jaxis.axis = nAxis;
	event.jaxis.value = nValue;
	return publish( event );
}

SIRWindowResult SIRNativeEventPublisherWin32::emitJoystickHat( uint32_t nDeviceId, uint8_t nHat, SIRJoystickHat eValue, uint64_t nTimestampNs ) noexcept
{
	SIREventData event{};
	event.type = SIREventType::JoystickHatMotion;
	event.timestamp = nTimestampNs;
	event.jhat.deviceId = nDeviceId;
	event.jhat.hat = nHat;
	event.jhat.value = eValue;
	return publish( event );
}
