#pragma once

#include "Middleware.h"

namespace myhttp
{
	MiddlewareChain::Middleware makeSecurityHeadersMiddleware();
}

