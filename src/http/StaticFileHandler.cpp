#include "http/StaticFileHandler.h"

#include <fstream>
#include <sstream>

namespace myhttp
{
	StaticFileHandler::StaticFileHandler(const std::string& rootDirectory)
		:rootDirectory_(rootDirectory)
	{
	}

	void StaticFileHandler::handle(const HttpRequest& request,
			HttpResponse& response) const
	{
		const auto it = request.params.find("file");

		if(it == request.params.end())
		{
			response.setStatus(500, "Internal Server Error");
			response.setBody("missing staitc file name\n");
			return;
		}

		const std::string& filename = it->second;

		if(!isSafeFileName(filename))
		{
			response.setStatus(403, "Forbidden");
			response.setBody("forbidden\n");
			return;
		}

		std::ifstream input(
				rootDirectory_ + "/" + filename,
				std::ios::binary);

		if(!input)
		{
			response.setStatus(404, "Not Found");
			response.setBody("file not found\n");
			return;
		}

		std::ostringstream output;
		output << input.rdbuf();

		response.setContentType(contentTypeFor(filename));
		response.setBody(output.str());
	}

	bool StaticFileHandler::isSafeFileName(
			const std::string& name)
	{
		return !name.empty() &&
			name != "." &&
			name != ".." &&
			name.find('/') == std::string::npos &&
			name.find('\\') == std::string::npos;
	}

	std::string StaticFileHandler::contentTypeFor(
			const std::string& filename)
	{
		const std::size_t dot = filename.rfind('.');
		if(dot == std::string::npos)
		{
			return "application/octet-stream";
		}

		const std::string extension = filename.substr(dot);
		if(extension == ".html")
		{
			return "text/html; charset=utf-8";
		}
		if(extension == ".css")
		{
			return "text/css; charset=utf-8";
		}

		if(extension == ".js")
		{
			return "application/javascript; charset=utf-8";
		}
		if(extension == ".txt")
		{
			return "text/plain; charset=utf-8";
		}
		return "application/octet-stream";
	}
}
