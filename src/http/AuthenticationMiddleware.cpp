#include "http/AuthenticationMiddleware.h"

#include "http/Cookie.h"
#include "http/SessionManager.h"

#include <utility>

namespace myhttp
{
	namespace
	{
		void setUnauthorizedResponse(HttpResponse& response)
		{
			response.setStatus(401, "Unauthorized");
			response.setContentType("text/plain; charset=utf-8");
			response.setBody("authortication required\n");
		}
	}

	MiddlewareChain::Middleware makeAuthenticationMiddleware(
			SessionManager& sessionManager,
			std::unordered_set<std::string> protectedPaths)
	{
		return [ &sessionManager,
		protectedPaths = std::move(protectedPaths)](
				HttpRequest& request,
				HttpResponse& response,
				const MiddlewareChain::Next& next)
		{
			const bool requiresAuthentication =
				protectedPaths.find(request.path) != protectedPaths.end();
			if(!requiresAuthentication)
			{
				next();
				return;
			}
			const auto cookieIt = request.headers.find("cookie");
			if(cookieIt == request.headers.end())
			{
				setUnauthorizedResponse(response);
				return;
			}

			const auto sessionId = findCookieValue(
					cookieIt->second, "session_id");

			if(!sessionId)
			{
				setUnauthorizedResponse(response);
				return;
			}

			const auto userId = sessionManager.findUserId(*sessionId);

			if(!userId)
			{
				setUnauthorizedResponse(response);
				return;
			}
			request.authenticatedUser = *userId;
			next();
		};
	}
}
