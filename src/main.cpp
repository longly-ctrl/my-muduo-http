#include <muduo/net/EventLoop.h>
#include <muduo/net/InetAddress.h>
#include <muduo/net/TcpServer.h>
#include <muduo/base/Logging.h>
#include <muduo/net/TcpConnection.h>
#include <muduo/base/Timestamp.h>
#include <muduo/net/Buffer.h>
#include "http/HttpContext.h"
#include "http/HttpResponse.h"
#include <boost/any.hpp>
#include "http/Router.h"
#include "http/StaticFileHandler.h"
#include <string>


int main()
{
	muduo::net::EventLoop loop;
	muduo::net::InetAddress listenAddr(8081);
	myhttp::Router router;
	myhttp::StaticFileHandler staticFileHandler("static");
	router.addRoute(
			"GET",
			"/hello",
			[](const myhttp::HttpRequest& request, myhttp::HttpResponse& response) {
                response.setBody("hello muduo\n");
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
			"/users/:file",
			[&staticFileHandler](const myhttp::HttpRequest& request, myhttp::HttpResponse response) {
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
