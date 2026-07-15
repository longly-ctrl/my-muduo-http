#include "http/HttpRequestParser.h"

#include <sstream>

namespace myhttp
{

	bool parseRequestLine(const std::string& line, HttpRequest& request)
	{
		std::istringstream input(line);

		std::string method;
		std::string path;
		std::string version;

		if(!(input >> method >> path >> version))
		{
			return false;
		}

		std::string extra;
		if(input >> extra)
		{
			return false;
		}

		if(path.empty() || path.front() != '/')
		{
			return false;
		}

		if(version != "HTTP/1.1")
		{
			return false;
		}

		request.method = method;
		request.path = path;
		request.version = version;

		return true;
	}
}
