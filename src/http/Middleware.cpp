#include "http/Middleware.h"

#include <utility>

namespace myhttp
{
	void MiddlewareChain::use(Middleware middleware)
	{
		if(middleware)
		{
			middlewares_.push_back(std::move(middleware));
		}
	}

	void MiddlewareChain::run(const HttpRequest& request, HttpResponse& response, const Endpoint& endpoint) const
	{
		runFrom(0, request, response, endpoint);
	}

	void MiddlewareChain::runFrom(std::size_t index, const HttpRequest& request,
			HttpResponse& response, const Endpoint& endpoint) const
	{
		if(index >= middlewares_.size())
		{
			endpoint(request, response);
			return;
		}

		const Middleware& middleware = middlewares_[index];

		bool nextCalled = false;

		const Next next = [this, index, &request, &response, &endpoint, &nextCalled]()
		{
			if(nextCalled)
			{
				return;
			}

			nextCalled = true;

			runFrom(index + 1, request, response, endpoint);
		};

		middleware(request, response, next);
	}
}
