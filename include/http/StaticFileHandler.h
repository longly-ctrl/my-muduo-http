#ifndef MY_MUO_HTTP_STATIC_FILE_HANDLER_H
#define MY_MUO_HTTP_STATIC_FILE_HANDLER_H

#include <string>

#include "HttpRequest.h"
#include "HttpResponse.h"

namespace myhttp
{
	class StaticFileHandler
	{
	public:
		explicit StaticFileHandler(const std::string& rootDirectory);

		void handle(const HttpRequest& request,
				HttpResponse& response) const;

	private:
		static bool isSafeFileName(const std::string& name);

		static std::string contentTypeFor(
				const std::string& filename);
		std::string rootDirectory_;
	};
}
#endif
