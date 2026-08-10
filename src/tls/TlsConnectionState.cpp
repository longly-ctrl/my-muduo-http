#include "tls/TlsConnectionState.h"

#include "tls/TlsContext.h"

namespace myhttp
{
	TlsConnectionState::TlsConnectionState(const TlsContext& tlsContext)
		: tlsSession_(tlsContext)
	{}

	bool TlsConnectionState::isReady() const noexcept
	{
		return tlsSession_.isReady();
	}

	TlsSession& TlsConnectionState::tlsSession() noexcept
	{
		return tlsSession_;
	}

	const TlsSession& TlsConnectionState::tlsSession() const noexcept
	{
		return tlsSession_;
	}

	HttpContext& TlsConnectionState::httpContext() noexcept
	{
		return httpContext_;
	}

	const HttpContext& TlsConnectionState::httpContext() const noexcept
	{
		return httpContext_;
	}

	muduo::net::Buffer& TlsConnectionState::plaintextBuffer() noexcept
	{
		return plaintextBuffer_;
	}
}


