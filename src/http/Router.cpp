#include "http/Router.h"

namespace myhttp
{
	void Router::addRoute(const std::string& method,
			const std::string& path,
			Handler handler)
	{
		routes_[makeRouteKey(method, path)] = handler;
	}

	void Router::addDynamicRoute(const std::string& method,
			const std::string& pattern,
			Handler handler)
	{
		dynamicRoutes_.push_back({method, pattern, handler});

	}
	Router::DispatchResult Router::dispatch(const HttpRequest& request,
			HttpResponse& response,
			std::string& allow) const
	{
		allow.clear();

		const auto it = routes_.find(
				makeRouteKey(request.method, request.path));

		if(it != routes_.end())
		{
			it->second(request, response);
			return DispatchResult::kHandled;

		}

		for(const auto& route : dynamicRoutes_)
		{
			std::unordered_map<std::string, std::string> params;
			if(!matchDynamicPath(route.pattern, request.path, params))
			{
				continue;
			}
			if(route.method != request.method)
			{
				continue;
			}

			HttpRequest matchedRequest = request;
			matchedRequest.params = params;
			route.handler(matchedRequest, response);
			return Router::DispatchResult::kHandled;
		}

		for(const auto& item : routes_)
		{
			const std::string& routeKey = item.first;
			const std::size_t separator = routeKey.find('\n');
			if(separator == std::string::npos)
			{
				continue;
			}

			const std::string routePath = routeKey.substr(separator + 1);
			if(routePath == request.path)
			{
				if(!allow.empty())
				{
					allow += ", ";
				}

				allow += routeKey.substr(0, separator);
			}
		}

		for(const auto& route : dynamicRoutes_)
		{
			std::unordered_map<std::string, std::string> params;
			if(!matchDynamicPath(route.pattern, request.path, params))
			{
				continue;
			}

			if(!allow.empty())
			{
				allow += ", ";
			}

			allow += route.method;
		}
		if(!allow.empty())
		{
			return DispatchResult::kMethodNotAllowed;
		}

		return DispatchResult::kNotFound;
	}

	std::vector<std::string> Router::splitPath(const std::string& path)
	{
		std::vector<std::string> segments;
		std::size_t begin = 0;

		while(begin < path.size())
		{
			std::size_t slash = path.find('/', begin);

			if(slash == std::string::npos)
			{
				slash = path.size();
			}
			if(slash > begin)
			{
				segments.push_back(path.substr(begin, (slash - begin)));
			}

			begin = slash + 1;
		}

		return segments;
	}

	bool Router::matchDynamicPath(const std::string& pattern,
			const std::string& path,
			std::unordered_map<std::string, std::string>& params)
	{
		params.clear();

		const auto patternSegments = splitPath(pattern);
		const auto pathSegments = splitPath(path);

		if(patternSegments.size() != pathSegments.size())
		{
			return false;
		}
		for(std::size_t i = 0; i < patternSegments.size(); ++i)
		{
			const std::string& patternSegment = patternSegments[i];
			const std::string& pathSegment = pathSegments[i];

			if(!patternSegment.empty() && patternSegment.front() == ':')
			{
				const std::string name = patternSegment.substr(1);
				if(name.empty())
				{
					return false;
				}

				params[name] = pathSegment;
				continue;
			}

			if(patternSegment != pathSegment)
			{
				return false;
			}
		}
		return true;
	}
	std::string Router::makeRouteKey(const std::string& method,
					const std::string& path)
	{
		return method + '\n' + path;
	}

}
