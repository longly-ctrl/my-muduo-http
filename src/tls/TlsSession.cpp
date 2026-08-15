#include "tls/TlsSession.h"
#include "tls/TlsContext.h"

#include <openssl/bio.h>
#include <openssl/err.h>
#include <openssl/ssl.h>

#include <algorithm>
#include <array>
#include <climits>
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
	TlsSession::TlsSession(const TlsContext& context)
	{
		if(!context.isReady())
		{
			lastError_ = "TLS context is not ready";
			return;
		}
		using SslPtr = std::unique_ptr<SSL, decltype(&SSL_free)>;
		using BioPtr = std::unique_ptr<BIO, decltype(&BIO_free)>;

		ERR_clear_error();
		SslPtr candidate(SSL_new(context.nativeHandle()),
				&SSL_free);
		
		if(!candidate)
		{
			lastError_ = makeOpenSslError("SSL_new");
			return;
		}

		BioPtr inputBio(BIO_new(BIO_s_mem()),
				&BIO_free);

		if(!inputBio)
		{
			lastError_ = makeOpenSslError("BIO_new input");
			return;
		}

		BioPtr outputBio(BIO_new(BIO_s_mem()),
				&BIO_free);
		if(!outputBio)
		{
			lastError_ = makeOpenSslError("BIO_new output");
			return;
		}

		BIO_set_mem_eof_return(inputBio.get(), -1);
		BIO_set_mem_eof_return(outputBio.get(), -1);

		SSL_set_bio(candidate.get(),
				inputBio.release(),
				outputBio.release());
		SSL_set_accept_state(candidate.get());
		ssl_ = candidate.release();
	}

	TlsSession::~TlsSession()
	{
		if(ssl_ != nullptr)
		{
			SSL_free(ssl_);
			ssl_ = nullptr;
		}
	}

	bool TlsSession::feedEncrypted(const char* data, std::size_t length)
	{
		lastError_.clear();
		if(ssl_ == nullptr)
		{
			lastError_ = "TLS session is not ready";
			return false;
		}
		if(length == 0)
		{
			return true;
		}
		if(data == nullptr)
		{
			lastError_ = "encrypted input is null while length is not zero";
			return false;
		}

		BIO* inputBio = SSL_get_rbio(ssl_);
		if(inputBio == nullptr)
		{
			lastError_ = "TLS input BIO is null";
			return false;
		}

		std::size_t offset = 0;
		while(offset < length)
		{
			const std::size_t remaining = length - offset;
			const int chunkSize = static_cast<int>(std::min(
						remaining, static_cast<std::size_t>(INT_MAX)));
			ERR_clear_error();
			const int written = BIO_write(inputBio,
					data + offset,
					chunkSize);
			if(written <= 0)
			{
				lastError_ = makeOpenSslError("BIO_write encrypted input");
				return false;
			}
			offset += static_cast<std::size_t>(written);
		}
		return true;
	}

	TlsSession::HandshakeResult TlsSession::advanceHandshake()
	{
		lastError_.clear();
		if(ssl_ == nullptr)
		{
			lastError_ = "TLS session is not ready";
			return HandshakeResult::kError;
		}

		ERR_clear_error();
		const int result = SSL_do_handshake(ssl_);
		if(result == 1)
		{
			return HandshakeResult::kFinished;
		}

		const int sslError = SSL_get_error(ssl_, result);
		if(sslError == SSL_ERROR_WANT_READ || sslError == SSL_ERROR_WANT_WRITE)
		{
			return HandshakeResult::kNeedMoreData;
		}

		lastError_ = makeOpenSslError("SSL_do_handshake");
		if(ERR_peek_error() == 0)
		{
			lastError_ += ", SSL error code=" + std::to_string(sslError);
		}
		return HandshakeResult::kError;
	}

	TlsSession::ReadResult TlsSession::readPlaintext(std::string& plaintext)
	{
		lastError_.clear();
		plaintext.clear();
		if(ssl_ == nullptr)
		{
			lastError_ = "TLS session is not ready";
			return ReadResult::kError;
		}
		if(!handshakeFinished())
		{
			lastError_ = "cannot read TLS application data "
				"before handshake finishes";
			return ReadResult::kError;
		}
		std::array<char, 4096> buffer{};
		while(true)
		{
			ERR_clear_error();
			const int bytesRead = SSL_read(
					ssl_,
					buffer.data(),
					static_cast<int>(buffer.size()));
			if(bytesRead > 0)
			{
				plaintext.append(buffer.data(),
						static_cast<std::size_t>(bytesRead));
				continue;
			}
			const int sslError = SSL_get_error(ssl_, bytesRead);
			if(sslError == SSL_ERROR_WANT_READ || sslError == SSL_ERROR_WANT_WRITE)
			{
				if(plaintext.empty())
				{
					return ReadResult::kNeedMoreData;
				}
				return ReadResult::kData;
			}
			if(sslError == SSL_ERROR_ZERO_RETURN)
			{
				if(plaintext.empty())
				{
					return ReadResult::kClosed;
				}
				return ReadResult::kData;
			}
			lastError_ = makeOpenSslError("SSL_read") + ", SSL error code=" 
				+ std::to_string(sslError);
			return ReadResult::kError;
		}
	}

	bool TlsSession::writePlaintext(const std::string& plaintext)
	{
		lastError_.clear();
		if(ssl_ == nullptr)
		{
			lastError_ = "TLS session is not ready";
			return false;
		}
		if(!handshakeFinished())
		{
			lastError_ = "cannot write TLS application data "
				"before handshake finishes";
			return false;
		}
		if(plaintext.empty())
		{
			return true;
		}
		std::size_t offset = 0;
		while(offset < plaintext.size())
		{
			const std::size_t remaining = plaintext.size() - offset;
			const int chunkSize = static_cast<int>(std::min(remaining, static_cast<std::size_t>(INT_MAX)));
			ERR_clear_error();
			const int bytesWritten = SSL_write(ssl_, plaintext.data() + offset, chunkSize);
			if(bytesWritten <= 0)
			{
				const int sslError = SSL_get_error(ssl_, bytesWritten);
				lastError_ = makeOpenSslError("SSL_write") + ", SSL error code=" + std::to_string(sslError);
				return false;
			}
			offset += static_cast<std::size_t>(bytesWritten);
		}
		return true;
	}

	TlsSession::ShutdownResult TlsSession::beginShutdown()
	{
		lastError_.clear();
		if(ssl_ == nullptr)
		{
			lastError_ = "TLS seesion is not ready";
			return ShutdownResult::kError;
		}
		if(!handshakeFinished())
		{
			lastError_ = "cannot shut down TLS session "
				"before handshake finishes";
			return ShutdownResult::kError;
		}
		ERR_clear_error();
		const int result = SSL_shutdown(ssl_);
		if(result == 1)
		{
			return ShutdownResult::kFinished;
		}
		if(result == 0)
		{
			return ShutdownResult::kSent;
		}
		const int sslError = SSL_get_error(ssl_, result);
		if(sslError == SSL_ERROR_WANT_READ || sslError == SSL_ERROR_WANT_WRITE)
		{
			return ShutdownResult::kNeedMoreData;
		}
		lastError_ = makeOpenSslError("SSL_shutdown") + ", SSL error code=" + std::to_string(sslError);
		return ShutdownResult::kError;
	}

	std::string TlsSession::takeEncryptedOutput()
	{
		lastError_.clear();
		if(ssl_ == nullptr)
		{
			lastError_ = "TLS session is not ready";
			return {};
		}

		BIO* outputBio = SSL_get_wbio(ssl_);
		if(outputBio == nullptr)
		{
			lastError_ = "TLS output BIO is null";
			return {};
		}

		std::string encryptedOutput;
		std::array<char, 4096> buffer{};

		while(BIO_ctrl_pending(outputBio) > 0)
		{
			ERR_clear_error();
			const int byteRead = BIO_read(outputBio,
					buffer.data(),
					static_cast<int>(buffer.size()));
			if(byteRead <= 0)
			{
				lastError_ = makeOpenSslError("BIO_read encrypted output");
				return {};
			}
			encryptedOutput.append(buffer.data(), static_cast<std::size_t>(byteRead));
		}
		return encryptedOutput;
	}

	bool TlsSession::isReady() const noexcept
	{
		return ssl_ != nullptr;
	}

	bool TlsSession::handshakeFinished() const noexcept
	{
		return ssl_ != nullptr &&
			SSL_is_init_finished(ssl_) == 1;
	}

	const std::string& TlsSession::lastError() const noexcept
	{
		return lastError_;
	}
}
