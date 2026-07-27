cmake_minimum_required(VERSION 3.16)

project(my_muduo_http LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(MYSQLCLIENT REQUIRED IMPORTED_TARGET mysqlclient)
pkg_check_modules(SODIUM REQUIRED IMPORTED_TARGET libsodium)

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
	src/http/Middleware.cpp
	src/http/SecurityHeadersMiddleware.cpp
	src/db/MySqlConnection.cpp
	src/db/UserRepository.cpp
	src/security/PasswordHasher.cpp
	)

target_include_directories(my_http_server PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/include
	${MUDUO_INCLUDE_DIR}
	)

target_link_libraries(my_http_server PRIVATE
	${MUDUO_NET_LIBRARY}
	${MUDUO_BASE_LIBRARY}
	Threads::Threads
	PkgConfig::MYSQLCLIENT
	PkgConfig::SODIUM
	)

add_executable(password_hasher_test
	tests/PasswordHasherTest.cpp
	src/security/PasswordHasher.cpp
	)

target_include_directories(password_hasher_test PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/include
	)

target_link_libraries(password_hasher_test PRIVATE
	PkgConfig::SODIUM
	)

add_executable(middleware_test
	tests/MiddlewareTest.cpp
	src/http/Middleware.cpp
	)

target_include_directories(middleware_test PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/include
	)
