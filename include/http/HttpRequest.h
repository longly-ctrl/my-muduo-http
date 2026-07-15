#ifndef MY_MUDUO_HTTP_HTTP_REQUEST_H
#define MY_MUDUO_HTTP_HTTP_REQUEST_H

#include <string>

namespace myhttp
{
struct HttpRequest
{
	std::string method;
	std::string path;
	std::string version;
};
}

#endif
