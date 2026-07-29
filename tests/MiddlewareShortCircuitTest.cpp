#include "http/Middleware.h"

#include <iostream>
#include <string>

int main()
{
	myhttp::MiddlewareChain middlewareChain;

	int authenticationMiddlewareCalls = 0;
	int nextMiddlewareCalls = 0;
	int endpointCalls = 0;

	middlewareChain.use([&authenticationMiddlewareCalls](
				const myhttp::HttpRequest&,
				myhttp::HttpResponse& response,
				const myhttp::MiddlewareChain::Next&)
			{
				++authenticationMiddlewareCalls;
				response.setStatus(401, "Unauthorized");
				response.setBody("authentication required\n");
				});
	middlewareChain.use([&nextMiddlewareCalls](
				const myhttp::HttpRequest&,
				myhttp::HttpResponse&,
				const myhttp::MiddlewareChain::Next& next)
			{
				++nextMiddlewareCalls;
				next();
				});
	myhttp::HttpRequest request;
	request.method = "GET";
	request.path = "/protected";
	myhttp::HttpResponse response;
	middlewareChain.run(request, response,
			[&endpointCalls](const myhttp::HttpRequest&,
				myhttp::HttpResponse&)
			{
				++endpointCalls;
				});
	if(authenticationMiddlewareCalls != 1)
	{
		std::cerr << "authentication middleware expected 1 call, got "
			<< authenticationMiddlewareCalls << '\n';
		return 1;
	}

	if(nextMiddlewareCalls != 0)
	{
		std::cerr << "next middleware expected 0 calls, got "
			<< nextMiddlewareCalls << '\n';
		return 1;
	}

	if(endpointCalls != 0)
	{
		std::cerr << "endpoint expected 0 calls, got "
			<< endpointCalls << '\n';
		return 1;
	}
	if(response.statusCode() != 401)
	{
		std::cerr << "expected status 401, got "
			<< response.statusCode() << '\n';
		return 1;
	}

	const std::string message = response.serialize();

	if(message.find("authentication required\n") == std::string::npos)
	{
		std::cerr << "authentication response body is missing\n";
		return 1;
	}

	std::cout << "middleware short circuit test passed\n";
	return 0;
}
