#include "tls/TlsSession.h"
#include "tls/TlsContext.h"

#include <iostream>

int main(int argc, char* argv[])
{
	if(argc != 3)
	{
		std::cerr 
			<< "usage: tls_session_test "
			<< "<certificate> <private-key>\n";
		return 1;
	}

	myhttp::TlsContext context;
	if(!context.initialize(argv[1], argv[2]))
	{
		std::cerr 
			<< "TLS context initialization failed: "
			<< context.lastError() << '\n';
		return 2;
	}

	myhttp::TlsSession session(context);

	if(!session.isReady())
	{
		std::cerr 
			<< "TLS session creation failed: "
			<< session.lastError() << '\n';
		return 3;
	}

	if(session.handshakeFinished())
	{
		std::cerr
			<< "handshake unexpectedly finished "
			<< "before receiving ClientHello\n";
		return 4;
	}

	const auto handshakeResult = session.advanceHandshake();
	if(handshakeResult != myhttp::TlsSession::HandshakeResult::kNeedMoreData)
	{
		std::cerr
			<< "excepted handshake to wait for ClientHello";
		if(!session.lastError().empty())
		{
			std::cerr << ": " << session.lastError();
		}

		std::cerr << '\n';
		return 5;
	}

	const std::string encryptedOutput = session.takeEncryptedOutput();
	if(!session.lastError().empty())
	{
		std::cerr
			<< "failed to read TLS output: "
			<< session.lastError() << '\n';
		return 6;
	}
	if(!encryptedOutput.empty())
	{
		std::cerr 
			<< "server unexpectedly produced TLS data "
			<< "before receiving ClientHello\n";
		return 7;
	}
	std::cout 
		<< "tls_session_test passed: "
		<< "handshake corrently waits for ClientHello\n";
	return 0;
}
