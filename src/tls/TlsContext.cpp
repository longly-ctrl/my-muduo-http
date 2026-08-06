#include "tls/TlsContext.h"

#include <openssl/err.h>
#include <openssl/ssl.h>

#include <array>
#include <memory>
#include <string>

namespace
{
	std::string makeOpenSslError(const std::string& operation)
	{
		const unsigned long errorCode = ERR_get_error();
		if(errorCode == 0)
		{
			return operation + " failed";
		}

		std::array<char, 256> buffer{};

		ERR_error_string_n(errorCode,
				buffer.data(),
				buffer.size());
		return operation + " failed: " + buffer.data();
	}
}

namespace myhttp
{
	TlsContext::~TlsContext()
	{
		if(context_ != nullptr)
		{
			SSL_CTX_free(context_);
			context_ = nullptr;
		}
	}

	bool TlsContext::initialize(
			const std::string& certificateFile,
			const std::string& privateKeyFile)
	{
		lastError_.clear();
		if(context_ != nullptr)
		{
			lastError_ = "TLS context is already initialized";
			return false;
		}
		if(certificateFile.empty())
		{
			lastError_ = "TLS certificate file is empty";
			return false;
		}
		if(privateKeyFile.empty())
		{
			lastError_ = "TLS private key file is empty";
			return false;
		}
		ERR_clear_error();

		using ContextPtr = std::unique_ptr<SSL_CTX, decltype(&SSL_CTX_free)>;

		ContextPtr candidate(SSL_CTX_new(TLS_server_method()),
				&SSL_CTX_free);

		if(!candidate)
		{
			lastError_ = makeOpenSslError("SSL_CTX_new");
			return false;
		}

		ERR_clear_error();

		if(SSL_CTX_set_min_proto_version(candidate.get(),
					TLS1_2_VERSION) != 1)
		{
			lastError_ = makeOpenSslError("SSL_CTX_set_min_proto_version");
			return false;
		}
		SSL_CTX_set_options(candidate.get(),
				SSL_OP_NO_COMPRESSION);

		ERR_clear_error();
		if(SSL_CTX_use_certificate_chain_file(candidate.get(),
					certificateFile.c_str()) != 1)
		{
			lastError_ = makeOpenSslError("SSL_CTX_use_certificate_chain_file");
			return false;

		}

		ERR_clear_error();
		if(SSL_CTX_use_PrivateKey_file(candidate.get(),
					privateKeyFile.c_str(),
					SSL_FILETYPE_PEM) != 1)
		{
			lastError_ = makeOpenSslError("SSL_CTX_use_PrivateKey_file");
			return false;
		}

		ERR_clear_error();
		if(SSL_CTX_check_private_key(candidate.get()) != 1)
		{
			lastError_ = makeOpenSslError("SSL_CTX_check_private_key");
			return false;
		}

		context_ = candidate.release();
		return true;
	}

	bool TlsContext::isReady() const noexcept
	{
		return context_ != nullptr;
	}

	SSL_CTX* TlsContext::nativeHandle() const noexcept
	{
		return context_;
	}

	const std::string& TlsContext::lastError() const noexcept
	{
		return lastError_;
	}
}
