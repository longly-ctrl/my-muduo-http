#include "http/SessionManager.h"

#include <atomic>
#include <exception>
#include <iostream>
#include <string>
#include <thread>
#include <unordered_set>
#include <utility>
#include <vector>

namespace 
{
	constexpr int kThreadCount = 8;
	constexpr int kSessionsPerThread = 200;

	std::string makeUserName(int threadIndex, int sessionIndex)
	{
		return "user-" + std::to_string(threadIndex)
			+ '-' + std::to_string(sessionIndex);
	}
}

int main()
{
	myhttp::SessionManager sessionManager;

	std::atomic<bool> passed{true};

	std::vector<std::vector<std::string>> sessionIds(kThreadCount);

	for(auto& ids : sessionIds)
	{
		ids.reserve(kSessionsPerThread);
	}

	std::vector<std::thread> threads;
	threads.reserve(kThreadCount);

	for(int threadIndex = 0; threadIndex < kThreadCount; ++threadIndex)
	{
		threads.emplace_back([&sessionManager,
				&sessionIds,
				&passed,
				threadIndex]()
		{
			try
			{
				for(int sessionIndex = 0; sessionIndex < kSessionsPerThread; ++sessionIndex)
				{
					const std::string userId = makeUserName(threadIndex, sessionIndex);

					std::string sessionId = sessionManager.createSession(userId);

					const auto foundUser = sessionManager.findUserId(sessionId);

					if(!foundUser || *foundUser != userId)
					{
						passed.store(false, std::memory_order_relaxed);
					}

					sessionIds[threadIndex].push_back(std::move(sessionId));
				}
			}
			catch(const std::exception&)
			{
				passed.store(false, std::memory_order_relaxed);
			}
			catch(...)
			{
				passed.store(false, std::memory_order_relaxed);
			}
		});
	}

	for(auto& thread : threads)
	{
		thread.join();
	}

	if(!passed.load(std::memory_order_relaxed))
	{
		std::cerr << "concurrent session creation failed\n";
		return 1;
	}

	std::unordered_set<std::string> uniqueSessionIds;
	uniqueSessionIds.reserve(kThreadCount * kSessionsPerThread);

	for(const auto& threadSessionIds : sessionIds)
	{
		for(const auto& sessionId : threadSessionIds)
		{
			const auto insertResult = uniqueSessionIds.insert(sessionId);

			if(!insertResult.second)
			{
				std::cerr << "duplicate session id detected\n";
				return 1;
			}
		}
	}
	threads.clear();

	//
	for(int threadIndex = 0; threadIndex < kThreadCount; ++threadIndex)
	{
		threads.emplace_back([&sessionManager,
					&sessionIds,
					&passed,
					threadIndex]()
		{
			try
			{
				for(int sessionIndex = 0; sessionIndex < kSessionsPerThread; ++sessionIndex)
				{
					const std::string& sessionId = sessionIds[threadIndex][sessionIndex];

					const std::string expectedUser = makeUserName(threadIndex, sessionIndex);

					const auto beforeDestroy = sessionManager.findUserId(sessionId);

					if(!beforeDestroy || *beforeDestroy != expectedUser)
					{
						passed.store(false, std::memory_order_relaxed);
					}

					const bool destroyed = sessionManager.destroySession(sessionId);

					if(!destroyed)
					{
						passed.store(false, std::memory_order_relaxed);
					}

					const auto afterDestroy = sessionManager.findUserId(sessionId);

					if(afterDestroy)
					{
						passed.store(false, std::memory_order_relaxed);
					}
				}
			}
			catch(const std::exception&)
			{
				passed.store(false, std::memory_order_relaxed);
			}
			catch(...)
			{
				passed.store(false, std::memory_order_relaxed);
			}
		});
	}
	for(auto& thread : threads)
	{
		thread.join();
	}

	if(!passed.load(std::memory_order_relaxed))
	{
		std::cerr << "concurrent session deletion failed\n";
		return 1;
	}

	std::cout << "session manager concurrency test passed: "
		<< uniqueSessionIds.size() << " sessions\n";
	return 0;
}
