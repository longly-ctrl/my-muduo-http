#ifndef MY_MUDUO_HTTP_FORM_H
#define MY_MUDUO_HTTP_FORM_H

#include <optional>
#include <string>
#include <unordered_map>

namespace myhttp
{
	using FormFields = std::unordered_map<std::string, std::string>;

	std::optional<FormFields> parseUrlEncodedForm(const std::string& body);
}
#endif
