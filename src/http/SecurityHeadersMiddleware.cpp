#include "http/SecurityHeadersMiddleware.h"

namespace myhttp
{
	MiddlewareChain::Middleware makeSecurityHeadersMiddleware()
	{
		return [](const HttpRequest&, HttpResponse& response,
				const MiddlewareChain::Next& next)
		{
			next();

			response.addHeader("X-Content-Type-Options", "nosniff");
			response.addHeader("X-Frame-Options", "DENY");
			response.addHeader("Content-Security-Policy", "frame-ancestors 'none'; base-uri 'self'");
			response.addHeader("Referrer-Policy", "no-referrer");
			response.addHeader("X-XSS-Protection", "0");
		};
	}
}
