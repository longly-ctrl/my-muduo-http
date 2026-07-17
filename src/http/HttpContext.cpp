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

				std::string line(buffer->peek(), crlf);

				const std::size_t colon = line.find(':');

				if(colon == std::string::npos || colon == 0)
				{
					return false;
				}

				const std::string key = line.substr(0, colon);

				std::size_t valueStart = colon + 1;
				if(valueStart < line.size() && line[valueStart] == ' ')
				{
					++valueStart;
				}

				request_.headers[key] = line.substr(valueStart);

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
