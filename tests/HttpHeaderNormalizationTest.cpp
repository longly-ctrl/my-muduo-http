#include "http/HttpContext.h"

#include <muduo/net/Buffer.h>

#include <iostream>
#include <string>

int main()
{
	const std::string rawRequest = 
		"GET /hello HTTP/1.1\r\n"
		"hOsT: Example.COM:8081\r\n"
		"CONTENT-TYPE: text/plain\r\n"
		"Cookie: session_id=test-session\r\n"
		"\r\n";

	muduo::net::Buffer networkBuffer;
	networkBuffer.append(rawRequest.data(), rawRequest.size());
	myhttp::HttpContext context;
	if(!context.parseRequest(&networkBuffer))
	{
		std::cerr << "failed to parse HTTP request\n";
		return 1;
	}
	if(!context.gotAll())
	{
		std::cerr << "HTTP request is unexpectedly incomplete\n";
		return 2;
	}

	const auto& headers = context.request().headers;
	const auto hostIt = headers.find("host");
	if(hostIt == headers.end())
	{
		std::cerr
			<< "normalized host headers war not found\n";
		return 3;
	}

	if(hostIt->second != "Example.COM:8081")
	{
		std::cerr
			<< "unexpected host value: "
			<< hostIt->second
			<< '\n';
		return 4;
	}
	if(headers.find("hOsT") != headers.end())
	{
		std::cerr
			<< "mixed-case host key was stored directly\n";
		return 5;
	}

	const auto contentTypeIt = headers.find("content-type");
	if(contentTypeIt == headers.end() || contentTypeIt->second != "text/plain")
	{
		std::cerr << "content-type normalization failed\n";
		return 6;
	}

	const auto cookieIt = headers.find("cookie");
	if(cookieIt == headers.end() || cookieIt->second != "session_id=test-session")
	{
		std::cerr << "cookie normalization failed\n";
		return 7;
	}

	const std::string missingHostRequest = 
		"GET /hello HTTP/1.1\r\n"
		"Connection: close\r\n"
		"\r\n";

	muduo::net::Buffer missingHostBuffer;
	missingHostBuffer.append(missingHostRequest.data(),
			missingHostRequest.size());
	myhttp::HttpContext missingHostContext;
	if(missingHostContext.parseRequest(&missingHostBuffer))
	{
		std::cerr
			<< "HTTP/1.1 request without Host "
			<< "wass unexpectedly accepted\n";
		return 8;
	}

	const std::string duplicateHostRequest = 
		"GET /hello HTTP/1.1\r\n"
		"Host: first.example\r\n"
		"hOsT: second.example\r\n"
		"Connection: close\r\n"
		"\r\n";
	muduo::net::Buffer duplicateHostBuffer;
	duplicateHostBuffer.append(duplicateHostRequest.data(),
			duplicateHostRequest.size());
	myhttp::HttpContext duplicateHostContext;
	if(duplicateHostContext.parseRequest(&duplicateHostBuffer))
	{
		std::cerr
			<< "HTTP request with duplicate Host "
			<< "was unexpectedly accepted\n";
		return 9;
	}

	const std::string duplicateContentLengthRequest = 
		"POST /echo HTTP/1.1\r\n"
		"Host: localhost\r\n"
		"Content-Length: 4\r\n"
		"content-length: 7\r\n"
		"Connection: close\r\n"
		"\r\n"
		"abcdefg";
	muduo::net::Buffer duplicateContentLengthBuffer;
	duplicateContentLengthBuffer.append(
			duplicateContentLengthRequest.data(),
			duplicateContentLengthRequest.size());
	myhttp::HttpContext duplicateContentLengthContext;
	if(duplicateContentLengthContext.parseRequest(
				&duplicateContentLengthBuffer))
	{
		std::cerr
			<< "HTTP request with duplicate Content-Length "
			<< "was unexpectedly accepted\n";
		return 10;
	}

	const std::string transferEncodingRequest =
		"POST /echo HTTP/1.1\r\n"
		"Host: localhost\r\n"
		"Transfer-Encoding: chunked\r\n"
		"Content-Length: 4\r\n"
		"Connection: close\r\n"
		"\r\n"
		"4\r\n"
		"test\r\n"
		"0\r\n"
		"\r\n";
	muduo::net::Buffer transferEncodingBuffer;
	transferEncodingBuffer.append(
			transferEncodingRequest.data(),
			transferEncodingRequest.size());
	myhttp::HttpContext transferEncodingContext;
	if(transferEncodingContext.parseRequest(
				&transferEncodingBuffer))
	{
		std::cerr
			<< "HTTP request with Transfer-Encoding "
			<< "was unexpectedly accepted\n";
		return 11;
	}

	const std::string paddedContentLengthRequest =
		"POST /echo HTTP/1.1\r\n"
		"Host:\t localhost \t\r\n"
		"Content-Length:\t 4 \t\r\n"
		"Connection: close\r\n"
		"\r\n"
		"test";
	muduo::net::Buffer paddedContentLengthBuffer;
	paddedContentLengthBuffer.append(
			paddedContentLengthRequest.data(),
			paddedContentLengthRequest.size());
	myhttp::HttpContext paddedContentLengthContext;
	if(!paddedContentLengthContext.parseRequest(
				&paddedContentLengthBuffer))
	{
		std::cerr
			<< "request with legal header OWS "
			<< "was rejected\n";
		return 12;
	}

	if(!paddedContentLengthContext.gotAll())
	{
		std::cerr
			<< "request with padded Content-Length "
			<< "was not completed\n";
		return 13;
	}
	const auto& paddedRequest = paddedContentLengthContext.request();
	const auto paddedHostIt = paddedRequest.headers.find("host");
	if(paddedHostIt == paddedRequest.headers.end() || paddedHostIt->second != "localhost")
	{
		std::cerr
			<< "Host OWS trimming failed\n";
		return 14;
	}
	const auto paddedLengthIt = paddedRequest.headers.find("content-length");
	if(paddedLengthIt == paddedRequest.headers.end() || paddedLengthIt->second != "4")
	{
		std::cerr
			<< "Content-Length OWS trimming failed\n";
		return 15;
	}
	if(paddedRequest.body != "test")
	{
		std::cerr
			<< "unexpected request body: "
			<< paddedRequest.body
			<< '\n';
		return 16;
	}

	const std::string whitespaceBeforeColonRequest =
		"POST /echo HTTP/1.1\r\n"
		"Host: localhost\r\n"
		"Content-Length : 4\r\n"
		"Connection: close\r\n"
		"\r\n"
		"test";
	muduo::net::Buffer whitespaceBeforeColonBuffer;
	whitespaceBeforeColonBuffer.append(
			whitespaceBeforeColonRequest.data(),
			whitespaceBeforeColonRequest.size());
	myhttp::HttpContext whitespaceBeforeColonContext;
	if(whitespaceBeforeColonContext.parseRequest(
				&whitespaceBeforeColonBuffer))
	{
		std::cerr
			<< "header with whitespace before colon "
			<< "was unexpectedly accepted\n";
		return 17;
	}

	const std::string invalidHeaderNameRequest =
		"POST /echo HTTP/1.1\r\n"
		"Host: localhost\r\n"
		"Content-Length@: 4\r\n"
		"Connection: close\r\n"
		"\r\n"
		"test";
	muduo::net::Buffer invalidHeaderNameBuffer;
	invalidHeaderNameBuffer.append(
			invalidHeaderNameRequest.data(),
			invalidHeaderNameRequest.size());
	myhttp::HttpContext invalidHeaderNameContext;
	if(invalidHeaderNameContext.parseRequest(
				&invalidHeaderNameBuffer))
	{
		std::cerr
			<< "invalid HTTP header name "
			<< "was unexpectedly accepted\n";
		return 18;
	}

	const std::string validCustomHeaderRequest =
		"POST /echo HTTP/1.1\r\n"
		"Host: localhost\r\n"
		"X_Custom.Header-123: accepted\r\n"
		"Connection: close\r\n"
		"\r\n";
	muduo::net::Buffer validCustomHeaderBuffer;
	validCustomHeaderBuffer.append(
			validCustomHeaderRequest.data(),
			validCustomHeaderRequest.size());
	myhttp::HttpContext validCustomHeaderContext;
	if(!validCustomHeaderContext.parseRequest(
				&validCustomHeaderBuffer))
	{
		std::cerr
			<< "valid HTTP token header name "
			<< "was unexpectedly rejected\n";
		return 19;
	}
	const auto customHeaderIt = validCustomHeaderContext.request().headers.find("x_custom.header-123");
	if(customHeaderIt == validCustomHeaderContext.request().headers.end()
			|| customHeaderIt->second != "accepted")
	{
		std::cerr << "valid custom header was not stored correctly\n";
		return 20;
	}

	std::string nulHeaderValueRequest =
		"GET /hello HTTP/1.1\r\n"
		"Host: localhost\r\n"
		"x-Test: safe";
	//不能依赖普通C字符串拼接插入'\0',std::strcat()会忽略'\0'，而直接写入'\0'会被判定为字符串结束
	//push_back()会把NUL真正加入std::string，字符串长度加一
	nulHeaderValueRequest.push_back('\0');
	nulHeaderValueRequest +=
		"hidden\r\n"
		"Connection: close\r\n"
		"\r\n";
	muduo::net::Buffer nulHeaderValueBuffer;
	nulHeaderValueBuffer.append(
			nulHeaderValueRequest.data(),
			nulHeaderValueRequest.size());
	myhttp::HttpContext nulHeaderValueContext;
	if(nulHeaderValueContext.parseRequest(
				&nulHeaderValueBuffer))
	{
		std::cerr
			<< "header value containing NUL should be rejected\n";
		return 21;
	}

	const std::string tabHeaderValueRequest =
		"GET /hello HTTP/1.1\r\n"
		"Host: localhost\r\n"
		"X-Trace: alpha\tdata\r\n"
		"Connection: close\r\n"
		"\r\n";
	muduo::net::Buffer tabHeaderValueBuffer;
	tabHeaderValueBuffer.append(tabHeaderValueRequest);
	myhttp::HttpContext tabHeaderValueContext;
	if(!tabHeaderValueContext.parseRequest(&tabHeaderValueBuffer)
			|| !tabHeaderValueContext.gotAll())
	{
		std::cerr
			<< "header value containing HTAB should be accepted\n";
		return 22;
	}
	const auto tabHeader = tabHeaderValueContext.request().headers.find("x-trace");
	if(tabHeader == tabHeaderValueContext.request().headers.end()
			|| tabHeader->second != "alpha\tdata")
	{
		std::cerr
			<< "HTAB inside header value was not parserved\n";
		return 23;
	}

	const std::string oversizedBodyRequest =
		"POST /echo HTTP/1.1\r\n"
		"Host: localhost\r\n"
		"Content-Length: 104877\r\n"
		"Connection: close\r\n"
		"\r\n";
	muduo::net::Buffer oversizedBodyBuffer;
	oversizedBodyBuffer.append(oversizedBodyRequest);
	myhttp::HttpContext oversizedBodyContext;
	if(oversizedBodyContext.parseRequest(
				&oversizedBodyBuffer))
	{
		std::cerr
			<< "oversized request body was unexpectedly accepted\n";
		return 24;
	}

	const std::string maximumBodyRequest =
		"POST /echo HTTP/1.1\r\n"
		"Host: localhost\r\n"
		"Content-Length: 104876\r\n"
		"Connection: close\r\n"
		"\r\n";
	muduo::net::Buffer maximumBodyBuffer;
	maximumBodyBuffer.append(maximumBodyRequest);
	myhttp::HttpContext maximumBodyContext;
	if(maximumBodyContext.parseRequest(
				&maximumBodyBuffer))
	{
		std::cerr
			<< "maximum allowed request body was rejected\n";
		return 25;
	}

	if(maximumBodyContext.gotAll())
	{
		std::cerr
			<< "request without its declared body was marked complete\n";
		return 26;
	}
	std::cout 
		<< "http_header_normalization_test passed\n";
	return 0;
}



