#include "db/MySqlConnection.h"
namespace myhttp
{
	MySqlConnection::MySqlConnection() = default;

	MySqlConnection::~MySqlConnection() 
	{
		if(connection_ != nullptr)
		{
			mysql_close(connection_);
			connection_ = nullptr;
		}
	}

	bool MySqlConnection::connect(const std::string& host,
			const std::string& user,
			const std::string& password,
			const std::string& database,
			unsigned int port)
	{
		if(connection_ != nullptr)
		{
			mysql_close(connection_);
			connection_ = nullptr;
		}
		lastError_.clear();
		MYSQL* initialized = mysql_init(nullptr);
		if(initialized == nullptr)
		{
			lastError_ = "mysql_init failed";
			return false;
		}
		MYSQL* connected = mysql_real_connect(
				initialized,
				host.c_str(),
				user.c_str(),
				password.c_str(),
				database.c_str(),
				port,
				nullptr,
				0);
		if(connected == nullptr)
		{
			lastError_ = mysql_error(initialized);
			mysql_close(initialized);
			return false;
		}

		connection_ = connected;

		if(mysql_set_character_set(connection_, "utf8mb4") != 0)
		{
			lastError_ = mysql_error(connection_);
			mysql_close(connection_);
			connection_ = nullptr;
			return false;
		}

		return true;
	}

	bool MySqlConnection::isConnected() const
	{
		return connection_ != nullptr;
	}

	const std::string& MySqlConnection::lastError() const
	{
		return lastError_;
	}

	MYSQL* MySqlConnection::nativeHandle() const
	{
		return connection_;
	}
}
