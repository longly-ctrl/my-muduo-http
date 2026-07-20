#include "http/Form.h"

namespace myhttp
{
	namespace
	{
		int hexValue(char ch)
		{
			if(ch >= '0' && ch <= '9')
			{
				return ch - '0';
			}
			if(ch >= 'a' && ch <= 'f')
			{
				return ch - 'a' + 10;
			}
			if(ch >= 'A' && ch <= 'F')
			{
				return ch - 'A' + 10;
			}
			return -1;
		}

		std::optional<std::string> urlDecode(const std::string& value)
		{
			std::string decoded;
			decoded.reserve(value.size());
			for(std::size_t i = 0; i < value.size(); ++i)
			{
				const char ch = value[i];
				if(ch == '+')
				{
					decoded.push_back(' ');
					continue;
				}
				if(ch != '%')
				{
					decoded.push_back(ch);
					continue;
				}
				if(i + 2 >= value.size())
				{
					return std::nullopt;
				}
				const int high = hexValue(value[i + 1]);
				const int low = hexValue(value[i + 2]);
				if(high < 0 || low < 0)
				{
					return std::nullopt;
				}
				decoded.push_back(static_cast<char>((high << 4) | low));

				i += 2;
			}
			return decoded;

		}
	}
	std::optional<FormFields> parseUrlEncodedForm(const std::string& body)
	{
		FormFields fields;
		if(body.empty())
		{
			return fields;
		}
		std::size_t begin = 0;
		while(begin < body.size())
		{
			const std::size_t end = body.find('&', begin);
			const std::size_t itemEnd = end == std::string::npos ? body.size() : end;

			if(itemEnd == begin)
			{
				return std::nullopt;
			}

			const std::string item = body.substr(begin, itemEnd - begin);
			const std::size_t equal = item.find('=');
			if(equal == std::string::npos)
			{
				return std::nullopt;
			}
			const auto key = urlDecode(item.substr(0, equal));
			const auto value = urlDecode(item.substr(equal + 1));
			if(!key || key->empty() || !value)
			{
				return std::nullopt;
			}
			if(fields.find(*key) != fields.end())
			{
				return std::nullopt;
			}
			fields.emplace(*key, *value);
			if(end == std::string::npos)
			{
				break;
			}
			begin = end + 1;
		}

		return fields;
	}
}
