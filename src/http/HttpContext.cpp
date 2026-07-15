#include "http/HttpContext.h"
#include "http/HttpRequestParser.h"

#include <muduo/net/Buffer.h>

#include <string>

namespace myhttp
{
	bool HttpContext::parseRequest(muduo::net::Buffer* buffer)
	{
		bool ok = true;

		while(ok)
		{
			if(state_ == ParseState::kRequestLine)
			{
				const char* crlf = buffer->findCRLF();
				if(crlf == nullptr)
				{
					break;
				}

				std::string line(buffer->peek(), crlf);
				ok = parseRequestLine(line, request_);

				if(ok)
				{
					buffer->retrieveUntil(crlf + 2);
					state_ = ParseState::kHeaders;
				}
			}
			else if(state_ == ParseState::kHeaders)
			{
				const char* crlf = buffer->findCRLF();
				if(crlf == nullptr)
				{
					break;
				}
				if(crlf == buffer->peek())
				{
					buffer->retrieveUntil(crlf + 2);
					state_ = ParseState::kGotAll;
					break;
				}

				buffer->retrieveUntil(crlf + 2);
			}
			else
			{
				break;
			}
		}

		return ok;
	}

	void HttpContext::reset()
	{
		state_ = ParseState::kRequestLine;
		request_ = HttpRequest{};
	}
}
