#include <Core/Platform/Shared/SIRApplication.h>

class SIRApplicationPumpTestHost final : public SIRApplication
{
public:
	explicit SIRApplicationPumpTestHost( const SIRApplicationProfile& profile ) noexcept
		: SIRApplication( profile )
	{
	}

	uint32_t getPumpCount( void ) const noexcept
	{
		return m_nPumpCount;
	}

protected:
	bool initializePlatform( void ) noexcept override
	{
		return true;
	}

	void shutdownPlatform( void ) noexcept override
	{
	}

	void pump( void ) noexcept override
	{
		++m_nPumpCount;
		requestExit( 0 );
	}

	void wait( uint32_t nMilliseconds ) noexcept override
	{
		static_cast<void>( nMilliseconds );
	}

private:
	uint32_t m_nPumpCount = 0;
};

int main( void )
{
	SIRApplicationProfile profile{};
	profile.Memory = { 32ULL << 20U, 24ULL << 20U, 1ULL << 20U, 16 };
	profile.bHeadless = true;
	SIRApplicationPumpTestHost application( profile );
	if ( !application.initialize() ) {
		return 1;
	}
	return application.run() == 0 && application.getPumpCount() == 1 ? 0 : 2;
}
