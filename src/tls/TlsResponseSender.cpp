#include "tls/TlsResponseSender.h"

#include "tls/TlsConnectionState.h"

namespace myhttp
{
	bool sendTlsResponseAndShutdown(
			const muduo::net::TcpConnectionPtr& connection,
			TlsConnectionState& tlsState,
			const std::string& plaintextResponse,
			std::string& error)
	{
		error.clear();

		if(!connection)
		{
			error = "TCP connection is null";
			return false;
		}

		std::string encryptedResponse;
		if(!tlsState.encryptApplicationData(plaintextResponse, encryptedResponse))
		{
			error = "failed to encrypt HTTP response: " + tlsState.lastError();
			connection->shutdown();
			return false;
		}

		std::string shutdownOutput;
		if(!tlsState.beginTlsShutdown(shutdownOutput))
		{
			error = "failed to generate TLS close_notify: " + tlsState.lastError();
			//HTTP响应成功加密，即使close_notify生成失败，也能将响应发送
			connection->send(encryptedResponse);
			connection->shutdown();
			return false;
		}
		encryptedResponse += shutdownOutput;
		connection->send(encryptedResponse);
		connection->shutdown();
		return true;
	}
}

