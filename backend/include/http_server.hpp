#pragma once
// 跨平台简易 HTTP 服务器（仅标准库 + 套接字），支持 GET/POST/PATCH
#include <functional>
#include <map>
#include <memory>
#include <string>

namespace a11y {

struct HttpRequest {
    std::string method;
    std::string path;
    std::string query;
    std::string body;
    std::string clientIp;
    std::map<std::string, std::string> headers;

    std::string header(const std::string& name) const;
};

struct HttpResponse {
    int status = 200;
    std::string body;
    std::string contentType = "application/json; charset=utf-8";
    std::map<std::string, std::string> headers;

    static HttpResponse json(int status, const std::string& jsonBody);
    static HttpResponse binary(int status, const std::string& bytes, const std::string& contentType);
    static HttpResponse text(int status, const std::string& text);
};

using RequestHandler = std::function<HttpResponse(const HttpRequest&)>;

class HttpServer {
public:
    HttpServer(std::string host, int port, RequestHandler handler);
    ~HttpServer();

    bool start();          // 阻塞运行
    void stop();

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace a11y
