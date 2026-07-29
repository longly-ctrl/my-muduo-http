#include "http/RequestLoggingMiddleware.h"

#include <chrono>
#include <iostream>
#include <ctime>
#include <iomanip>

namespace myhttp
{
	MiddlewareChain::Middleware makeRequestLoggingMiddleware()
	{
		return [](const HttpRequest& request, HttpResponse& response, const MiddlewareChain::Next& next)
		{
			const auto requestTime = std::chrono::system_clock::now();
			const auto start = std::chrono::steady_clock::now();

			next();

			const auto end = std::chrono::steady_clock::now();

			const auto elapsed = std::chrono::duration_cast<
				std::chrono::microseconds>(end - start).count();

			const std::time_t requestTimeValue =
				std::chrono::system_clock::to_time_t(requestTime);

			std::tm localTime{};

			::localtime_r(&requestTimeValue, &localTime);

			std::cout << '['
				<< std::put_time(&localTime, "%Y-%m-%d %H:%M:%S")
				<< "] "
				<< "[HTTP] " 
				<< (request.clientIp.empty()
						? "-" 
						: request.clientIp)
				<< ' '
				<< request.method
				<< ' '
				<< request.path
				<< " -> "
				<< response.statusCode()
				<< " completed in "
				<< elapsed
				<< " us"
				<< std::endl;

		};
	}
}
