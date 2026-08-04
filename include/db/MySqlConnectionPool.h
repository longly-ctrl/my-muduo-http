#pragma once

#include "db/MySqlConnection.h"

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace myhttp
{
	class MySqlConnectionPool
	{
	public:
		struct Config
		{
			std::string host = "127.0.0.1";
			std::string user;
			std::string password;
			std::string database;
			unsigned int port = 3306;
			std::size_t poolSize = 4;
		};

		class Lease
		{
		public:
			Lease() = default;
			~Lease();

			Lease(const Lease&) = delete;
			Lease& operator=(const Lease&) = delete;

			Lease(Lease&& other) noexcept;
			Lease& operator=(Lease&& other) noexcept;

			MySqlConnection* operator->() const noexcept;

			MySqlConnection& operator*() const noexcept;

			explicit operator bool() const noexcept;

		private:
			friend class MySqlConnectionPool;

			Lease(MySqlConnectionPool* pool,
					std::unique_ptr<MySqlConnection> connection);

			void reset() noexcept;

			MySqlConnectionPool* pool_ = nullptr;

			std::unique_ptr<MySqlConnection> connection_;
		};

		MySqlConnectionPool() = default;

		MySqlConnectionPool(const MySqlConnectionPool&) = delete;

		MySqlConnectionPool& operator=(const MySqlConnectionPool&) = delete;

		bool initialize(const Config& config);

		std::optional<Lease> acquire(std::chrono::milliseconds timeout);

		std::size_t totalSize() const;

		std::size_t idleSize() const;

		std::string lastError() const;

	private:
		void release(std::unique_ptr<MySqlConnection> connection) noexcept;

		mutable std::mutex mutex_;

		std::condition_variable available_;

		std::vector<std::unique_ptr<MySqlConnection>> idleConnections_;

		std::size_t totalSize_ = 0;

		bool initialized_ = false;

		std::string lastError_;
	};
}
