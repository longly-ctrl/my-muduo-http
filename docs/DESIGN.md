# my-muduo-http 架构设计文档

## 1. 文档目的

本文说明 `my-muduo-http` 的设计目标、模块边界、请求生命周期、并发模型、资源所有权、安全策略和演进方向。它回答“系统为什么这样设计”，而不是重复每一行代码。

## 2. 设计目标

### 2.1 当前目标

1. 在 Muduo TCP 网络层上实现清晰、可测试的 HTTP 应用层。
2. 正确处理 TCP 半包，不能假定一次回调收到完整请求。
3. 将网络、协议、路由、公共策略和业务处理分层。
4. 使用 RAII 管理 MySQL 连接、预处理语句和连接租约。
5. 在多线程模式下避免共享 Session、数据库连接和错误状态的数据竞争。
6. 为后续 HTTPS 和更复杂业务保留扩展边界。

### 2.2 非目标与当前边界

当前阶段不追求完整实现 RFC 中的全部 HTTP/1.1 特性，也不定位为可直接暴露到公网的生产级服务器。以下能力暂不在当前完成范围内：

- HTTP/2、HTTP/3
- `Transfer-Encoding: chunked`
- 持久连接、请求流水线和连接空闲超时
- 文件零拷贝、Range 请求和目录索引
- Session 持久化、过期和分布式共享
- MySQL 断线自动恢复
- TLS 握手和加密数据通道

## 3. 总体架构

```mermaid
flowchart TD
    Client[客户端] --> TcpServer[Muduo TcpServer]
    TcpServer --> Context[每连接 HttpContext]
    Context --> Parser[请求行/请求头/请求体状态机]
    Parser --> Request[HttpRequest]
    Request --> Chain[MiddlewareChain]
    Chain --> Security[SecurityHeaders]
    Security --> Logging[RequestLogging]
    Logging --> Exception[ExceptionHandling]
    Exception --> Authentication[Authentication]
    Authentication --> Router[Router]
    Router --> Handler[路由处理器]
    Handler --> Static[StaticFileHandler]
    Handler --> Session[SessionManager]
    Handler --> Pool[MySqlConnectionPool]
    Pool --> Repository[UserRepository]
    Repository --> MySQL[(MySQL)]
    Handler --> Hasher[thread_local PasswordHasher]
    Handler --> Response[HttpResponse]
    Response --> Serialize[serialize]
    Serialize --> Send[TcpConnection::send]
```

## 4. 分层与模块职责

| 层次 | 主要模块 | 职责 |
|---|---|---|
| 网络层 | Muduo `TcpServer`、`EventLoop`、`Buffer` | 接受连接、分发可读事件、发送响应 |
| 协议层 | `HttpContext`、`HttpRequestParser` | 将 TCP 字节流增量解析为请求对象 |
| 表示层 | `HttpRequest`、`HttpResponse` | 表示已解析请求和待发送响应 |
| 调度层 | `MiddlewareChain`、`Router` | 执行公共策略并选择处理器 |
| 功能层 | Cookie、Form、StaticFileHandler | 提供可复用 HTTP 功能 |
| 认证层 | `SessionManager`、`AuthenticationMiddleware` | 建立和验证登录状态 |
| 数据层 | `MySqlConnection`、连接池、`UserRepository` | 管理连接并查询用户 |
| 安全层 | `PasswordHasher` | 生成和验证密码哈希 |
| 组装层 | `main.cpp` | 创建对象、注册路由和连接回调 |

模块之间通过小型 C++ 接口协作，避免路由处理器直接操作 `muduo::net::Buffer` 或裸 `MYSQL*`。

## 5. 请求生命周期

### 5.1 建立连接

`TcpServer` 接受连接后，在连接上下文中保存独立的 `HttpContext`：

```text
连接 A -> HttpContext A
连接 B -> HttpContext B
```

不同连接不会共享解析状态。

### 5.2 增量解析

`HttpContext` 使用以下状态：

```text
kRequestLine -> kHeaders -> kBody -> kGotAll
```

如果 `Buffer` 中的数据不足，解析器保留当前状态并等待下一次消息回调。只有语法非法才返回失败，数据暂时不完整不属于错误。

请求头名称统一转换为 ASCII 小写，后续模块必须使用 `content-type`、`content-length`、`cookie`、`host` 等小写名称查找。

### 5.3 中间件执行

中间件按注册顺序进入，按相反顺序退出：

```text
SecurityHeaders before
  RequestLogging before
    ExceptionHandling before
      Authentication before
        Router
      Authentication after
    ExceptionHandling after
  RequestLogging after
SecurityHeaders after
```

每个中间件可以：

- 调用 `next()` 继续处理；
- 不调用 `next()`，直接生成响应；
- 在 `next()` 前后分别执行逻辑。

`nextCalled` 防止一个中间件重复调用 `next()` 导致处理器执行两次。

### 5.4 路由分发

精确路由使用：

```text
method + '\n' + path
```

动态路由将模式和请求路径按 `/` 分段比较。以 `:` 开头的段被提取到 `HttpRequest::params`。

分发结果明确区分：

- `kHandled`：方法和路径匹配；
- `kMethodNotAllowed`：路径匹配但方法错误，同时生成 `Allow`；
- `kNotFound`：路径不存在。

### 5.5 响应发送

处理器只修改 `HttpResponse`。`serialize()` 统一生成状态行、响应头、`Content-Length` 和响应体。当前固定输出 `Connection: close`，发送后关闭连接。

## 6. 认证设计

### 6.1 登录流程

