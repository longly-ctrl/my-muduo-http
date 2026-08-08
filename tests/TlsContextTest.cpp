#include "tls/TlsContext.h"

#include <iostream>

int main(int argc, char* argv[])
{
	if(argc != 3)
	{
		std::cerr
			<< "usage: tls_context_test <certificate> <private-key>\n";
		return 1;
	}
	const char* certificateFile = argv[1];
	const char* privateKeyFile = argv[2];

	myhttp::TlsContext context;

	if(!context.initialize(certificateFile, privateKeyFile))
	{
		std::cerr
			<< "failed to initialize TLS context: "
			<< context.lastError() << '\n';
		return 2;
	}
	if(!context.isReady())
	{
		std::cerr
			<< "TLS context reports that it is not ready\n";
		return 3;
	}

	if(context.nativeHandle() == nullptr)
	{
		std::cerr
			<< "native SSL_CTX handle is null\n";
		return 4;
	}

	std::cout << "tls_context_test passed\n";
}
