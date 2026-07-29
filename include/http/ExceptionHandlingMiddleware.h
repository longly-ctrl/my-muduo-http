#pragma once

#include "Middleware.h"

namespace myhttp
{
	MiddlewareChain::Middleware makeExceptionHandlingMiddleware();
}
