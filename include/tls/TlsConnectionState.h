#pragma once

#include "http/HttpContext.h"
#include "tls/TlsSession.h"

#include <muduo/net/Buffer.h>

namespace myhttp
{
	class TlsContext;

	class TlsConnectionState
	{
	public:
		explicit TlsConnectionState(const TlsContext& tlsContext);

		TlsConnectionState(const TlsConnectionState&) = delete;
		TlsConnectionState& operator=(const TlsConnectionState&) = delete;

		TlsConnectionState(TlsConnectionState&&) = delete;
		TlsConnectionState& operator=(TlsConnectionState&&) = delete;

		bool isReady() const noexcept;

		TlsSession& tlsSession() noexcept;
		const TlsSession& tlsSession() const noexcept;

		HttpContext& httpContext() noexcept;
		const HttpContext& httpContext() const noexcept;

		muduo::net::Buffer& plaintextBuffer() noexcept;

	private:
		TlsSession tlsSession_;
		HttpContext httpContext_;
		muduo::net::Buffer plaintextBuffer_;
	};
}

