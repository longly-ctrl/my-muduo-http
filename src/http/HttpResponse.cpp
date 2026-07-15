#include "http/HttpResponse.h"

#include <string>

namespace myhttp
{
	void HttpResponse::setStatus(int statusCode,
			const std::string& statusMessage)
	{
		statusCode_ = statusCode;
		statusMessage_ = statusMessage;
	}

	void HttpResponse::setContentType(const std::string& contentType)
	{
		contentType_ = contentType;
	}

	void HttpResponse::setBody(const std::string& body)
	{
		body_ = body;
	}

	std::string HttpResponse::serialize() const
	{
		std::string message = "HTTP/1.1 ";
		message += std::to_string(statusCode_);
		message += " ";
		message += statusMessage_;
		message += "\r\n";

		message += "Content-Type: ";
		message += contentType_;
		message += "\r\n";

		message += "Content-Length: ";
		message += std::to_string(body_.size());
		message += "\r\n";

		message += "Connection: close\r\n";
		message += "\r\n";
		message += body_;

		return message;
	}
}
