#include "http/ExceptionHandlingMiddleware.h"

#include <iostream>
#include <stdexcept>
#include <string>

namespace
{
	bool isInternalServerError(const myhttp::HttpResponse& response)
	{
		const std::string message = response.serialize();

		return response.statusCode() == 500 &&
			message.find("HTTP/1.1 500 Internal Server Error") !=
			std::string::npos &&
			message.find("internal server error\n") != std::string::npos;
	}
}

int main()
{
	myhttp::MiddlewareChain middlewareChain;

	middlewareChain.use(myhttp::makeExceptionHandlingMiddleware());

	myhttp::HttpRequest request;
	request.method = "GET";
	request.path = "/test-error";

	myhttp::HttpResponse standardExceptionResponse;
	middlewareChain.run(request, standardExceptionResponse, 
			[](const myhttp::HttpRequest&, myhttp::HttpResponse&)
			{
				throw std::runtime_error("internal standard exception");
				});
	if(!isInternalServerError(standardExceptionResponse))
	{
		std::cerr << "standard exception test failed\n";
		return 1;
	}

	myhttp::HttpResponse unknownExceptionResponse;
	middlewareChain.run(request, unknownExceptionResponse,
			[](const myhttp::HttpRequest&, myhttp::HttpResponse&)
			{
				throw 42;
				});

	if(!isInternalServerError(unknownExceptionResponse))
	{
		std::cerr << "standard exception test failed\n";
		return 1;
	}

	std::cout << "exception middleware tests passed\n";
	return 0;
}
