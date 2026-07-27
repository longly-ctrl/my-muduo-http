#pragma once

#include "HttpRequest.h"
#include "HttpResponse.h"

#include <cstddef>
#include <functional>
#include <vector>

namespace myhttp
{
	class MiddlewareChain
	{
	public:
		using Next = std::function<void()>;

		using Middleware = std::function<void(const HttpRequest&, HttpResponse&, const Next&)>;

		using Endpoint = std::function<void(const HttpRequest&, HttpResponse&)>;

		void use(Middleware middleware);

		void run(const HttpRequest& request, HttpResponse& response, const Endpoint& endpoint) const;

	private:
		void runFrom(std::size_t index, const HttpRequest& request,
				HttpResponse& response, const Endpoint& endpoint) const;

		std::vector<Middleware> middlewares_;
	};
}
