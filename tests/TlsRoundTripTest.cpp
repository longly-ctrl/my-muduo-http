#include "http/HttpContext.h"
#include "tls/TlsConnectionState.h"
#include "tls/TlsContext.h"

#include <muduo/net/Buffer.h>

#include <openssl/err.h>
#include <openssl/ssl.h>

#include <array>
#include <iostream>
#include <memory>
#include <string>

namespace
{

std::string getOpenSslError(const std::string& operation)
{
	const unsigned long errorCode = ERR_get_error();
	if(errorCode == 0)
	{
		return operation + " failed";
	}
	
	std::array<char, 256> buffer{};
	ERR_error_string_n(errorCode, buffer.data(), buffer.size());

	return operation + " failed: " + buffer.data();
}

bool drainBio(BIO* bio, std::string& output, std::string& error)
{
	if(bio == nullptr)
	{
		error = "BIO is null";
		return false;
	}
	std::array<char, 4096> buffer{};
	while(BIO_ctrl_pending(bio) > 0)
	{
		const int bytesRead = BIO_read(bio, buffer.data(), buffer.size());
		if(bytesRead <= 0)
		{
			error = getOpenSslError("BIO_read");
			return false;
		}
		output.append(buffer.data(), static_cast<std::size_t>(bytesRead));
	}
	return true;
}

bool writeBio(BIO* bio, const std::string& input, std::string& error)
{
	if(bio == nullptr)
	{
		error = "BIO is null";
		return false;
	}
	std::size_t offset = 0;
	while(offset < input.size())
	{
		const int bytesWritten = BIO_write(bio, input.data() + offset, static_cast<int>(input.size() - offset));
		if(bytesWritten <= 0)
		{
			error = getOpenSslError("BIO_write");
			return false;
		}
		offset += static_cast<std::size_t>(bytesWritten);
	}
	return true;
}
}

