#pragma once

#include <optional>
#include <string>

namespace myhttp
{
	class PasswordHasher
	{
	public:
		PasswordHasher();

		bool isReady() const;

		std::optional<std::string> hashPassword(const std::string& password);

		bool verifyPassword(const std::string& password, const std::string& encodeHash);

		const std::string& lastError() const;

	private:
		bool ready_ = false;
		std::string lastError_;
	};
}
