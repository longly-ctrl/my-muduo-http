#include "http/ExceptionHandlingMiddleware.h"

#include <exception>
#include <iostream>

namespace myhttp
{
	MiddlewareChain::Middleware makeExceptionHandlingMiddleware()
	{
		return [](const HttpRequest& request, HttpResponse& response,
				const MiddlewareChain::Next& next)
		{
			try
			{
				next();
			}
			catch(const std::exception& error)
			{
				std::cerr << "[HTTP] unhandled exception while processing "
					<< request.method
					<< ' '
					<< request.path
					<< ": "
					<< error.what()
					<< '\n';

				response.setStatus(500, "Internal Server Error");
				response.setContentType("text/plain; charset=utf-8");
				response.setBody("internal server error\n");
			}
			catch(...)
			{
				std::cerr << "[HTTP] unknown exception while processing "
					<< request.method
					<< ' '
					<< request.path
					<< '\n';
				response.setStatus(500, "Internal Server Error");
				response.setContentType("text/plain; charset=utf-8");
				response.setBody("internal server error\n");
			}
		};
	}
}
