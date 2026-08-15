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
#include "tls/TlsContext.h"
#include "tls/TlsConnectionState.h"

#include <chrono>
#include <string>
#include <exception>
#include <cstdlib>
#include <iostream>
#include <memory>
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

	const char* tlsCertificateFile = std::getenv("MYHTTP_TLS_CERT_FILE");
	const char* tlsPrivateKeyFile = std::getenv("MYHTTP_TLS_KEY_FILE");
	if(tlsCertificateFile == nullptr || tlsCertificateFile[0] == '\0')
	{
		std::cerr 
			<< "MYHTTP_TLS_CERT_FILE "
			<< "environment variable is not set\n";
		return 1;
	}
	if(tlsPrivateKeyFile == nullptr || tlsPrivateKeyFile[0] == '\0')
	{
		std::cerr
			<< "MYHTTP_TLS_KEY_FILE "
			<< "environment variable is not set\n";
		return 1;
	}

	myhttp::TlsContext tlsContext;
	if(!tlsContext.initialize(tlsCertificateFile, tlsPrivateKeyFile))
	{
		std::cerr
			<< "TLS context initialization failed "
			<< tlsContext.lastError() << '\n';
		return 1;
	}
	std::cout << "TLS context initialized\n";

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
			[&tlsContext](const muduo::net::TcpConnectionPtr& conn) {
			if(conn->connected())
			{
				auto state = std::make_shared<myhttp::TlsConnectionState>(tlsContext);
				if(!state->isReady())
				{
					LOG_ERROR
						<< conn->name()
						<< " failed to create TLS state: "
						<< state->tlsSession().lastError();
					conn->shutdown();
					return;
				}
				conn->setContext(state);
				LOG_INFO
					<< conn->name()
					<< " TLS connection state created";
			
			}

			LOG_INFO << conn->name()
				<< (conn->connected() ? "UP" : "DOWN");
				});

	server.setMessageCallback(
			[&router, &middlewareChain](const muduo::net::TcpConnectionPtr& conn,
				muduo::net::Buffer* buffer,
				muduo::Timestamp) {
			auto* stateHolder = boost::any_cast<std::shared_ptr<myhttp::TlsConnectionState>>(
					conn->getMutableContext());
			if(stateHolder == nullptr || !(*stateHolder))
			{
				LOG_ERROR
					<< conn->name()
					<< " has not TLS connection state";
				conn->shutdown();
				return;
			}
			myhttp::TlsConnectionState& state = *(*stateHolder);
			if(!state.tlsSession().handshakeFinished())
			{
				std::string encryptedOutput;
				const auto handshakeResult = state.processHandshake(
						buffer, encryptedOutput);
				if(!encryptedOutput.empty())
				{
					conn->send(encryptedOutput);
				}
				if(handshakeResult == myhttp::TlsSession::HandshakeResult::kError)
				{
					LOG_ERROR
						<< conn->name()
						<< "TLS handshake failed: "
						<< state.lastError();
					conn->shutdown();
					return;
				}
				if(handshakeResult == myhttp::TlsSession::HandshakeResult::kNeedMoreData)
				{
					return;
				}
				LOG_INFO
					<< conn->name()
					<< "TLS handshake finished";
			}
			const auto readResult = state.processApplicationData(buffer);
			if(readResult == myhttp::TlsSession::ReadResult::kError)
			{
				LOG_ERROR
					<< conn->name()
					<< " TLS application data read failed: "
					<< state.lastError();
				conn->shutdown();
				return;
			}
			if(readResult == myhttp::TlsSession::ReadResult::kClosed)
			{
				LOG_INFO
					<< conn->name()
					<< " received TLS close_notify";
				conn->shutdown();
				return;
			}
			myhttp::HttpContext* context = &state.httpContext();
			

			if(!context->parseRequest(&state.plaintextBuffer()))
			{
				myhttp::HttpResponse response;
				response.setStatus(400, "Bad Request");
				response.setBody("bad request");

				const std::string message = response.serialize();
				std::string encryptedResponse;
				if(!state.encryptApplicationData(message, encryptedResponse))
				{
					LOG_ERROR
						<< conn->name()
						<< " failed to encrypt "
						<< "400 response: "
						<< state.lastError();
					conn->shutdown();
					return;
				}

				std::string shutdownOutput;
				if(!state.beginTlsShutdown(shutdownOutput))
				{
					LOG_ERROR
						<< conn->name()
						<< " failed to begin TLS shutdown: "
						<< state.lastError();
				}
				else
				{
					LOG_INFO
						<< conn->name()
						<< " TLS close_notify bytes="
						<< shutdownOutput.size();
					encryptedResponse.append(shutdownOutput);
				}
				conn->send(encryptedResponse);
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
			std::string encryptedResponse;
			if(!state.encryptApplicationData(message, encryptedResponse))
			{
				LOG_ERROR
					<< conn->name()
					<< " failed to encrypted HTTP response: "
					<< state.lastError();
				conn->shutdown();
				return;
			}
			LOG_INFO
				<< conn->name()
				<< " sending encrypted HTTP resonse: "
				<< "plaintextBytes="
				<< message.size()
				<< ", encryptedBytes="
				<< encryptedResponse.size();

			std::string shutdownOutput;
			if(!state.beginTlsShutdown(shutdownOutput))
			{
				LOG_ERROR
					<< conn->name()
					<< " failed to begin TLs shutdown: "
					<< state.lastError();
			}
			else
			{
				LOG_INFO
					<< conn->name()
					<< " TLS close_notify bytes="
					<< shutdownOutput.size();
				encryptedResponse.append(shutdownOutput);
			}
			conn->send(encryptedResponse);
			conn->shutdown(); 

			});

	server.start();
	loop.loop();
}
