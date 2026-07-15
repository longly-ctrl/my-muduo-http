#ifndef MY_MUDUO_HTTP_HTTP_RESPONSE_H
#define MY_MUDUO_HTTP_HTTP_RESPONSE_H

#include <string>

namespace myhttp
{

class HttpResponse
{
public:
	void setStatus(int statusCode, const std::string& statusMessage);
	void setContentType(const std::string& contentType);
	void setBody(const std::string& body);

	std::string serialize() const;

private:
	int statusCode_ = 200;
	std::string statusMessage_ = "OK";
	std::string contentType_ = "text/plain; charset=utf-8";
	std::string body_;
};
}
#endif
