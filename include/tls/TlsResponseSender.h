#pragma once

#include <muduo/net/TcpConnection.h>

#include <string>

namespace myhttp
{
	class TlsConnectionState;

	bool sendTlsResponseAndShutdown(
			const muduo::net::TcpConnectionPtr& connection,
			TlsConnectionState& tlsState,
			const std::string& plaintextResponse,
			std::string& error);
}
