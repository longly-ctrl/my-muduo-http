cmake_minimum_required(VERSION 3.16)

project(my_muduo_http LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

find_path(MUDUO_INCLUDE_DIR muduo/net/TcpServer.h REQUIRED)
find_library(MUDUO_NET_LIBRARY NAMES muduo_net REQUIRED)
find_library(MUDUO_BASE_LIBRARY NAMES muduo_base REQUIRED)

add_executable(my_http_server
	src/main.cpp
	src/http/HttpRequestParser.cpp
	src/http/HttpContext.cpp
	src/http/Cookie.cpp
	src/http/Form.cpp
	src/http/HttpResponse.cpp
	src/http/SessionManager.cpp
	src/http/StaticFileHandler.cpp
	src/http/Router.cpp
	)

target_include_directories(my_http_server PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/include
	${MUDUO_INCLUDE_DIR}
	)

target_link_libraries(my_http_server PRIVATE
	${MUDUO_NET_LIBRARY}
	${MUDUO_BASE_LIBRARY}
	Threads::Threads
	)
