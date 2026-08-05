# my-muduo-http

基于 Muduo 从零实现的轻量级 HTTP/1.1 服务框架。项目以“理解网络请求从 TCP 字节流到业务响应的完整生命周期”为目标，逐步实现请求解析、路由、中间件、静态文件、Cookie/Session、MySQL 用户查询、密码校验和并发连接池。

> 当前状态：HTTP 主链路、认证与数据库连接池已经实现；HTTPS 尚处于依赖接入和设计阶段。当前响应固定使用 `Connection: close`，因此暂不宣称完整支持 HTTP/1.1 的全部能力。

## 核心能力

- 基于 Muduo `TcpServer + EventLoop` 的事件驱动网络服务器
- 支持 TCP 半包的增量 HTTP 请求解析状态机
- HTTP/1.1 请求行、请求头和 `Content-Length` 请求体解析
- 精确路由与 `:param` 动态路由
- 区分 `404 Not Found` 与 `405 Method Not Allowed`
- 洋葱模型中间件链与 `next()` 重入保护
- 请求日志、安全响应头和异常转换
- URL 编码表单、Cookie 与内存 Session 认证
- MySQL C API 连接封装和预处理查询
- libsodium 密码哈希与校验
- 基于 RAII、互斥锁和条件变量的数据库连接池
- 4 个 Muduo IO 工作线程与线程局部密码校验器
- 单元测试、并发测试和需要真实 MySQL 的集成测试

## 请求链路

```text
客户端
  -> Muduo TcpServer
  -> 每连接 HttpContext
  -> HttpRequest
  -> MiddlewareChain
  -> Router
  -> 路由处理器
  -> Session / MySQL / 静态文件
  -> HttpResponse::serialize()
  -> TcpConnection::send()
```

更详细的职责、并发模型和设计取舍见 [架构设计文档](docs/DESIGN.md)。

环境安装、数据库准备、构建、接口调用和测试命令见 [开发技术文档](docs/TECHNICAL.md)。

## 目录结构

```text
include/
  db/          MySQL 连接、连接池和用户仓储接口
  http/        HTTP 请求、响应、解析、路由、中间件和 Session
  security/    密码哈希接口
src/
  db/          数据访问实现
  http/        HTTP 框架实现
  security/    libsodium 密码实现
  main.cpp     依赖组装、路由注册和 Muduo 回调
tests/         单元测试、并发测试和数据库集成测试
static/        静态资源目录
```

## 快速构建

```bash
cd /home/long/code/my_muduo_http
cmake -S . -B build
cmake --build build -j
```

运行服务器前设置数据库密码：

```bash
read -s -p "MySQL password: " MYHTTP_DB_PASSWORD
printf '\n'
export MYHTTP_DB_PASSWORD
./build/my_http_server
```

默认监听：

```text
http://0.0.0.0:8081
```

基本检查：

```bash
curl --noproxy '*' -i http://127.0.0.1:8081/hello
```

## 已注册接口

| 方法 | 路径 | 说明 | 主要状态码 |
|---|---|---|---|
| GET | `/hello` | 健康检查和最小响应 | 200 |
| GET | `/session/new` | 创建演示 Session | 200/500 |
| POST | `/login` | URL 编码表单登录 | 200/400/401/415/500/503 |
| GET | `/me` | 返回当前认证用户 | 200/401/500 |
| POST | `/logout` | 删除 Session 并清除 Cookie | 200 |
| POST | `/echo` | 返回请求体 | 200 |
| GET | `/users/:id` | 动态路由参数演示 | 200 |
| GET | `/static/:file` | 返回单层静态文件 | 200/403/404 |

## 当前限制

- 不支持 `Transfer-Encoding: chunked`
- 不支持持久连接和 HTTP 流水线，响应固定关闭连接
- 暂无请求行、请求头和请求体大小上限
- Session 仅保存在内存中，没有过期时间
- 静态文件路由只支持一个文件名片段，不支持子目录
- 连接池尚未实现断线检测和自动重连
- HTTPS/TLS 尚未完成

## 学习重点

这个项目重点展示以下 C++ 后端能力：

- Reactor 与事件循环
- TCP 字节流和增量状态机
- RAII、移动语义和资源所有权
- 中间件责任链
- 预处理语句和密码安全
- `mutex`、`condition_variable`、`thread_local` 与并发资源池