```mermaid
sequenceDiagram
    participant C as Client
    participant H as Login Handler
    participant P as Connection Pool
    participant R as UserRepository
    participant M as MySQL
    participant S as SessionManager

    C->>H: POST /login form
    H->>H: 校验 Content-Type 和表单字段
    H->>P: acquire(500ms)
    P-->>H: Lease / timeout
    H->>R: 创建请求级 UserRepository
    R->>M: 预处理查询 username
    M-->>R: UserRecord
    H->>H: libsodium 校验密码
    H->>S: createSession(username)
    S-->>H: session_id
    H-->>C: 200 + Set-Cookie
```

设计要点：

- 登录失败统一返回模糊信息，避免泄露“用户名是否存在”。
- 用户查询使用预处理参数，避免拼接 SQL。
- 密码使用 libsodium 专用密码哈希，不保存明文密码。
- Cookie 设置 `HttpOnly` 和 `SameSite=Lax`。
- HTTPS 完成后应增加 `Secure` 属性。

### 6.2 认证流程

`AuthenticationMiddleware` 只保护配置中的路径。它读取 `session_id`，通过 `SessionManager` 找到用户，并写入 `request.authenticatedUser`。路由处理器不再重复解析 Cookie。

### 6.3 登出流程

服务端删除 Session，客户端 Cookie 通过 `Max-Age=0` 失效。这两个动作缺一不可。

## 7. 数据访问设计

### 7.1 连接所有权

`MySqlConnection` 独占一个 `MYSQL*`，禁止复制，析构时关闭连接。

`MySqlConnectionPool` 独占全部连接。请求通过移动型 `Lease` 临时取得其中一条连接。`Lease` 析构时自动归还连接并唤醒一个等待线程。

所有权关系：

```text
MySqlConnectionPool
  owns unique_ptr<MySqlConnection>
       |
       | acquire
       v
Lease owns unique_ptr<MySqlConnection>
       |
       | destructor/release
       v
MySqlConnectionPool
```

### 7.2 仓储边界

`UserRepository` 接收 `MySqlConnection&`，负责把 SQL 结果转换为 `UserRecord`。HTTP 状态码不进入仓储层，MySQL API 也不泄漏到路由层。

### 7.3 结果语义

查询返回：

- `kFound`
- `kNotFound`
- `kError`

这样业务层能够把“用户不存在”映射为 401，把“数据库异常”映射为 500。

## 8. 并发模型

服务器配置 4 个 Muduo IO 工作线程，数据库连接池也配置 4 条连接。

| 共享对象 | 线程安全策略 |
|---|---|
| `Router` | 启动阶段注册，运行阶段只读 |
| `MiddlewareChain` | 启动阶段注册，运行阶段只读 |
| `SessionManager` | `std::mutex` 保护 Session 映射 |
| `MySqlConnectionPool` | `mutex + condition_variable` 保护借还 |
| `MySqlConnection` | 一次只由一个 `Lease` 独占 |
| `PasswordHasher` | 登录线程使用 `thread_local` 实例 |
| `HttpContext` | 每条连接独享 |
| `HttpRequest/HttpResponse` | 每次请求独享 |

`thread_local PasswordHasher` 避免多个线程同时修改同一个 `lastError_`。它也避免用一把全局锁串行化耗时的密码校验。

## 9. 状态码与错误策略

| 场景 | 状态码 |
|---|---|
| 请求语法非法 | 400 |
| 未认证或凭据错误 | 401 |
| 静态文件名不安全 | 403 |
| 路径不存在 | 404 |
| 路径存在但方法不支持 | 405，并返回 `Allow` |
| Content-Type 不支持 | 415 |
| 未处理异常或数据库错误 | 500 |
| 连接池获取超时 | 503 |

错误响应不返回数据库错误、文件系统路径或异常栈等敏感内部信息；详细原因只写服务器日志。

## 10. 安全设计

已实现：

- 密码哈希与随机盐
- SQL 预处理参数
- 64 位十六进制 Session ID，来源为 32 字节内核随机数
- `HttpOnly`、`SameSite=Lax`
- 基本安全响应头
- 静态文件名校验
- 异常统一转 500
- 数据库密码来自环境变量

待实现：

- HTTPS 和 Cookie `Secure`
- CSRF Token
- 登录限流和失败退避
- Session 过期与轮换
- 请求大小限制
- 数据库最小权限文档化
- 敏感日志脱敏

## 11. 已知限制和技术债务

1. `UserRepository` 的密码哈希缓冲区长度必须使用 `unsigned long`，不能把 1021 转成 `unsigned char`。
2. 请求头已转为小写，日志中应查找 `host` 而不是 `Host`。
3. `MySqlConnectionPool::lastError_` 是池级状态，不保证错误与某个并发请求严格绑定；未来可让 `acquire()` 返回带错误码的结果对象。
4. Session 没有过期、容量上限和清理线程。
5. 静态文件路由只接受单层文件名。
6. HTTP 解析器没有大小上限，存在内存消耗风险。
7. `Connection: close` 限制吞吐量，并增加 TCP 建连成本。
8. 数据库连接没有 `mysql_ping()` 健康检查和自动重建。

## 12. 演进路线

建议按以下顺序推进：

1. 修复已知类型和请求头大小写问题。
2. 保证全部测试目标注册到 CTest，并保存一次完整测试基线。
3. 完成 OpenSSL 依赖和 `TlsContext` RAII 封装。
4. 为每条连接建立 TLS 会话并实现非阻塞握手。
5. 增加请求大小限制、Session 过期和登录限流。
6. 评估 keep-alive、工作线程池和数据库断线重连。
7. 在稳定 HTTP 框架之上实现五子棋业务和 WebSocket 通道。


