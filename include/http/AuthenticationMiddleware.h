#pragma once

#include "Middleware.h"

#include <string>
#include <unordered_set>

namespace myhttp
{
	class SessionManager;

	MiddlewareChain::Middleware makeAuthenticationMiddleware(
			SessionManager& sessionManager,
			std::unordered_set<std::string> protectedPaths);
}
