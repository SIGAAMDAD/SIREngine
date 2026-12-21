#include <Core/Platform/Shared/SIRApplication.h>

class SIRApplicationTestHost final : public SIRApplication
{
public:
	explicit SIRApplicationTestHost( const SIRApplicationProfile& profile ) noexcept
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
		requestExit( -1 );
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
	SIRApplicationTestHost application( profile );
	if ( !application.initialize() ) {
		return 1;
	}
	if ( application.run() != -1 || application.getPumpCount() != 1 ) {
		return 2;
	}
	return 0;
}
