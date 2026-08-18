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
		constexpr std::size_t kMaxRequestBodyBytes = 1024 * 1024;
		std::string toLowerAscii(std::string text)
		{
			for(char& ch : text)
			{
				ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
			}
			return text;
		}

		std::string trimOptionalWhitespace(const std::string& text)
		{
			//begin指向第一个非OWS字符
			std::size_t begin = 0;
			while(begin < text.size() && (text[begin] == ' ' || text[begin] == '\t'))
			{
				++begin;
			}
			std::size_t end = text.size();
			while(end > begin && (text[end - 1] == ' ' || text[end - 1] == '\t'))
			{
				--end;
			}
			return text.substr(begin, end - begin);
		}
		
		bool isTokenCharacter(char ch)
		{
			const bool isAsciiLetter = (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z');
			const bool isAsciiDigit = ch >= '0' && ch <= '9';
			if(isAsciiLetter || isAsciiDigit)
			{
				return true;
			}
			switch(ch)
			{
				case '!':
				case '#':
				case '$':
				case '%':
				case '&':
				case '\'':
				case '*':
				case '+':
				case '-':
				case '.':
				case '^':
				case '_':
				case '`':
				case '|':
				case '~':
					return true;
				
				default: 
					return false;
			}
		}

		bool isValidHeaderName(const std::string& name)
		{
			//token至少必须包含一个字符
			if(name.empty())
			{
				return false;
			}
			//有一个不属于tchar,请求头非法
			for(const char ch : name)
			{
				if(!isTokenCharacter(ch))
				{
					return false;
				}
			}
			return true;
		}

		bool isValidHeaderValue(const std::string& value)
		{
			//std::string 可以保存'\0'，所以不能把value当成普通C字符串检查
			for(const char ch : value)
			{
				//char是有符号，转为unsigned char,避免0x80以上字节被解释为负数
				const unsigned char byte = static_cast<unsigned char>(ch);
				//SP:空格，十六进制为0x20
				//HTAB:水平制表符'\t',0x09
				if(byte == 0x20 || byte == 0x09)
				{
					continue;
				}
				//0x21到0x7E是可见ASCII字符如字母、数字、斜杠、分号、等号等
				if(byte >= 0x21 && byte <= 0x7E)
				{
					continue;
				}
				//0x80到0xFF属于obs-text(HTTP为了兼容历史实现而保留的高位字节范围
				//不立即判定请求非法，而是暂时原样保存
				if(byte >= 0x80)
				{
					continue;
				}
				//0x00: NUL
				//0x01-0x08: 控制字符
				//0x0A-0x1F: 包含换行等控制字符
				//0x7F: DEL
				return false;
			}
			//HTTP请求头允许空字段，X-Empty:
			return true;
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
					const auto hostIt = request_.headers.find("host");
					if(hostIt == request_.headers.end())
					{
						return false;
					}

					//未实现Transfer-Encoding: chunked解码
					const auto transferEncodingIt = request_.headers.find("transfer-encoding");
					if(transferEncodingIt != request_.headers.end())
					{
						return false;
					}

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
						if(contentLength > static_cast<unsigned long long>(
									kMaxRequestBodyBytes))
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

				const std::string rawKey = line.substr(0, colon);
				if(!isValidHeaderName(rawKey))
				{
					return false;
				}
				const std::string key = toLowerAscii(rawKey);

				const bool mustBeUnique = key == "host" || key == "content-length";

				if(mustBeUnique && request_.headers.find(key) != request_.headers.end())
				{
					return false;
				}

				const std::string rawValue = line.substr(colon + 1);
				const std::string normalizedValue = trimOptionalWhitespace(rawValue);
				if(!isValidHeaderValue(rawValue))
				{
					return false;
				}
				request_.headers[key] = normalizedValue;
				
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
		bodyBytesExpected_ = 0;
	}
}
