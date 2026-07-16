#ifndef MY_MUDUO_HTTP_ROUTER_H
#define MY_MUDUO_HTTP_ROUTER_H

#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "HttpRequest.h"
#include "HttpResponse.h"

namespace myhttp
{
	class Router
	{
	public:
		using Handler = std::function<void(const HttpRequest&, HttpResponse&)>;

		enum class DispatchResult {
			kHandled,
			kNotFound,
			kMethodNotAllowed
		};

		void addRoute(const std::string& method,
				const std::string& path,
				Handler handler);

		void addDynamicRoute(const std::string& method,
				const std::string& pattern,
				Handler handler);


		DispatchResult dispatch(const HttpRequest& request,
				HttpResponse& response,
				std::string& allow) const;

	private:
		static std::string makeRouteKey(const std::string& method,
						const std::string& path);
		struct DynamicRoute
		{
			std::string method;
			std::string pattern;
			Handler handler;
		};

		static bool matchDynamicPath(
				const std::string& pattern,
				const std::string& path,
				std::unordered_map<std::string, std::string>& params);

		static std::vector<std::string> splitPath(const std::string& path);
		std::unordered_map<std::string, Handler> routes_;
		std::vector<DynamicRoute> dynamicRoutes_;
	};
}
#endif
