#include "http/Middleware.h"

#include <iostream>

int main()
{
	myhttp::MiddlewareChain middlewareChain;

	int firstMiddlewareCalls = 0;
	int secondMiddlewareCalls = 0;
	int endpointCalls = 0;

	middlewareChain.use(
			[&firstMiddlewareCalls](
				const myhttp::HttpRequest&,
				myhttp::HttpResponse&,
				const myhttp::MiddlewareChain::Next& next)
			{
				++firstMiddlewareCalls;
				next();
				next();
				});

	middlewareChain.use(
			[&secondMiddlewareCalls](
				const myhttp::HttpRequest&,
				myhttp::HttpResponse&,
				const myhttp::MiddlewareChain::Next& next)
			{
				++secondMiddlewareCalls;
				next();
				});

	myhttp::HttpRequest request;
	request.method = "GET";
	request.path = "/next-guard-test";

	myhttp::HttpResponse response;

	middlewareChain.run(request, response,
			[&endpointCalls](const myhttp::HttpRequest&,
				myhttp::HttpResponse&)
			{
				++endpointCalls;
				});
	if(firstMiddlewareCalls != 1)
	{
		std::cerr << "first middleware expected 1 call, got "
			<< firstMiddlewareCalls
			<< '\n';
		return 1;
	}

	if(secondMiddlewareCalls != 1)
	{
		std::cerr << "second middleware expected 1 call, got "
			<< secondMiddlewareCalls
			<< '\n';
		return 1;
	}

	if(endpointCalls != 1)
	{
		std::cerr << "endpoint expected 1 call. got "
			<< endpointCalls << '\n';
		return 1;
	}

	std::cout << "middleware next guard test passed\n";
	return 0;
}
