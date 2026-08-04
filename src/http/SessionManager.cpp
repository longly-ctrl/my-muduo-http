#include "http/SessionManager.h"

#include <array>
#include <cerrno>
#include <stdexcept>
#include <sys/random.h>

namespace myhttp
{
	namespace
	{
		std::string generateSessionId()
		{
			std::array<unsigned char, 32> bytes{};
			std::size_t offset = 0;

			while(offset < bytes.size())
			{
				const ssize_t count = getrandom(
						bytes.data() + offset,
						bytes.size() - offset,
						0);
				if(count < 0)
				{
					if(errno == EINTR)
					{
						continue;
					}

					throw std::runtime_error(
							"failed to generate session id");
				}

				if(count == 0)
				{
					throw std::runtime_error(
							"empty random result");
				}

				offset += static_cast<std::size_t>(count);
			}
			static const char hex[] = "0123456789abcdef";

			std::string sessionId;

			sessionId.reserve(bytes.size() * 2);

			for(unsigned char byte : bytes)
			{
				sessionId.push_back(hex[(byte >> 4) & 0x0f]);
				sessionId.push_back(hex[byte & 0x0f]);
			}

			return sessionId;
		}
	}
		std::string SessionManager::createSession(
				const std::string& userId)
		{
			while(true)
			{
				const std::string sessionId =
					generateSessionId();
				std::lock_guard<std::mutex> lock(mutex_);

				const auto insertResult = sessions_.emplace(
						sessionId, userId);
				if(insertResult.second)
				{
					return sessionId;
				}
			}
		}

		std::optional<std::string> SessionManager::findUserId(
				const std::string& sessionId) const 
		{
			std::lock_guard<std::mutex> lock(mutex_);
			const auto it = sessions_.find(sessionId);
			if(it == sessions_.end())
			{
				return std::nullopt;
			}

			return it->second;
		}

		bool SessionManager::destroySession(const std::string& sessionId)
		{
			std::lock_guard<std::mutex> lock(mutex_);
			return sessions_.erase(sessionId) > 0;
		}
	}
