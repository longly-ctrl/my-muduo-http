#pragma once

#include <openssl/types.h>

#include <cstddef>
#include <string>

namespace myhttp
{
	class TlsContext;

	class TlsSession
	{
	public:
		enum class HandshakeResult
		{
			kFinished,
			kNeedMoreData,
			kError
		};
		explicit TlsSession(const TlsContext& context);
		~TlsSession();

		TlsSession(const TlsSession&) = delete;
		TlsSession& operator=(const TlsSession&) = delete;

		TlsSession(TlsSession&&) = delete;
		TlsSession& operator=(TlsSession&&) = delete;

		bool isReady() const noexcept;
		bool handshakeFinished() const noexcept;

		bool feedEncrypted(const char* data, std::size_t length);

		HandshakeResult advanceHandshake();
		std::string takeEncryptedOutput();

		const std::string& lastError() const noexcept;

	private:
		SSL* ssl_ = nullptr;
		std::string lastError_;
	};
}
