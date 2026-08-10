cmake_minimum_required(VERSION 3.16)

project(my_muduo_http LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)
find_package(OpenSSL REQUIRED)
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
	src/http/RequestLoggingMiddleware.cpp
	src/http/ExceptionHandlingMiddleware.cpp
	src/http/AuthenticationMiddleware.cpp
	src/db/MySqlConnection.cpp
	src/db/MySqlConnectionPool.cpp
	src/db/UserRepository.cpp
	src/security/PasswordHasher.cpp
	src/tls/TlsContext.cpp
	src/tls/TlsSession.cpp
	src/tls/TlsConnectionState.cpp
	)

target_include_directories(my_http_server PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/include
	${MUDUO_INCLUDE_DIR}
	)

target_link_libraries(my_http_server PRIVATE
	${MUDUO_NET_LIBRARY}
	${MUDUO_BASE_LIBRARY}
	Threads::Threads
	OpenSSL::SSL
	OpenSSL::Crypto
	PkgConfig::MYSQLCLIENT
	PkgConfig::SODIUM
	)

add_executable(tls_context_test
	tests/TlsContextTest.cpp
	src/tls/TlsContext.cpp
	)
target_include_directories(tls_context_test PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/include
	)
target_link_libraries(tls_context_test PRIVATE
	OpenSSL::SSL
	OpenSSL::Crypto
	)
enable_testing()
option(
	MYHTTP_ENABLE_DB_TESTS
	"Enable tests that require a live MYSQL server"
	OFF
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

add_executable(exception_middleware_test
	tests/ExceptionHandlingMiddlewareTest.cpp
	src/http/Middleware.cpp
	src/http/ExceptionHandlingMiddleware.cpp
	src/http/HttpResponse.cpp
	)

target_include_directories(exception_middleware_test PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/include
	)

add_test(
	NAME exception_middleware_test
	COMMAND exception_middleware_test
	)

add_executable(middleware_next_guard_test
	tests/MiddlewareNextGuardTest.cpp
	src/http/Middleware.cpp
	)

target_include_directories(middleware_next_guard_test PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/include
	)
add_test(
	NAME middleware_next_guard_test
	COMMAND middleware_next_guard_test
	)

add_executable(middleware_short_circuit_test
	tests/MiddlewareShortCircuitTest.cpp
	src/http/Middleware.cpp
	src/http/HttpResponse.cpp
	)

target_include_directories(middleware_short_circuit_test PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/include
	)

add_test(
	NAME middleware_short_circuit_test
	COMMAND middleware_short_circuit_test
	)

add_executable(authentication_middleware_test
	tests/AuthenticationMiddlewareTest.cpp
	src/http/Middleware.cpp
	src/http/AuthenticationMiddleware.cpp
	src/http/Cookie.cpp
	src/http/SessionManager.cpp
	src/http/HttpResponse.cpp
	)

target_include_directories(authentication_middleware_test PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/include
	)

add_test(
	NAME authentication_middleware_test
	COMMAND authentication_middleware_test
	)

add_executable(session_manager_concurrency_test
	tests/SessionManagerConcurrencyTest.cpp
	src/http/SessionManager.cpp
	)

target_include_directories(session_manager_concurrency_test PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/include
	)

target_link_libraries(session_manager_concurrency_test PRIVATE
	Threads::Threads
	)

add_test(
	NAME session_manager_concurrency_test
	COMMAND session_manager_concurrency_test
	)

add_executable(mysql_connection_pool_test
	tests/MySqlConnectionPoolTest.cpp
	src/db/MySqlConnection.cpp
	src/db/MySqlConnectionPool.cpp
	)

target_include_directories(mysql_connection_pool_test PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/include
	)

target_link_libraries(mysql_connection_pool_test PRIVATE
	PkgConfig::MYSQLCLIENT
	Threads::Threads
	)

if(MYHTTP_ENABLE_DB_TESTS)
	add_test(
		NAME mysql_connection_pool_test
		COMMAND mysql_connection_pool_test
		)
endif()

add_executable(tls_session_test 
	tests/TlsSessionTest.cpp
	src/tls/TlsContext.cpp
	src/tls/TlsSession.cpp
	)
target_include_directories(tls_session_test PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/include
	)
target_link_libraries(tls_session_test PRIVATE
	OpenSSL::SSL
	OpenSSL::Crypto
	)

add_executable(tls_connection_state_test
	tests/TlsConnectionStateTest.cpp
	src/tls/TlsContext.cpp
	src/tls/TlsSession.cpp
	src/tls/TlsConnectionState.cpp
	src/http/HttpContext.cpp
	src/http/HttpRequestParser.cpp
	)
target_include_directories(tls_connection_state_test PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/include
	${MUDUO_INCLUDE_DIR}
	)
target_link_libraries(tls_connection_state_test PRIVATE
	${MUDUO_NET_LIBRARY}
	${MUDUO_BASE_LIBRARY}
	Threads::Threads
	OpenSSL::SSL
	OpenSSL::Crypto
	)
