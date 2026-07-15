#ifndef MY_MUDUO_HTTP_ROUTER_H
#define MY_MUDUO_HTTP_ROUTER_H

#include <functional>
#include <string>
#include <unordered_map>

#include "HttpRequest.h"
#include "HttpResponse.h"

namespace myhttp
{
	class Router
	{
	public:
		using Handler = std::function<void(const HttpRequest&, HttpResponse&)>;

		void addRoute(const std::string& method,
				const std::string& path,
				Handler handler);

		bool dispatch(const HttpRequest& request,
				HttpResponse& response) const;

	private:
		static std::string makeRouteKey(const std::string& method,
						const std::string& path);

		std::unordered_map<std::string, Handler> routes_;
	};
}
#endif
