#ifndef MY_MUDUO_HTTP_COOKIE_H
#define MY_MUDUO_HTTP_COOKIE_H

#include <optional>
#include <string>

namespace myhttp
{
	std::optional<std::string> findCookieValue(
			const std::string& cookieHeader,
			const std::string& key);
}

#endif
