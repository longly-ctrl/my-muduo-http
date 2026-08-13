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

	TlsSession::HandshakeResult TlsConnectionState::processHandshake(
			muduo::net::Buffer* networkBuffer,
			std::string& encryptedOutput)
	{
		lastError_.clear();
		encryptedOutput.clear();

		if(!tlsSession_.isReady())
		{
			lastError_ = "TLS session is not ready";
			return TlsSession::HandshakeResult::kError;
		}
		if(networkBuffer == nullptr)
		{
			lastError_ = "network buffer is null";
			return TlsSession::HandshakeResult::kError;
		}
		if(tlsSession_.handshakeFinished())
		{
			return TlsSession::HandshakeResult::kFinished;
		}

		const std::size_t encryptedBytes = networkBuffer->readableBytes();
		if(!tlsSession_.feedEncrypted(networkBuffer->peek(), encryptedBytes))
		{
			lastError_ = tlsSession_.lastError();
			return TlsSession::HandshakeResult::kError;
		}
		networkBuffer->retrieveAll();
		const TlsSession::HandshakeResult result = tlsSession_.advanceHandshake();
		const std::string handshakeError = tlsSession_.lastError();

		encryptedOutput = tlsSession_.takeEncryptedOutput();
		if(!tlsSession_.lastError().empty())
		{
			lastError_ = tlsSession_.lastError();
			return TlsSession::HandshakeResult::kError;
		}
		if(result == TlsSession::HandshakeResult::kError)
		{
			if(handshakeError.empty())
			{
				lastError_ = "TLS handshake failed";
			}
			else
			{
				lastError_ = handshakeError;
			}
		}
		return result;
	}

	TlsSession::ReadResult TlsConnectionState::processApplicationData(
			muduo::net::Buffer* networkBuffer)
	{
		lastError_.clear();
		if(networkBuffer == nullptr)
		{
			lastError_ = "network buffer is null";
			return TlsSession::ReadResult::kError;
		}
		const std::size_t encryptedBytes = networkBuffer->readableBytes();
		if(!tlsSession_.feedEncrypted(networkBuffer->peek(), encryptedBytes))
		{
			lastError_ = tlsSession_.lastError();
			return TlsSession::ReadResult::kError;
		}
		networkBuffer->retrieveAll();
		std::string plaintext;
		const TlsSession::ReadResult result = tlsSession_.readPlaintext(plaintext);
		if(result == TlsSession::ReadResult::kError)
		{
			lastError_ = tlsSession_.lastError();
			return result;
		}
		if(!plaintext.empty())
		{
			plaintextBuffer_.append(plaintext.data(),
					plaintext.size());
		}
		return result;
	}

	bool TlsConnectionState::encryptApplicationData(const std::string& plaintext,
			std::string& encryptedOutput)
	{
		lastError_.clear();
		encryptedOutput.clear();
		if(!tlsSession_.writePlaintext(plaintext))
		{
			lastError_ = tlsSession_.lastError();
			return false;
		}
		encryptedOutput = tlsSession_.takeEncryptedOutput();
		if(!tlsSession_.lastError().empty())
		{
			lastError_ = tlsSession_.lastError();
			return false;
		}
		if(!plaintext.empty() && encryptedOutput.empty())
		{
			lastError_ = "TLS encryption produced no output";
			return false;
		}
		return true;
	}

	bool TlsConnectionState::beginTlsShutdown(std::string& encryptedOutput)
	{
		lastError_.clear();
		encryptedOutput.clear();

		const TlsSession::ShutdownResult result = tlsSession_.beginShutdown();
		const std::string shutdownError = tlsSession_.lastError();
		encryptedOutput = tlsSession_.takeEncryptedOutput();
		if(!tlsSession_.lastError().empty())
		{
			lastError_ = tlsSession_.lastError();
			return false;
		}
		if(result == TlsSession::ShutdownResult::kError)
		{
			if(shutdownError.empty())
			{
				lastError_ = "TLS shutdown failed";
			}
			else
			{
				lastError_ = shutdownError;
			}
			return false;
		}
		return true;
	}

	const std::string& TlsConnectionState::lastError() const noexcept
	{
		return lastError_;
	}
}


