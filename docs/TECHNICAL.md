# my-muduo-http 开发与运行技术文档

## 1. 支持环境

当前开发环境：

```text
Ubuntu 22.04
C++17
CMake >= 3.16
Muduo 安装前缀：/usr/local
MySQL 8.0
libsodium
pthread / Threads::Threads
```

HTTPS 尚未进入当前构建；后续阶段会增加 OpenSSL 开发包和 `OpenSSL::SSL`、`OpenSSL::Crypto`。

## 2. 依赖安装

系统依赖可按实际环境安装：

```bash
sudo apt update
sudo apt install \
    build-essential \
    cmake \
    pkg-config \
    default-libmysqlclient-dev \
    libsodium-dev
```

Muduo 需要提前安装，并确保以下文件能够被 CMake 找到：

```text
/usr/local/include/muduo/net/TcpServer.h
/usr/local/lib/libmuduo_net.so 或 libmuduo_net.a
/usr/local/lib/libmuduo_base.so 或 libmuduo_base.a
```

检查依赖：

```bash
pkg-config --modversion mysqlclient
pkg-config --modversion libsodium
ldconfig -p | grep muduo
```

## 3. 数据库约定

程序默认配置：

```text
host     = 127.0.0.1
port     = 3306
user     = myhttp_app
database = my_http
poolSize = 4
```

数据库密码必须通过环境变量提供：

```text
MYHTTP_DB_PASSWORD
```

`UserRepository` 当前要求 `users` 表至少提供：

| 字段 | 语义 |
|---|---|
| `id` | 无符号用户主键 |
| `username` | 唯一用户名 |
| `password_hash` | libsodium 编码后的密码哈希字符串 |

参考表结构：

```sql
CREATE DATABASE IF NOT EXISTS my_http
    CHARACTER SET utf8mb4
    COLLATE utf8mb4_unicode_ci;

USE my_http;

CREATE TABLE IF NOT EXISTS users (
    id BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
    username VARCHAR(255) NOT NULL,
    password_hash VARCHAR(255) NOT NULL,
    PRIMARY KEY (id),
    UNIQUE KEY uk_users_username (username)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
```

不要把数据库 root 账户用于应用程序。`myhttp_app` 只需要当前业务所需的最小权限。

## 4. 构建

在项目根目录执行：

```bash
cd /home/long/code/my_muduo_http
cmake -S . -B build
cmake --build build -j
```

只构建服务器：

```bash
cmake --build build --target my_http_server
```

如果 CMake 找不到 Muduo，可以显式设置前缀：

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH=/usr/local
```

## 5. 启动

安全读取数据库密码：

```bash
read -s -p "MySQL password: " MYHTTP_DB_PASSWORD
printf '\n'
export MYHTTP_DB_PASSWORD
```

启动：

```bash
./build/my_http_server
```

预期初始化日志包含：

```text
database connection pool initialized: total=4, idle=4
```

服务器监听端口：

```text
8081
```

停止后清除变量：

```bash
unset MYHTTP_DB_PASSWORD
```

## 6. 接口调用

所有本机示例都使用 `--noproxy '*'`，防止代理软件把回环地址请求转发到代理服务器。

### 6.1 Hello

```bash
curl --noproxy '*' -i \
    http://127.0.0.1:8081/hello
```

预期：

```text
HTTP/1.1 200 OK
hello muduo
```

### 6.2 Echo

```bash
curl --noproxy '*' -i \
    -X POST http://127.0.0.1:8081/echo \
    --data 'hello'
```

### 6.3 动态路由

```bash
curl --noproxy '*' -i \
    http://127.0.0.1:8081/users/42
```

预期响应体：

```text
user id = 42
```

方法错误：

```bash
curl --noproxy '*' -i \
    -X POST http://127.0.0.1:8081/users/42
```

预期 `405`，并包含：

```text
Allow: GET
```

### 6.4 静态文件

```bash
curl --noproxy '*' -i \
    http://127.0.0.1:8081/static/index.html
```

静态文件必须位于项目的 `static/` 目录。

### 6.5 登录

```bash
curl --noproxy '*' -i \
    -c cookies.txt \
    -X POST http://127.0.0.1:8081/login \
    -H 'Content-Type: application/x-www-form-urlencoded' \
    --data-urlencode 'username=你的用户名' \
    --data-urlencode 'password=你的密码'
```

成功响应包含：

```text
HTTP/1.1 200 OK
Set-Cookie: session_id=...; Path=/; HttpOnly; SameSite=Lax
```

### 6.6 当前用户

```bash
curl --noproxy '*' -i \
    -b cookies.txt \
    http://127.0.0.1:8081/me
