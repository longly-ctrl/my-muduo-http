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
	src/tls/TlsResponseSender.cpp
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

add_executable(http_header_normalization_test
	tests/HttpHeaderNormalizationTest.cpp
	src/http/HttpContext.cpp
	src/http/HttpRequestParser.cpp
	)
target_include_directories(http_header_normalization_test PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/include
	${MUDUO_INCLUDE_DIR}
	)
target_link_libraries(http_header_normalization_test PRIVATE
	${MUDUO_NET_LIBRARY}
	${MUDUO_BASE_LIBRARY}
	Threads::Threads
	)
add_test(
	NAME http_header_normalization_test
	COMMAND http_header_normalization_test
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

add_executable(tls_round_trip_test
	tests/TlsRoundTripTest.cpp
	src/http/HttpContext.cpp
	src/http/HttpRequestParser.cpp
	src/tls/TlsContext.cpp
	src/tls/TlsSession.cpp
	src/tls/TlsConnectionState.cpp
	)
target_include_directories(tls_round_trip_test PRIVATE
	${PROJECT_SOURCE_DIR}/include
	)
target_link_libraries(tls_round_trip_test PRIVATE
	muduo_net
	muduo_base
	OpenSSL::SSL
	OpenSSL::Crypto
	Threads::Threads
	)
#查找openssl命令行程序，找用于生成测试证书的openssl可执行程序
find_program(
	OPENSSL_EXECUTABLE #保存查找结果
	NAMES openssl
	REQUIRED
	)
add_test(
	NAME tls_round_trip_test
	COMMAND
		${CMAKE_COMMAND}

		#$<TARGET_FILE:...> 会在构建后展开成测试程序的绝对路径
		"-DTEST_EXECUTABLE=$<TARGET_FILE:tls_round_trip_test>"

		#把openssl可执行程序交给测试脚本
		"-DOPENSSL_EXECUTABLE=${OPENSSL_EXECUTABLE}"

		#临时证书只生成在build/tls-round-trip-test中
		"-DTEST_WORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/tls-round-trip-test"

		#使用-P运行CMake脚本
		-P
		"${CMAKE_CURRENT_SOURCE_DIR}/tests/RunTlsRoundTripTest.cmake"
)

#如果测试超过15s未结束，CTest主动终止，能发现TLS握手死循环或SSL_write零进度循环
set_tests_properties(
	tls_round_trip_test
	PROPERTIES
		TIMEOUT 15
)
