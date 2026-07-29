#ifndef MY_MUDUO_HTTP_HTTP_RESPONSE_H
#define MY_MUDUO_HTTP_HTTP_RESPONSE_H

#include <string>
#include <map>

namespace myhttp
{

class HttpResponse
{
public:
	void setStatus(int statusCode, const std::string& statusMessage);
	void setContentType(const std::string& contentType);
	void setBody(const std::string& body);
	void addHeader(const std::string& key, const std::string& value);

	int statusCode() const;

	std::string serialize() const;

private:
	int statusCode_ = 200;
	std::string statusMessage_ = "OK";
	std::string contentType_ = "text/plain; charset=utf-8";
	std::string body_;
	std::map<std::string, std::string>headers_;
};
}
#endif
