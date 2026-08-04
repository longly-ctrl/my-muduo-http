#include "db/MySqlConnectionPool.h"

#include <utility>

namespace myhttp
{
	MySqlConnectionPool::Lease::Lease(
			MySqlConnectionPool* pool,
			std::unique_ptr<MySqlConnection> connection)
		:pool_(pool),
		connection_(std::move(connection))
	{}

	MySqlConnectionPool::Lease::~Lease()
	{
		reset();
	}

	MySqlConnectionPool::Lease::Lease(Lease&& other) noexcept
		:pool_(other.pool_),
		connection_(std::move(other.connection_))
	{
		other.pool_ = nullptr;
	}

	MySqlConnectionPool::Lease& MySqlConnectionPool::Lease::operator=(
			Lease&& other) noexcept
	{
		if(this == &other)
		{
			return *this;
		}
	
		reset();

		pool_ = other.pool_;
		connection_ = std::move(other.connection_);
		other.pool_ = nullptr;
		return *this;
	}

	MySqlConnection* MySqlConnectionPool::Lease::operator->() const noexcept
	{
		return connection_.get();
	}

	MySqlConnection& MySqlConnectionPool::Lease::operator*() const noexcept
	{
		return *connection_;
	}

	MySqlConnectionPool::Lease::operator bool() const noexcept
	{
		return connection_ != nullptr;
	}

	void MySqlConnectionPool::Lease::reset() noexcept
	{
		if(!connection_)
		{
			pool_ = nullptr;
			return;
		}

		if(pool_ != nullptr)
		{
			pool_->release(std::move(connection_));
		}else
		{
			connection_.reset();
		}

		pool_ = nullptr;
	}

	bool MySqlConnectionPool::initialize(const Config& config)
	{
		std::lock_guard<std::mutex> lock(mutex_);
		if(initialized_)
		{
			lastError_ = "connection pool is already initialized";
			return false;
		}

		if(config.poolSize == 0)
		{
			lastError_ = "connection pool size must be greater than zero";
			return false;
		}

		if(config.host.empty())
		{
			lastError_ = "database host is empty";
			return false;
		}

		if(config.user.empty())
		{
			lastError_ = "database user is empty";
			return false;
		}

		std::vector<std::unique_ptr<MySqlConnection>> connections;

		connections.reserve(config.poolSize);
		for(std::size_t index = 0; index < config.poolSize; ++index)
		{
			auto connection = std::make_unique<MySqlConnection>();
			if(!connection->connect(config.host,
						config.user,
						config.password,
						config.database,
						config.port))
			{
				lastError_ = "failed to create database connection "
					+ std::to_string(index)
					+ ": "
					+ connection->lastError();
				return false;
			}
			connections.push_back(std::move(connection));
		}
		idleConnections_ = std::move(connections);
		totalSize_ = idleConnections_.size();
		initialized_ = true;
		lastError_.clear();

		available_.notify_all();
		return true;
	}

	std::optional<MySqlConnectionPool::Lease> MySqlConnectionPool::acquire(std::chrono::milliseconds timeout)
	{
		std::unique_lock<std::mutex> lock(mutex_);
		if(!initialized_)
		{
			lastError_ = "connection pool is not initialized";
			return std::nullopt;
		}
		const bool connectionAvailable = available_.wait_for(
				lock,
				timeout,
				[this]()
				{
					return !idleConnections_.empty();
				});
		if(!connectionAvailable)
		{
			lastError_ = "timed out waiting for database connection";
			return std::nullopt;
		}

		std::unique_ptr<MySqlConnection> connection = std::move(idleConnections_.back());

		idleConnections_.pop_back();
		lastError_.clear();

		return Lease(this, std::move(connection));
	}

	std::size_t MySqlConnectionPool::totalSize() const
	{
		std::lock_guard<std::mutex> lock(mutex_);

		return totalSize_;
	}

	std::size_t MySqlConnectionPool::idleSize() const
	{
		std::lock_guard<std::mutex> lock(mutex_);
		return idleConnections_.size();
	}

	std::string MySqlConnectionPool::lastError() const
	{
		std::lock_guard<std::mutex> lock(mutex_);
		return lastError_;
	}

	void MySqlConnectionPool::release(std::unique_ptr<MySqlConnection> connection) noexcept
	{
		if(!connection)
		{
			return;
		}

		try
		{
			{
				std::lock_guard<std::mutex> lock(mutex_);
				idleConnections_.push_back(std::move(connection));
			}
			available_.notify_one();
		}
		catch(...)
		{
			//
			//
			//
		}
	}
}
