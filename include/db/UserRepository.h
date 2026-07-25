#pragma once

#include <cstdint>
#include <string>

namespace myhttp
{
	class MySqlConnection;

	struct UserRecord
	{
		std::uint64_t id = 0;
		std::string username;
		std::string passwordHash;
	};
	
	class UserRepository
	{
	public:
		enum class FindResult
		{
			kFound,
			kNotFound,
			kError
		};

		explicit UserRepository(MySqlConnection& connection);
		UserRepository(const UserRepository&) = delete;
		UserRepository& operator=(const UserRepository&) = delete;

		FindResult findByUserName(const std::string& username, UserRecord& user);

		const std::string& lastError() const;

	private:
		MySqlConnection& connection_;
		std::string lastError_;
	};
}
