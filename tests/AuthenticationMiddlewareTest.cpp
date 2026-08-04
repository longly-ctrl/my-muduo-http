#include "http/AuthenticationMiddleware.h"
#include "http/SessionManager.h"

#include <iostream>
#include <string>

int main()
{
	bool allPassed = true;
	const auto check = [&allPassed](bool condition,
			const std::string& message)
	{
		if(condition)
		{
			return;
		}

		std::cerr << "FAILED: " << message << '\n';

		allPassed = false;

	};

	myhttp::SessionManager sessionManager;
	myhttp::MiddlewareChain middlewareChain;

	middlewareChain.use(myhttp::makeAuthenticationMiddleware(sessionManager, {"/me"}));

	{
		myhttp::HttpRequest request;
		request.method = "GET";
		request.path = "/hello";

		myhttp::HttpResponse response;
		int endpointCalls = 0;

		middlewareChain.run(request, response, [&endpointCalls](
					const myhttp::HttpRequest&,
					myhttp::HttpResponse&)
				{
					++endpointCalls;
					});
		check(endpointCalls == 1, "public path should reach endpoint");
		check(response.statusCode() == 200, "public path should keep status 200");
	}

	{
		myhttp::HttpRequest request;
		request.method = "GET";
		request.path = "/me";

		myhttp::HttpResponse response;
		int endpointCalls = 0;

		middlewareChain.run(request, response, [&endpointCalls](
					const myhttp::HttpRequest&,
					myhttp::HttpResponse&)
				{
					++endpointCalls;
					});

		check(endpointCalls == 0, "missing cookie should block endpoint");
		check(response.statusCode() == 401, "missing cookie should return 401");
		check(!request.authenticatedUser, "missing cookie should not authenticate user");
	}

	{
		myhttp::HttpRequest request;
		request.method = "GET";
		request.path = "/me";
		request.headers["cookie"] = "session_id = invalid-session-id";

		myhttp::HttpResponse response;
		int endpointCalls = 0;

		middlewareChain.run(request, response, [&endpointCalls](
					const myhttp::HttpRequest&,
					myhttp::HttpResponse&)
				{
					++endpointCalls;
					});

		check(endpointCalls == 0, "Invalid session should block endpoint");
		check(response.statusCode() == 401, "invalid session should return 401");
		check(!request.authenticatedUser, "invalid session should not authenticate user");
	}

	{
		const std::string sessionId = sessionManager.createSession("alice");
		myhttp::HttpRequest request;
		request.method = "GET";
		request.path = "/me";
		request.headers["cookie"] = "theme=dark; session_id=" + sessionId;

		myhttp::HttpResponse response;
		int endpointCalls = 0;
		std::string endpointUser;

		middlewareChain.run(request, response, [&endpointCalls, &endpointUser](
					const myhttp::HttpRequest& routedRequest,
					myhttp::HttpResponse&)
				{
					++endpointCalls;
					if(routedRequest.authenticatedUser)
					{
						endpointUser = *routedRequest.authenticatedUser;
					}
				});

		check(endpointCalls == 1, "valid session should reach endpoint");
		check(response.statusCode() == 200, "valid session should keep status 200");
		check(request.authenticatedUser.has_value(), "valid session should authenticate user");
		check(endpointUser == "alice", "endpoint should receive authenticated user");
	}

	if(!allPassed)
	{
		return 1;
	}

	std::cout << "authentication middleware tests passed\n";
	return 0;
}
