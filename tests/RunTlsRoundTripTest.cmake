#检查是否传入TLS测试程序路径
if(NOT DEFINED TEST_EXECUTABLE)
	message(FATAL_ERROR "TEST_EXECUTABLE is not defined")
endif()

#检查是否传入openssl命令路径
if(NOT DEFINED OPENSSL_EXECUTABLE)
	message(FATAL_ERROR "OPENSSL_EXECUTABLE is not defined")
endif()

#检查是否指定临时文件目录
if(NOT DEFINED TEST_WORK_DIR)
	message(FATAL_ERROR "TEST_WORK_DIR is not defined")
endif()

#删除上一次测试遗留临时证书，该目录位于build(-B build 构建目录是当前目录下的build)内，不会删除源代码
file(REMOVE_RECURSE "${TEST_WORK_DIR}")

#创建本次测试使用的临时目录
file(MAKE_DIRECTORY "${TEST_WORK_DIR}")

#定义临时证书和私钥位置
set(TEST_CERTIFICATE "${TEST_WORK_DIR}/server.crt")
set(TEST_PRIVATE_KEY "${TEST_WORK_DIR}/server.key")

#调用openssl, 生成有效期一天的自签名证书
execute_process(
	COMMAND
		"${OPENSSL_EXECUTABLE}"
		req
		-x509
		-newkey rsa:2048
		-sha256
		-nodes
		-keyout "${TEST_PRIVATE_KEY}"
		-out "${TEST_CERTIFICATE}"
		-days 1
		-subj "/CN=localhost"
	RESULT_VARIABLE CERTIFICATE_RESULT
	OUTPUT_VARIABLE CERTIFICATE_OUTPUT
	ERROR_VARIABLE CERTIFICATE_ERROR
	)
#openssl返回值不是0,说明证书生成失败
if(NOT CERTIFICATE_RESULT EQUAL 0)
	message(FATAL_ERROR
		"temporary certificate generation failed:\n"
		"${CERTIFICATE_ERROR}"
		)
endif()

#使用证书运行TLS往返测试程序
execute_process(
	COMMAND
		"${TEST_EXECUTABLE}"
		"${TEST_CERTIFICATE}"
		"${TEST_PRIVATE_KEY}"
	RESULT_VARIABLE TEST_RESULT
	OUTPUT_VARIABLE TEST_OUTPUT
	ERROR_VARIABLE TEST_ERROR
	)

#显示测试程序标准输出
message("${TEST_OUTPUT}")

#测试程序返回非0,CTest应当判定本次测试失败
if(NOT TEST_RESULT EQUAL 0)
	message(FATAL_ERROR
		"TLS round-trip test failed:\n"
		"${TEST_ERROR}"
		)
endif()
