#include "db/MySqlConnectionPool.h"

#include <atomic>
#include <thread>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

int main()
{
	const char* password = std::getenv("MYHTTP_DB_PASSWORD");
	if(password == nullptr || password[0] == '\0')
	{
		std::cerr << "MYHTTP_DB_PASSWORD environment variable is not set" << std::endl;
		return 1;
	}

	myhttp::MySqlConnectionPool::Config config;
	config.host = "127.0.0.1";
	config.user = "myhttp_app";
	config.password = password;
	config.database = "my_http";
	config.port = 3306;
	config.poolSize = 4;

	myhttp::MySqlConnectionPool pool;
	if(!pool.initialize(config))
	{
		std::cerr << "failed to initialize connection pool: "
			<< pool.lastError()
			<< std::endl;
		return 1;
	}

	std::vector<myhttp::MySqlConnectionPool::Lease> leases;
	leases.reserve(4);

	for(std::size_t i = 0; i < 4; ++i)
	{
		auto lease = pool.acquire(std::chrono::milliseconds(500));

		if(!lease)
		{
			std::cerr << "failed to acquire connection "
				<< i << ": " << pool.lastError() << std::endl;
			return 1;
		}
		if(!(*lease)->isConnected())
		{
			std::cerr << "acquired connection is not connected" << std::endl;
			return 1;
		}

		leases.push_back(std::move(*lease));
	}
	if(pool.idleSize() != 0)
	{
		std::cerr << "excepted zero idle connections, actual="
			<< pool.idleSize() << std::endl;
		return 1;
	}

	auto exhausted = pool.acquire(std::chrono::milliseconds(100));
	if(exhausted)
	{
		std::cerr << "acquire unexpectedly succeeded on an exhausted pool" << std::endl;
		return 1;
	}

	if(pool.lastError().find("timed out") == std::string::npos)
	{
		std::cerr << "unexpected timeout error: "
			<< pool.lastError() << std::endl;
		return 1;
	}
	leases.pop_back();

	if(pool.idleSize() != 1)
	{
		std::cerr << "expected one returned connection, actual="
			<< pool.idleSize() << std::endl;
		return 1;
	}
	auto reacquired = pool.acquire(std::chrono::milliseconds(500));
	if(!reacquired)
	{
		std::cerr << "failed to reacquire returned connection: "
			<< pool.lastError() << std::endl;
		return 1;
	}

	if(!(*reacquired)->isConnected())
	{
		std::cerr << "reacquired connection is not connected" << std::endl;
		return 1;
	}

	reacquired.reset();
	leases.clear();

	if(pool.idleSize() != pool.totalSize())
	{
		std::cerr << "not all connections were returned: total="
			<< pool.totalSize()
			<< ", idle="
			<< pool.idleSize()
			<< std::endl;
		return 1;
	}

	constexpr std::size_t workerCount = 8;
	constexpr std::size_t acquisitionsPerWorker = 100;
	std::atomic<bool> concurrentFailure{false};
	std::atomic<std::size_t> completedAcquisitions{0};
	std::vector<std::thread> workers;
	workers.reserve(workerCount);
	for(std::size_t workerIndex = 0; workerIndex < workerCount; ++workerIndex)
	{
		workers.emplace_back([&pool,
				&concurrentFailure,
				&completedAcquisitions]()
		{
			for(std::size_t iteration = 0; iteration < acquisitionsPerWorker; ++iteration)
			{
				auto lease = pool.acquire(std::chrono::seconds(2));
				if(!lease || !(*lease)->isConnected())
				{
					concurrentFailure.store(true);
					return;
				}
				std::this_thread::sleep_for(std::chrono::milliseconds(1));
				completedAcquisitions.fetch_add(1);
			}
		});
	}

	for(auto& worker : workers)
	{
		worker.join();
	}
	const std::size_t expectedAcquisitions = workerCount * acquisitionsPerWorker;
	if(concurrentFailure.load())
	{
		std::cerr << "concurrent connection pool test failed: completed="
			<< completedAcquisitions.load()
			<< ", expected="
			<< expectedAcquisitions << std::endl;
		return 1;
	}
	if(completedAcquisitions.load() != expectedAcquisitions)
	{
		std::cerr 
			<< "unexpected acquisition count: completed="
			<< completedAcquisitions.load()
			<< ", expected="
			<< expectedAcquisitions << std::endl;
		return 1;
	}	
	if(pool.idleSize() != pool.totalSize())
	{
		std::cerr
			<< "connections were lost after concurrent test: total="
			<< pool.totalSize()
			<< ", idle="
			<< pool.idleSize() << std::endl;
		return 1;
	}
	std::cout 
		<< "concurrent acquisitions completed="
		<< completedAcquisitions.load()
		<< std::endl;
	std::cout 
		<< "mysql connection pool test passed"
		<< std::endl;
	return 0;
}
