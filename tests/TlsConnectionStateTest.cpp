#include "tls/TlsConnectionState.h"
#include "tls/TlsContext.h"

#include <iostream>

int main(int argc, char* argv[])
{
	if(argc != 3)
	{
		std::cerr
			<< "usage: tls_connection_state_test "
			<< "<certificate> <private-key>\n";
		return 1;
	}

	myhttp::TlsContext tlsContext;
	if(!tlsContext.initialize(argv[1], argv[2]))
	{
		std::cerr
			<< "TLS context initialization failed: "
			<< tlsContext.lastError() << '\n';
		return 2;
	}

	myhttp::TlsConnectionState state(tlsContext);
	if(!state.isReady())
	{
		std::cerr
			<< "TLS connection state is not ready: "
			<< state.tlsSession().lastError() << '\n';
		return 3;
	}

	if(state.tlsSession().handshakeFinished())
	{
		std::cerr << "TLS handshake unexpectedly finished\n";
		return 4;
	}

	if(state.httpContext().gotAll())
	{
		std::cerr
			<< "HTTP context unexceptedly contains "
			<< "a compelte request\n";
		return 5;
	}

	if(state.plaintextBuffer().readableBytes() != 0)
	{
		std::cerr
			<< "plaintext buffer is not empty\n";
		return 6;
	}

	std::cout << "tls_connection_state_test passed\n";
	return 0;
}
