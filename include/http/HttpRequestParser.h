#ifndef MY_MUDUO_HTTP_HTTP_REQUEST_PARSER_H
#define MY_MUDUO_HTTP_HTTP_REQUEST_PARSER_H

#include <string>
#include "HttpRequest.h"

namespace myhttp
{
	bool parseRequestLine(const std::string& line, HttpRequest& request);
}

#endif
