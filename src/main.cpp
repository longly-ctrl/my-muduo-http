#include <muduo/net/EventLoop.h>
#include <muduo/net/InetAddress.h>
#include <muduo/net/TcpServer.h>
#include <muduo/base/Logging.h>
#include <muduo/net/TcpConnection.h>
#include <muduo/base/Timestamp.h>
#include <muduo/net/Buffer.h>
#include "http/HttpContext.h"
#include "http/Cookie.h"
#include "http/SessionManager.h"
#include "http/HttpResponse.h"
#include <boost/any.hpp>
#include "http/Router.h"
#include "http/StaticFileHandler.h"
#include <string>
#include <exception>


int main()
{
	muduo::net::EventLoop loop;
	muduo::net::InetAddress listenAddr(8081);
	myhttp::Router router;
	myhttp::StaticFileHandler staticFileHandler("static");
	myhttp::SessionManager sessionManager;
	router.addRoute(
			"GET",
			"/hello",
			[](const myhttp::HttpRequest& request, myhttp::HttpResponse& response) {
                response.setBody("hello muduo\n");
			});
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
			[&sessionManager](const myhttp::HttpRequest& request, myhttp::HttpResponse& response) {
		const auto contentTypeIt = request.headers.find("Content-Type");
		if(contentTypeIt == request.headers.end() || contentTypeIt->second != "application/x-www-form-urlencoded")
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
		if(usernameIt->second != "demo-user" || passwordIt != "123456")
		{
			response.setStatus(401, "Unauthorized");
			response.setBody("invalid username or password\n");
			return;
		}
		try
		{
			const std::string sessionId = sessionManager.createSession(usernameIt->second);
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
		const auto cookieIt = request.headers.find("Cookie");
		if(cookieIt == request.headers.end())
		{
			response.setStatus(401, "Unauthorized");
			response.setBody("missing session\n");
			return;
		}
		const auto sessionId = myhttp::findCookieValue(cookieIt->second, "session_id");
		if(!sessionId)
		{
			response.setStatus(401, "Unauthorized");
			response.setBody("missing session\n");
			return;
		}

		const auto userId = sessionManager.findUserId( *sessionId);
		if(!userId)
		{
			response.setStatus(401, "Unauthorized");
			response.setBody("Invalid session\n");
			return;
		}

		response.setBody("current user = " + *userId + "\n");
		});
	router.addRoute(
			"POST",
			"/logout",
			[&sessionManager](const myhttp::HttpRequest& request, myhttp::HttpResponse& response)
			{
		const auto cookieIt = request.headers.find("Cookie");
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
			[&router](const muduo::net::TcpConnectionPtr& conn,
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


			const auto request = context->request();
			LOG_INFO << "method=" << request.method
				<< " path=" << request.path
				<< " version=" << request.version;

			const auto host = request.headers.find("Host");
			if(host != request.headers.end())
			{
				LOG_INFO << "Host=" << host->second;
			}

			const auto cookieIt = request.headers.find("Cookie");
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
			std::string allow;
			switch(router.dispatch(request, response, allow))
			{
				case myhttp::Router::DispatchResult::kHandled:
					break;

				case myhttp::Router::DispatchResult::kMethodNotAllowed:
					response.setStatus(405, "Method Not Allowed");
					response.addHeader("Allow", allow);
					response.setBody("method not allowed\n");
					break;

				case myhttp::Router::DispatchResult::kNotFound:
					response.setStatus(404, "Not Found");
					response.setBody("not found\n");
					break;
			}
			const std::string message = response.serialize();
			conn->send(message);
			conn->shutdown();

			});

	server.start();
	loop.loop();
}