int main(int argc, char* argv[])
{
	if(argc != 3)
	{
		std::cerr 
			<< "usage: tls_round_trip_test "
			<< "<certificate.pem> <private-key.pem>\n";
		return 1;
	}
	//1.创建服务端TLS上下文
	myhttp::TlsContext serverContext;
	if(!serverContext.initialize(argv[1], argv[2]))
	{
		std::cerr
			<< "server TLS initialization failed: "
			<< serverContext.lastError()
			<< '\n';
		return 2;
	}
	SSL_CTX* nativeServerContext = serverContext.nativeHandle();
	if(nativeServerContext == nullptr)
	{
		std::cerr << "server native SSL_CTX is null\n";
		return 201;
	}
	const int minimumProtocolVersion = SSL_CTX_get_min_proto_version(nativeServerContext);
	if(minimumProtocolVersion != TLS1_2_VERSION)
	{
		std::cerr
			<< "unexpected minimum TLS version: "
			<< minimumProtocolVersion
			<< ", expected: "
			<< TLS1_2_VERSION
			<< '\n';
		return 202;
	}
	const auto tlsOptions = SSL_CTX_get_options(nativeServerContext);
	if((tlsOptions & SSL_OP_NO_COMPRESSION) == 0)
	{
		std::cerr << "TLS compression is not disabled\n";
		return 203;
	}
	//2.创建服务端单链接TLS状态
	myhttp::TlsConnectionState serverState(serverContext);
	if(!serverState.isReady())
	{
		std::cerr
			<< "server TLS connection state is not ready: "
			<< serverState.tlsSession().lastError()
			<< '\n';
		return 3;
	}
	//3.创建测试用TLS客户端
	//SSL_CTX: TLS服务器的公共配置
	using SslContextPointer = std::unique_ptr<SSL_CTX, decltype(&SSL_CTX_free)>;
	//SSL: 某一条客户端连接的独立TLS会话
	using SslPointer = std::unique_ptr<SSL, decltype(&SSL_free)>;
	using BioPointer = std::unique_ptr<BIO, decltype(&BIO_free)>;

	SslContextPointer clientContext(SSL_CTX_new(TLS_client_method()), &SSL_CTX_free);
	if(!clientContext)
	{
		std::cerr << getOpenSslError("SSL_CTX_new") << '\n';
		return 4;
	}
	//测试使用自签名证书，因此不验证证书链（不用身份可信性验证）
	SSL_CTX_set_verify(clientContext.get(), SSL_VERIFY_NONE, nullptr);
	//固定TLS1.2,使测试过程容易观察
	if(SSL_CTX_set_min_proto_version(clientContext.get(), TLS1_2_VERSION) != 1
			|| SSL_CTX_set_max_proto_version(clientContext.get(), TLS1_2_VERSION) != 1)
	{
		std::cerr << getOpenSslError("setting client TLS version") << '\n';
		return 5;
	}

	SslPointer client(SSL_new(clientContext.get()), &SSL_free);
	if(!client)
	{
		std::cerr << getOpenSslError("SSL_new") << '\n';
		return 6;
	}

	BioPointer clientInput(BIO_new(BIO_s_mem()), &BIO_free);
	BioPointer clientOutput(BIO_new(BIO_s_mem()), &BIO_free);
	if(!clientInput || !clientOutput)
	{
		std::cerr << getOpenSslError("BIO_new") << '\n';
		return 7;
	}
	//内存BIO里无数据可读，BIO返回-1并设置重读标志
	BIO_set_mem_eof_return(clientInput.get(), -1);
	BIO_set_mem_eof_return(clientOutput.get(), -1);

	//SSL_set_bio使SSL接管两个BIO的所有权
	SSL_set_bio(client.get(), clientInput.release(), clientOutput.release());
	SSL_set_connect_state(client.get());


	//4.在内存中交换客户端和服务端的握手报文
	bool handshakeFinished = false;
	for(int round = 0; round < 32; ++round)
	{
		ERR_clear_error();
		const int clientResult = SSL_do_handshake(client.get());
		if(clientResult != 1)
		{
			const int clientError = SSL_get_error(client.get(), clientResult);
			if(clientError != SSL_ERROR_WANT_READ && clientError != SSL_ERROR_WANT_WRITE)
			{
				std::cerr 
					<< "client handshake failed, SSL error: "
					<< clientError
					<< '\n';
				return 8;
			}
		}
		std::string clientEncrypted;
		std::string error;

		if(!drainBio(SSL_get_wbio(client.get()), clientEncrypted, error))
		{
			std::cerr << error << '\n';
			return 9;
		}
		if(!clientEncrypted.empty())
		{
			muduo::net::Buffer networkInput;
			networkInput.append(clientEncrypted.data(), clientEncrypted.size());
			std::string serverEncrypted;
			const auto serverResult = serverState.processHandshake(
					&networkInput, serverEncrypted);
			if(serverResult == myhttp::TlsSession::HandshakeResult::kError)
			{
				std::cerr
					<< "server handshake failed: "
					<< serverState.lastError()
					<< '\n';
				return 10;
			}
			if(!serverEncrypted.empty())
			{
				if(!writeBio(SSL_get_rbio(client.get()), serverEncrypted, error))
				{
					std::cerr << error << '\n';
					return 11;
				}
			}
		}
		if(SSL_is_init_finished(client.get()) == 1 && serverState.tlsSession().handshakeFinished())
		{
			handshakeFinished = true;
			break;
		}
	}

	if(!handshakeFinished)
	{
		std::cerr
			<< "TLS handshake did not finish "
			<< "within 32 rounds\n";
		return 12;
	}
	//客户端发送加密HTTP请求
	const std::string httpRequest = 
		"GET /hello HTTP/1.1\r\n"
		"Host: localhost\r\n"
		"Connection: close\r\n"
		"\r\n";
	const int requestBytesWritten = SSL_write(client.get(), httpRequest.data(),
			static_cast<int>(httpRequest.size()));
	if(requestBytesWritten != static_cast<int>(httpRequest.size()))
	{
		std::cerr
			<< getOpenSslError("client SSL_write") << '\n';
		return 13;
	}

	std::string encryptedRequest;
	std::string error;
	if(!drainBio(SSL_get_wbio(client.get()), encryptedRequest, error))
	{
		std::cerr << error << '\n';
		return 14;
	}
	if(encryptedRequest.empty())
	{
		std::cerr
			<< "client produced no encrypted request data\n";
		return 15;
	}
	//6.服务端解密请求
	muduo::net::Buffer serverNetworkInput;
	serverNetworkInput.append(encryptedRequest.data(),
			encryptedRequest.size());
	const auto readResult = serverState.processApplicationData(&serverNetworkInput);
	if(readResult != myhttp::TlsSession::ReadResult::kData)
	{
		std::cerr
			<< "server did not produced plaintext data: "
			<< serverState.lastError()
			<< '\n';
		return 16;
	}
	//使用HttpContext解析明文
	const bool parseSucceeded = serverState.httpContext().parseRequest(
			&serverState.plaintextBuffer());
	if(!parseSucceeded || !serverState.httpContext().gotAll())
	{
		std::cerr
			<< "server failed to parse HTTP request\n";
		return 17;
	}
	const auto parsedRequest = serverState.httpContext().request();
	if(parsedRequest.method != "GET" || parsedRequest.path != "/hello")
	{
		std::cerr
			<< "unexpected HTTP request: method="
			<< parsedRequest.method
			<< ", path="
			<< parsedRequest.path
			<< '\n';
		return 18;
	}
	//服务端生成并加密HTTP响应
	const std::string expectedResponse = 
		"HTTP/1.1 200 OK\r\n"
		"Context-Length: 12\r\n"
		"Connection: close\r\n"
		"\r\n"
		"hello muduo";
	std::string encryptedResponse;
	if(!serverState.encryptApplicationData(expectedResponse,
				encryptedResponse))
	{
		std::cerr
			<< "server response encryption failed: "
			<< serverState.lastError()
			<< '\n';
		return 19;
	}

	//9.服务端发送TLS close_notify
	std::string shutdownOutput;
	if(!serverState.beginTlsShutdown(shutdownOutput))
	{
		std::cerr
			<< "server TLS shutdown failed: "
			<< serverState.lastError()
			<< '\n';
		return 20;
	}

	encryptedResponse += shutdownOutput;
	if(!writeBio(SSL_get_rbio(client.get()), encryptedResponse, error))
	{
		std::cerr << error << '\n';
		return 21;
	}

	//客户端解密服务端响应，确认收到close_notify
	std::string receiveResponse;
	bool receiveCloseNotify = false;
	std::array<char, 4096> plaintext{};
	for(int round = 0; round < 16; ++round)
	{
		const int bytesRead = SSL_read(client.get(),
				plaintext.data(),
				plaintext.size());
		if(bytesRead > 0)
		{
			receiveResponse.append(plaintext.data(),
					static_cast<std::size_t>(bytesRead));
			continue;
		}
		const int sslError = SSL_get_error(client.get(), bytesRead);
		if(sslError == SSL_ERROR_ZERO_RETURN)
		{
			receiveCloseNotify = true;
			break;
		}
		if(sslError == SSL_ERROR_WANT_READ || sslError == SSL_ERROR_WANT_WRITE)
		{
			break;
		}
		std::cerr 
			<< "client SSL_read failed, SSL error: "
			<< sslError
			<< '\n';
		return 22;
	}

	if(receiveResponse != expectedResponse)
	{
		std::cerr
			<< "HTTP response mismatch\n"
			<< "expected:\n"
			<< expectedResponse
			<< "\nactual:\n"
			<< receiveResponse
			<< '\n';
		return 23;
	}
	if(!receiveCloseNotify)
	{
		std::cerr
			<< "client did not receive TLS close_notify\n";
		return 24;
	}
	std::cout 
		<< "TLS round-trip test passed\n"
		<< "method= " 
		<< parsedRequest.method
		<< '\n'
		<< "path: "
		<< parsedRequest.path
		<< '\n'
		<< "response bytes: "
		<< receiveResponse.size()
		<< '\n';
	return 0;
}
							

