#include <Core/Input/SIRInputSystem.h>
#include <stdlib.h>
#if defined( _MSC_VER )
	#include <malloc.h>
#endif

class SIRInputSystemTestDriver final : public SIRNativeInputDriver
{
public:
	explicit SIRInputSystemTestDriver( SIRSPSCEventRing<SIREventData, 0>& eventQueue ) noexcept
		: SIRNativeInputDriver( eventQueue )
	{
	}

	SIRNativeInputBackend getBackend( void ) const noexcept override
	{
		return SIRNativeInputBackend::Sdl;
	}

	void pumpEvents( void ) noexcept override
	{
		++m_nPumpCount;
	}

	bool isKeyPressed( SIRKeycode key ) const noexcept override
	{
		static_cast<void>( key );
		return false;
	}

	bool isMouseButtonPressed( SIRMouseButton mouseButton ) const noexcept override
	{
		static_cast<void>( mouseButton );
		return false;
	}

	uint32_t m_nPumpCount = 0;
};

static void *sirInputTestAllocate( void *, size_t nBytes, size_t nAlignment ) noexcept
{
	if ( nAlignment < sizeof( void * ) ) {
		nAlignment = sizeof( void * );
	}
#if defined( _MSC_VER )
	return _aligned_malloc( nBytes, nAlignment );
#else
	void *pMemory = nullptr;
	return posix_memalign( &pMemory, nAlignment, nBytes ) == 0 ? pMemory : nullptr;
#endif
}

static void sirInputTestDeallocate( void *, void *pMemory ) noexcept
{
#if defined( _MSC_VER )
	_aligned_free( pMemory );
#else
	free( pMemory );
#endif
}

int main( void )
{
	SIRSPSCEventRing<SIREventData, 0> eventQueue;
	SIRInputSystemTestDriver driver( eventQueue );
	const SIRSharedAllocationCallbacks callbacks = { nullptr, sirInputTestAllocate, sirInputTestDeallocate };
	SIRSharedPtr<SIRNativeInputDriver> inputDriver = SIRAdoptShared<SIRNativeInputDriver>( &driver, callbacks, []( SIRNativeInputDriver * ) noexcept {
	} );
	SIRInputSystem inputSystem( inputDriver );
	if ( inputSystem.initialize() != SIRSystemResult::SystemOk || inputSystem.initialize() != SIRSystemResult::SystemBusy ) {
		return 1;
	}
	inputSystem.update( 0.016F );
	if ( driver.m_nPumpCount != 1 || inputSystem.shutdown() != SIRSystemResult::SystemOk ) {
		return 2;
	}
	return inputSystem.shutdown() == SIRSystemResult::SystemOk ? 0 : 3;
}
