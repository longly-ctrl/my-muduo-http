#pragma once

#include "http/HttpContext.h"
#include "tls/TlsSession.h"

#include <muduo/net/Buffer.h>

#include <string>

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

		TlsSession::HandshakeResult processHandshake(
				muduo::net::Buffer* networkBuffer,
				std::string& encryptedOutput);

		TlsSession::ReadResult processApplicationData(
				muduo::net::Buffer* networkBuffer);

		bool encryptApplicationData(const std::string& plaintext, std::string& encryptedOutput);

		bool beginTlsShutdown(std::string& encryptedOutput);

		const std::string& lastError() const noexcept;

	private:
		TlsSession tlsSession_;
		HttpContext httpContext_;
		muduo::net::Buffer plaintextBuffer_;
		std::string lastError_;
	};
}

