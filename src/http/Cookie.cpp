#include "http/Cookie.h"

#include <cctype>

namespace myhttp
{
	namespace
	{
		std::string trim(const std::string& value)
		{
			std::size_t begin = 0;
			std::size_t end = value.size();

			while(begin < end && std::isspace(static_cast<unsigned char>(value[begin])))
			{
				++begin;
			}

			while(end > begin && std::isspace(static_cast<unsigned char>(value[end - 1])))
			{
				--end;
			}

			return value.substr(begin, end - begin);
		}
	}

	std::optional<std::string> findCookieValue(const std::string& cookieHeader, const std::string& key)
	{
		std::size_t begin = 0;
		while(begin < cookieHeader.size())
		{
			std::size_t end = cookieHeader.find(';', begin);

			if(end == std::string::npos)
			{
				end = cookieHeader.size();
			}

			const std::string item = trim(cookieHeader.substr(begin, end - begin));

			const std::size_t equal = item.find('=');

			if(equal != std::string::npos)
			{
				const std::string name = trim(item.substr(0, equal));

				if(name == key)
				{
					return trim(item.substr(equal + 1));
				}
			}

			begin = end + 1;

		}

		return std::nullopt;
	}
}
