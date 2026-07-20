#ifndef MY_MUDUO_HTTP_HTTP_CONTEXT_H
#define MY_MUDUO_HTTP_HTTP_CONTEXT_H

#include <cstddef>
#include "HttpRequest.h"

namespace muduo
{
namespace net
{
class Buffer;
}
}

namespace myhttp
{

class HttpContext
{
public:
	bool parseRequest(muduo::net::Buffer* buffer);

	bool gotAll() const
	{
		return state_ == ParseState::kGotAll;
	}

	const HttpRequest& request() const
	{
		return request_;
	}

	void reset();

private:
	enum class ParseState
	{
		kRequestLine,
		kHeaders,
		kBody,
		kGotAll
	};

	ParseState state_=ParseState::kRequestLine;
	HttpRequest request_;
	std::size_t bodyBytesExpected_ = 0;
};
}

#endif
