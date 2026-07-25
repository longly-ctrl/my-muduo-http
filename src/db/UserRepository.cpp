#include "db/UserRepository.h"
#include "db/MySqlConnection.h"

#include <mysql.h>

#include <array>
#include <memory>

namespace
{
	struct StatementDeleter
	{
		void operator()(MYSQL_STMT* statement) const
		{
			if(statement != nullptr)
			{
				mysql_stmt_close(statement);
			}
		}
	};
	using StatementPtr = std::unique_ptr<MYSQL_STMT, StatementDeleter>;
}

namespace myhttp
{
	UserRepository::UserRepository(MySqlConnection& connection)
		:connection_(connection)
	{}

	UserRepository::FindResult UserRepository::findByUserName(
			const std::string& username, UserRecord& user)
	{
		lastError_.clear();
		user = UserRecord{};

		MYSQL* connection = connection_.nativeHandle();
		if(connection == nullptr)
		{
			lastError_ = "database is not connected";
			return FindResult::kError;
		}
		StatementPtr statement(mysql_stmt_init(connection));
		if(!statement)
		{
			lastError_ = "mysql_stmt_init failed: ";
			lastError_ += mysql_error(connection);
			return FindResult::kError;
		}
		constexpr char sql[] = 
			"SELECT id, username, password_hash "
			"From users "
			"WHERE username = ? "
			"LIMIT 1";
		if(mysql_stmt_prepare(statement.get(), sql,
					sizeof(sql) - 1) != 0)
		{
			lastError_ = mysql_stmt_error(statement.get());
			return FindResult::kError;
		}
		unsigned long usernameLength = 
			static_cast<unsigned long>(username.size());

		MYSQL_BIND parameter{};
		parameter.buffer_type = MYSQL_TYPE_STRING;
		parameter.buffer = const_cast<char*>(username.data());
		parameter.buffer_length = usernameLength;
		parameter.length = &usernameLength;

		if(mysql_stmt_bind_param(statement.get(), &parameter) != 0)
		{
			lastError_ = mysql_stmt_error(statement.get());
			return FindResult::kError;
		}
		if(mysql_stmt_execute(statement.get()) != 0)
		{
			lastError_ = mysql_stmt_error(statement.get());
			return FindResult::kError;
		}

		unsigned long long databaseId = 0;
		std::array<char, 257> usernameBuffer{};
		std::array<char, 1021> passwordHashBuffer{};

		unsigned long resultLengths[3]{};
		bool resultIsNull[3]{};
		bool resultErrors[3]{};

		MYSQL_BIND results[3]{};

		results[0].buffer_type = MYSQL_TYPE_LONGLONG;
		results[0].buffer = &databaseId;
		results[0].is_unsigned = true;
		results[0].is_null = &resultIsNull[0];
		results[0].error = &resultErrors[0];

		results[1].buffer_type = MYSQL_TYPE_STRING;
		results[1].buffer = usernameBuffer.data();
		results[1].buffer_length = static_cast<unsigned long>(usernameBuffer.size());
		results[1].length = &resultLengths[1];
		results[1].is_null = &resultIsNull[1];
		results[1].error = &resultErrors[1];

		results[2].buffer_type = MYSQL_TYPE_STRING;
		results[2].buffer = passwordHashBuffer.data();
		results[2].buffer_length = static_cast<unsigned char>(passwordHashBuffer.size());
		results[2].length = &resultLengths[2];
		results[2].is_null = &resultIsNull[2];
		results[2].error = &resultErrors[2];

		if(mysql_stmt_bind_result(statement.get(), results) != 0)
		{
			lastError_ = mysql_stmt_error(statement.get());
			return FindResult::kError;
		}
		const int fetchResult = mysql_stmt_fetch(statement.get());
		if(fetchResult == MYSQL_NO_DATA)
		{
			return FindResult::kNotFound;
		}

		if(fetchResult == MYSQL_DATA_TRUNCATED)
		{
			lastError_ = "database result was truncated";
			return FindResult::kError;
		}
		if(fetchResult != 0)
		{
			lastError_ = mysql_stmt_error(statement.get());
			return FindResult::kError;
		}
		user.id = static_cast<std::uint64_t>(databaseId);
		user.username.assign(usernameBuffer.data(), resultLengths[1]);
		user.passwordHash.assign(passwordHashBuffer.data(), resultLengths[2]);

		return FindResult::kFound;
	}

	const std::string& UserRepository::lastError() const
	{
		return lastError_;
	}
}
