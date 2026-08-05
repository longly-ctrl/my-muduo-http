#include <muduo/net/EventLoop.h>
#include <muduo/net/InetAddress.h>
#include <muduo/net/TcpServer.h>
#include <muduo/base/Logging.h>
#include <muduo/net/TcpConnection.h>
#include <muduo/base/Timestamp.h>
#include <muduo/net/Buffer.h>
#include <boost/any.hpp>

#include "http/HttpContext.h"
#include "http/Cookie.h"
#include "http/Form.h"
#include "http/SessionManager.h"
#include "http/HttpResponse.h"
#include "http/Middleware.h"
#include "http/Router.h"
#include "http/StaticFileHandler.h"
#include "http/SecurityHeadersMiddleware.h"
#include "http/RequestLoggingMiddleware.h"
#include "http/ExceptionHandlingMiddleware.h"
#include "http/AuthenticationMiddleware.h"
#include "db/MySqlConnectionPool.h"
#include "db/UserRepository.h"
#include "security/PasswordHasher.h"

#include <chrono>
#include <string>
#include <exception>
#include <cstdlib>
#include <iostream>
//#include <stdexcept>

int main()
{
	const char* dbPassword = std::getenv("MYHTTP_DB_PASSWORD");
	if(dbPassword == nullptr || dbPassword[0] == '\0')
	{
		std::cerr << "MYHTTP_DB_PASSWORD environment variable is not set\n";
		return 1;
	}
	myhttp::MySqlConnectionPool::Config databaseConfig;
	databaseConfig.host = "127.0.0.1";
	databaseConfig.user = "myhttp_app";
	databaseConfig.password = dbPassword;
	databaseConfig.database = "my_http";
	databaseConfig.port = 3306;
	databaseConfig.poolSize = 4;
	myhttp::MySqlConnectionPool databasePool;
	if(!databasePool.initialize(databaseConfig))
	{
		std::cerr
			<< "database connection pool initialization failed: "
			<< databasePool.lastError()
			<< '\n';
		return 1;
	}
	std::cout
		<< "database connection pool initialized: total="
		<< databasePool.totalSize()
		<< ", idle="
		<< databasePool.idleSize()
		<< '\n';

	myhttp::PasswordHasher passwordHasherStartupCheck;

	if(!passwordHasherStartupCheck.isReady())
	{
		std::cerr 
			<< "password hasher initialization failed: "
			<< passwordHasherStartupCheck.lastError() << '\n';
		return 1;
	}

	muduo::net::EventLoop loop;
	muduo::net::InetAddress listenAddr(8081);

	myhttp::Router router;
	myhttp::MiddlewareChain middlewareChain;
	myhttp::StaticFileHandler staticFileHandler("static");
	myhttp::SessionManager sessionManager;

	middlewareChain.use(myhttp::makeSecurityHeadersMiddleware());
	middlewareChain.use(myhttp::makeRequestLoggingMiddleware());
	middlewareChain.use(myhttp::makeExceptionHandlingMiddleware());
	middlewareChain.use(myhttp::makeAuthenticationMiddleware(sessionManager, {"/me"}));

	router.addRoute(
			"GET",
			"/hello",
			[](const myhttp::HttpRequest& request, myhttp::HttpResponse& response) {
                response.setBody("hello muduo\n");
			});
/*	router.addRoute(
			"GET",
			"/debug/throw",
			[](const myhttp::HttpRequest&, myhttp::HttpResponse&) {
		throw std::runtime_error("intentional test exception");
		});
		*/
	router.addRoute(
			"GET",
			"/session/new",
			[&sessionManager](const myhttp::HttpRequest& request, myhttp::HttpResponse& response) {
		try
		{
			const std::string sessionId = sessionManager.createSession("demo-user");

			response.addHeader(
					"Set-Cookie",
					"session_id=" + sessionId +
					"; Path=/; HttpOnly; SameSite=Lax");
			response.setBody("session created\n");
		}
		catch(const std::exception&)
		{
			response.setStatus(500, "Internal Server Error");
			response.setBody("failed to create session\n");
		}
	});
	router.addRoute(
			"POST",
			"/login",
			[&sessionManager,
			&databasePool](const myhttp::HttpRequest& request, myhttp::HttpResponse& response) {
		const auto contentTypeIt = request.headers.find("content-type");
		const bool isUrlEncodedForm = contentTypeIt != request.headers.end() &&
		contentTypeIt->second.substr(0, contentTypeIt->second.find(';')) == "application/x-www-form-urlencoded";
		if(!isUrlEncodedForm)
		{
			response.setStatus(415, "Unsupported Media Type");
			response.setBody("expected application/x-www-form-urlencoded\n");
			return;
		}
		const auto form = myhttp::parseUrlEncodedForm(request.body);
		if(!form)
		{
			response.setStatus(400, "Bad Request");
			response.setBody("invalid form body\n");
			return;
		}
		const auto usernameIt = form->find("username");
		const auto passwordIt = form->find("password");
		if(usernameIt == form->end() || passwordIt == form->end())
		{
			response.setStatus(400, "Bad Request");
			response.setBody("username and password are required\n");
			return;
		}
		auto connectionLease = 
			databasePool.acquire(std::chrono::milliseconds(500));
		if(!connectionLease)
		{
			LOG_ERROR
				<< "login could not acquire database connection: "
				<< databasePool.lastError();
			response.setStatus(503, "Service Unavailable");
			response.setBody("database is temporarily busy\n");
			return;
		}
		myhttp::UserRepository userRepository(**connectionLease);

		myhttp::UserRecord user;

		const auto findResult = userRepository.findByUserName(
				usernameIt->second,
				user);
		if(findResult == myhttp::UserRepository::FindResult::kError)
		{
			LOG_ERROR << "login database query failed: "
				<< userRepository.lastError();

			response.setStatus(500, "Internal Server Error");
			response.setBody("login failed\n");
			return;
		}
		if(findResult == myhttp::UserRepository::FindResult::kNotFound)
		{
			response.setStatus(401, "Unauthorized");
			response.setBody("invalid username or password\n");
			return;
		}
		thread_local myhttp::PasswordHasher passwordHasher;
		if(!passwordHasher.isReady())
		{
			LOG_ERROR
				<< "password hasher initialization failed: "
				<< passwordHasher.lastError();
			response.setStatus(500, "Internal Server Error");
			response.setBody("login failed\n");
			return;
		}
		const bool passwordMatches = passwordHasher.verifyPassword(
				passwordIt->second, user.passwordHash);
		if(!passwordMatches)
		{
			if(!passwordHasher.lastError().empty())
			{
				LOG_ERROR << "password verification failed: "
					<< passwordHasher.lastError();
				response.setStatus(500, "Internal Server Error");
				response.setBody("login failed\n");
				return;
			}
			response.setStatus(401, "Unauthorized");
			response.setBody("invalid username or password\n");
			return;
		}
		try
		{
			const std::string sessionId = sessionManager.createSession(user.username);
			response.addHeader("Set-Cookie",
					"session_id=" + sessionId + "; Path=/; HttpOnly; SameSite=Lax");
			response.setBody("login successful\n");
		}
		catch(const std::exception&)
		{
			response.setStatus(500, "Internal Server Error");
			response.setBody("failed to create session\n");
		}
			});
	router.addRoute(
			"GET",
			"/me",
			[&sessionManager](const myhttp::HttpRequest& request, myhttp::HttpResponse& response) {
		if(!request.authenticatedUser)
		{
			response.setStatus(500, "Internal Server Error");
			response.setBody("authentication context missing\n");
			return;
			}
			response.setBody("current user= " + *request.authenticatedUser + "\n");
		});
	router.addRoute(
			"POST",
			"/logout",
			[&sessionManager](const myhttp::HttpRequest& request, myhttp::HttpResponse& response)
			{
		const auto cookieIt = request.headers.find("cookie");
		if(cookieIt != request.headers.end())
		{
			const auto sessionId = myhttp::findCookieValue(cookieIt->second, "session_id");
			if(sessionId)
			{
				sessionManager.destroySession(*sessionId);
			}
		}

		response.addHeader(
				"Set-Cookie",
				"session_id=; Path=/; Max-Age=0; HttpOnly; SameSite=Lax");
		response.setBody("logout successful\n");
		});
	router.addRoute(
			"POST",
			"/echo",
			[](const myhttp::HttpRequest& request, myhttp::HttpResponse& response) {
		response.setBody("echo: " + request.body + "\n");
		});
	
/*	router.addDynamicRoute(
			"GET",
			"/debug/users/:username",
			[&userRepository](const myhttp::HttpRequest& request, myhttp::HttpResponse& response) {
		const auto usernameIt = request.params.find("username");
		if(usernameIt == request.params.end())
		{
			response.setStatus(500, "Internal Server Error");
			response.setBody("missing username parameter\n");
			return;
		}
		myhttp::UserRecord user;
		const auto result = userRepository.findByUserName(usernameIt->second, user);
		switch(result)
		{
			case myhttp::UserRepository::FindResult::kFound:
				response.setBody("id = " + std::to_string(user.id) + 
						"\nusername = " + user.username + "\n");
				break;
			case myhttp::UserRepository::FindResult::kNotFound:
				response.setStatus(404, "Not Found");
				response.setBody("user not found\n");
				break;
			case myhttp::UserRepository::FindResult::kError:
				LOG_ERROR << "database query failed: "
					<< userRepository.lastError();
				response.setStatus(500, "Internal Server Error");
				response.setBody("database query failed\n");
				break;
		}
			});
*/
	router.addDynamicRoute(
			"GET",
			"/users/:id",
			[](const myhttp::HttpRequest& request, myhttp::HttpResponse& response) {
		const auto it = request.params.find("id");
		if(it == request.params.end())
		{
			response.setStatus(500, "Internal Server Error");
			response.setBody("missing route parameter\n");
			return;
		}
		response.setBody("user id = " + it->second + '\n');
		});

	router.addDynamicRoute(
			"GET",
			"/static/:file",
			[&staticFileHandler](const myhttp::HttpRequest& request, myhttp::HttpResponse& response) {
		staticFileHandler.handle(request, response);
		});


	muduo::net::TcpServer server(&loop, listenAddr, "MyHttpServer");
	server.setThreadNum(4);

	server.setConnectionCallback(
			[](const muduo::net::TcpConnectionPtr& conn) {
			if(conn->connected())
			{
				conn->setContext(myhttp::HttpContext{});
			}

			LOG_INFO << conn->name()
				<< (conn->connected() ? "UP" : "DOWN");
				});

	server.setMessageCallback(
			[&router, &middlewareChain](const muduo::net::TcpConnectionPtr& conn,
				muduo::net::Buffer* buffer,
				muduo::Timestamp) {
			auto* context = boost::any_cast<myhttp::HttpContext>(
					conn->getMutableContext());
			if(context == nullptr)
			{
				LOG_ERROR << conn->name() << " has not HttpContext";
				conn->shutdown();
				return;
			}

			if(!context->parseRequest(buffer))
			{
				myhttp::HttpResponse response;
				response.setStatus(400, "Bad Request");

				const std::string message = response.serialize();
				conn->send(message);
				conn->shutdown();
				return;
			}
			if(!context->gotAll())
			{
				return;
			}


			auto request = context->request();
			request.clientIp = conn->peerAddress().toIp();
			LOG_INFO << "method=" << request.method
				<< " path=" << request.path
				<< " version=" << request.version;

			const auto host = request.headers.find("Host");
			if(host != request.headers.end())
			{
				LOG_INFO << "Host=" << host->second;
			}

			const auto cookieIt = request.headers.find("cookie");
			if(cookieIt != request.headers.end())
			{
				const auto sessionId = myhttp::findCookieValue(
						cookieIt->second, "session_id");
				if(sessionId)
				{
					LOG_INFO << "session_id=" << *sessionId;
				}
			}

			myhttp::HttpResponse response;
			middlewareChain.run(request, response, [&router](
						const myhttp::HttpRequest& routedRequest,
						myhttp::HttpResponse& routedResponse)
					{
						std::string allow;
						switch(router.dispatch(routedRequest, routedResponse, allow))
						{
							case myhttp::Router::DispatchResult::kHandled:
								break;

							case myhttp::Router::DispatchResult::kMethodNotAllowed:
								routedResponse.setStatus(405, "Method Not Allowed");
								routedResponse.addHeader("Allow", allow);
								routedResponse.setBody("method not allowed\n");
								break;

							case myhttp::Router::DispatchResult::kNotFound:
								routedResponse.setStatus(404, "Not Found");
								routedResponse.setBody("not found\n");
								break;
						}
					});			
			const std::string message = response.serialize();
			conn->send(message);
			conn->shutdown();

			});

	server.start();
	loop.loop();
}
