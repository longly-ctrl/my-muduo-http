#ifndef MY_MUDUO_HTTP_SESSION_MANAGER_H
#define MY_MUDUO_HTTP_SESSION_MANAGER_H

#include <optional>
#include <string>
#include <unordered_map>

namespace myhttp
{
	class SessionManager
	{
	public:
		std::string createSession(const std::string& userId);

		std::optional<std::string> findUserId(const std::string& sessionId) const;

		bool destroySession(const std::string& sessionId);
	private:
		std::unordered_map<std::string, std::string> sessions_;
	};
	
}

#endif
