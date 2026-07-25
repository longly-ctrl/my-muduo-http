#include "http/HttpContext.h"
#include "http/HttpRequestParser.h"

#include <muduo/net/Buffer.h>

#include <exception>
#include <limits>
#include <string>
#include <cctype>

namespace myhttp
{
	namespace
	{
		std::string toLowerAscii(std::string text)
		{
			for(char& ch : text)
			{
				ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
			}
			return text;
		}
	}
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
					const auto contentLengthIt = request_.headers.find("content-length");

					if(contentLengthIt == request_.headers.end())
					{
						state_ = ParseState::kGotAll;
						break;
					}
					try
					{
						std::size_t parsed = 0;
						const unsigned long long contentLength = 
							std::stoull(contentLengthIt->second, &parsed);
						if(parsed != contentLengthIt->second.size() ||
								contentLength > std::numeric_limits<std::size_t>::max())
						{
							return false;
						}
						bodyBytesExpected_ = static_cast<std::size_t>(contentLength);
					}
					catch(const std::exception&)
					{
						return false;
					}
					if(bodyBytesExpected_ == 0)
					{
						state_ = ParseState::kGotAll;
						break;
					}
					state_ = ParseState::kBody;
					continue;
				}

				std::string line(buffer->peek(), crlf);

				const std::size_t colon = line.find(':');

				if(colon == std::string::npos || colon == 0)
				{
					return false;
				}

				const std::string key = toLowerAscii(line.substr(0, colon));

				std::size_t valueStart = colon + 1;
				if(valueStart < line.size() && line[valueStart] == ' ')
				{
					++valueStart;
				}

				request_.headers[key] = line.substr(valueStart);

				buffer->retrieveUntil(crlf + 2);
			}
			else if(state_ == ParseState::kBody)
			{
				if(buffer->readableBytes() < bodyBytesExpected_)
				{
					break;
				}
				request_.body.assign(buffer->peek(), bodyBytesExpected_);
				buffer->retrieve(bodyBytesExpected_);
				state_ = ParseState::kGotAll;
				break;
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