```

没有合法 Cookie 时应返回 `401 Unauthorized`。

### 6.7 登出

```bash
curl --noproxy '*' -i \
    -b cookies.txt \
    -X POST http://127.0.0.1:8081/logout
```

服务器会删除 Session，并发送 `Max-Age=0` 清除浏览器 Cookie。

## 7. 测试

### 7.1 普通测试

```bash
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
```

当前已通过 `add_test()` 注册的测试包括：

```text
exception_middleware_test
middleware_next_guard_test
middleware_short_circuit_test
authentication_middleware_test
session_manager_concurrency_test
```

`password_hasher_test` 和 `middleware_test` 当前只是构建目标，应直接运行：

```bash
./build/password_hasher_test
./build/middleware_test
```

建议后续为它们补上 `add_test()`，让一次 `ctest` 覆盖全部普通测试。

### 7.2 MySQL 集成测试

数据库测试默认不注册到 CTest。启用：

```bash
cmake -S . -B build -DMYHTTP_ENABLE_DB_TESTS=ON
cmake --build build --target mysql_connection_pool_test
```

设置密码后运行：

```bash
export MYHTTP_DB_PASSWORD
ctest --test-dir build \
    -R '^mysql_connection_pool_test$' \
    --output-on-failure
```

### 7.3 并发登录检查

先启动服务器，再在另一个终端设置真实登录信息：

```bash
export LOGIN_USERNAME='你的用户名'
read -s -p "Login password: " LOGIN_PASSWORD
printf '\n'
export LOGIN_PASSWORD
```

并发4、总计20次：

```bash
seq 1 20 |
xargs -P 4 -I{} sh -c '
curl --noproxy "*" \
    -sS -o /dev/null -w "%{http_code}\n" \
    -X POST http://127.0.0.1:8081/login \
    -H "Content-Type: application/x-www-form-urlencoded" \
    --data-urlencode "username=$LOGIN_USERNAME" \
    --data-urlencode "password=$LOGIN_PASSWORD"
' |
sort |
uniq -c
```

正确凭据的理想结果：

```text
20 200
```

## 8. 状态码速查

| 状态码 | 当前含义 |
|---|---|
| 200 | 请求成功 |
| 400 | 请求行、请求头、表单或字段非法 |
| 401 | 未认证或用户名/密码错误 |
| 403 | 静态文件名不安全 |
| 404 | 路由或静态文件不存在 |
| 405 | 路径存在但 HTTP 方法错误 |
| 415 | `/login` 不是 URL 编码表单 |
| 500 | 未处理异常、数据库或密码组件错误 |
| 503 | 等待数据库连接超时 |

## 9. 故障排查

### 9.1 `MYHTTP_DB_PASSWORD environment variable is not set`

当前终端没有导出数据库密码。重新执行 `read` 和 `export`。

### 9.2 服务器启动失败并提示数据库连接错误

检查：

```bash
systemctl is-active mysql
mysql -u myhttp_app -p -h 127.0.0.1 my_http
```

确认账户、密码、数据库名称、监听地址和权限一致。

### 9.3 `curl` 返回 502

先绕过代理：

```bash
curl --noproxy '*' ...
```

再检查监听状态：

```bash
ss -ltnp 'sport = :8081'
```

### 9.4 `/static/index.html` 返回 404

服务器使用相对目录 `static`。必须从项目根目录启动，或者未来将静态目录改为配置项和绝对路径。

### 9.5 `/me` 总是返回 401

确认登录响应包含 `Set-Cookie`，并在下一次请求中使用 `-b cookies.txt` 发送 Cookie。

### 9.6 路径存在却返回 404

同时检查 HTTP 方法。如果路径匹配但方法错误，正确结果应是 `405 + Allow`；若返回 404，重点检查动态路由的 `Allow` 收集逻辑。

## 10. 提交前检查

```bash
git status -sb
git diff --check
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
```

只暂存本次修改的文件，例如：

```bash
git add -- README.md docs/DESIGN.md docs/TECHNICAL.md
```

不要使用 `git add .`，避免把数据库密码、构建目录或临时 Cookie 文件提交到仓库。

## 11. HTTPS阶段说明

当前 `https://127.0.0.1:8081` 不可用。HTTPS 完成至少需要：

```text
OpenSSL CMake依赖
-> 共享 SSL_CTX 的 RAII 封装
-> 证书和私钥加载
-> 每连接 SSL 对象
-> 非阻塞 TLS 握手
-> 密文进入 SSL，明文进入 HttpContext
-> HttpResponse 经 SSL 加密后发送
```

仅仅链接 `libssl` 和 `libcrypto` 不代表 HTTPS 已经实现。


