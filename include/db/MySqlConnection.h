#pragma once

#include <mysql.h>

#include <string>

namespace myhttp
{
	class MySqlConnection
	{
	public:
		MySqlConnection();
		~MySqlConnection();

		MySqlConnection(const MySqlConnection&) = delete;
		MySqlConnection& operator=(const MySqlConnection&) = delete;

		bool connect(const std::string& host,
				const std::string& user,
				const std::string& password,
				const std::string& database,
				unsigned int port = 3306);
		bool isConnected() const;
		const std::string& lastError() const;

		MYSQL* nativeHandle() const;

	private:
		MYSQL* connection_ = nullptr;
		std::string lastError_;
	};
}
