#include "http/Router.h"

namespace myhttp
{
	void Router::addRoute(const std::string& method,
			const std::string& path,
			Handler handler)
	{
		routes_[makeRouteKey(method, path)] = handler;
	}

	bool Router::dispatch(const HttpRequest& request,
			HttpResponse& response) const
	{
		const auto it = routes_.find(
				makeRouteKey(request.method, request.path));

		if(it == routes_.end())
		{
			return false;
		}

		it->second(request, response);
		return true;
	}

	std::string Router::makeRouteKey(const std::string& method,
					const std::string& path)
	{
		return method + '\n' + path;
	}

}
