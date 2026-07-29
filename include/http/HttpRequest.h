#ifndef MY_MUDUO_HTTP_HTTP_REQUEST_H
#define MY_MUDUO_HTTP_HTTP_REQUEST_H

#include <optional>
#include <string>
#include <unordered_map>


namespace myhttp
{
struct HttpRequest
{
	std::string method;
	std::string path;
	std::string version;
	std::string clientIp;

	std::optional<std::string> authenticatedUser;

	std::unordered_map<std::string, std::string> params;
	std::unordered_map<std::string, std::string> headers;
	std::string body;
};
}

#endif
