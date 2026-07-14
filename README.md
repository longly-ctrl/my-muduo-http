# my-muduo-http

基于Muduo 从零实现轻量HTTP/1.1 服务框架

## 实现HTTP核心链路：

```text
TCP字节流
->HTTP 请求解析
->HttpRequest
->Router
->HttpResponse
TCP 响应
