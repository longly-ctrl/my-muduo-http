#pragma once

#include <openssl/types.h>

#include <string>

namespace myhttp
{
	class TlsContext
	{
	public:
		TlsContext() = default;
		~TlsContext();

		TlsContext(const TlsContext&) = delete;
		TlsContext& operator=(const TlsContext&) = delete;

		TlsContext(TlsContext&&) = delete;
		TlsContext& operator=(TlsContext&&) = delete;

		bool initialize(const std::string& certificateFile,
				const std::string& privateKeyFile);

		bool isReady() const noexcept;

		SSL_CTX* nativeHandle() const noexcept;

		const std::string& lastError() const noexcept;

	private:
		SSL_CTX* context_ = nullptr;
		std::string lastError_;
	};
}
