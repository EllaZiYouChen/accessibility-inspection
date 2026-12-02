#include "http_server.hpp"
#include "json.hpp"
#include "utils.hpp"
#include <atomic>
#include <cctype>
#include <cstring>
#include <map>
#include <thread>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#endif
using SocketHandle = SOCKET;
constexpr SocketHandle kInvalidSocket = INVALID_SOCKET;
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
using SocketHandle = int;
constexpr SocketHandle kInvalidSocket = -1;
#endif

namespace a11y {

std::string HttpRequest::header(const std::string& name) const {
    std::string key = utils::toLower(name);
    auto it = headers.find(key);
    return it == headers.end() ? "" : it->second;
}

HttpResponse HttpResponse::json(int status, const std::string& jsonBody) {
    HttpResponse r;
    r.status = status;
    r.body = jsonBody;
    r.contentType = "application/json; charset=utf-8";
    return r;
}

HttpResponse HttpResponse::binary(int status, const std::string& bytes, const std::string& contentType) {
    HttpResponse r;
    r.status = status;
    r.body = bytes;
    r.contentType = contentType;
    return r;
}

HttpResponse HttpResponse::text(int status, const std::string& textBody) {
    HttpResponse r;
    r.status = status;
    r.body = textBody;
    r.contentType = "text/plain; charset=utf-8";
    return r;
}

namespace {

const char* statusText(int status) {
    switch (status) {
        case 200: return "OK";
        case 201: return "Created";
        case 204: return "No Content";
        case 400: return "Bad Request";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 500: return "Internal Server Error";
        default: return "OK";
    }
}

void closeSocket(SocketHandle fd) {
#ifdef _WIN32
    closesocket(fd);
#else
    close(fd);
#endif
}

bool sendAll(SocketHandle fd, const std::string& data) {
    std::size_t sent = 0;
    while (sent < data.size()) {
#ifdef _WIN32
        int n = send(fd, data.data() + sent, static_cast<int>(data.size() - sent), 0);
        if (n <= 0) return false;
#else
        ssize_t n = send(fd, data.data() + sent, data.size() - sent, 0);
        if (n <= 0) return false;
#endif
        sent += static_cast<std::size_t>(n);
    }
    return true;
}

} // namespace

class HttpServer::Impl {
public:
    Impl(std::string host, int port, RequestHandler handler)
        : host_(std::move(host)), port_(port), handler_(std::move(handler)), running_(false), listenFd_(kInvalidSocket) {}

    ~Impl() { stop(); }

    bool start() {
#ifdef _WIN32
        WSADATA wsa;
        WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
        listenFd_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (listenFd_ == kInvalidSocket) return false;
        int yes = 1;
        setsockopt(listenFd_, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&yes), sizeof(yes));

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(static_cast<unsigned short>(port_));
        inet_pton(AF_INET, host_.c_str(), &addr.sin_addr);
        if (bind(listenFd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) return false;
        if (listen(listenFd_, 64) != 0) return false;

        running_.store(true);
        while (running_.load()) {
            sockaddr_in client{};
#ifdef _WIN32
            int len = sizeof(client);
#else
            socklen_t len = sizeof(client);
#endif
            SocketHandle fd = accept(listenFd_, reinterpret_cast<sockaddr*>(&client), &len);
            if (fd == kInvalidSocket) {
                if (!running_.load()) break;
                continue;
            }
            std::thread([this, fd, client]() { handleClient(fd, client); }).detach();
        }
        return true;
    }

    void stop() {
        running_.store(false);
        if (listenFd_ != kInvalidSocket) {
            closeSocket(listenFd_);
            listenFd_ = kInvalidSocket;
        }
    }

private:
    void handleClient(SocketHandle fd, const sockaddr_in& client) {
        char ipBuf[64] = "unknown";
        inet_ntop(AF_INET, &client.sin_addr, ipBuf, sizeof(ipBuf));
        HttpRequest req;
        req.clientIp = ipBuf;

        std::string raw;
        char buffer[16384];
        const std::size_t maxBody = 64 * 1024 * 1024;
        bool headersDone = false;
        while (!headersDone && raw.size() < maxBody) {
#ifdef _WIN32
            int n = recv(fd, buffer, sizeof(buffer), 0);
#else
            ssize_t n = recv(fd, buffer, sizeof(buffer), 0);
#endif
            if (n <= 0) { closeSocket(fd); return; }
            raw.append(buffer, static_cast<std::size_t>(n));
            std::size_t split = raw.find("\r\n\r\n");
            if (split == std::string::npos) continue;
            headersDone = true;
            std::string head = raw.substr(0, split);
            req.body = raw.substr(split + 4);
            parseHead(head, req);
            std::size_t contentLength = 0;
            auto it = req.headers.find("content-length");
            if (it != req.headers.end()) {
                try { contentLength = std::stoull(it->second); } catch (...) { contentLength = 0; }
            }
            while (req.body.size() < contentLength && req.body.size() < maxBody) {
#ifdef _WIN32
                int m = recv(fd, buffer, sizeof(buffer), 0);
#else
                ssize_t m = recv(fd, buffer, sizeof(buffer), 0);
#endif
                if (m <= 0) break;
                req.body.append(buffer, static_cast<std::size_t>(m));
            }
        }

        HttpResponse res;
        if (req.method == "OPTIONS") {
            res = HttpResponse::json(204, "");
        } else {
            try {
                res = handler_(req);
            } catch (const std::exception& e) {
                mjson::Json err = mjson::Json::object();
                err["error"] = std::string("服务器内部错误：") + e.what();
                res = HttpResponse::json(500, err.dump());
            } catch (...) {
                mjson::Json err = mjson::Json::object();
                err["error"] = "服务器内部错误";
                res = HttpResponse::json(500, err.dump());
            }
        }

        std::string response =
            "HTTP/1.1 " + std::to_string(res.status) + " " + statusText(res.status) + "\r\n"
            "Content-Type: " + res.contentType + "\r\n"
            "Content-Length: " + std::to_string(res.body.size()) + "\r\n"
            "Access-Control-Allow-Origin: *\r\n"
            "Access-Control-Allow-Methods: GET, POST, PATCH, OPTIONS\r\n"
            "Access-Control-Allow-Headers: Content-Type, Authorization\r\n"
            "Cache-Control: no-store\r\n"
            "Connection: close\r\n";
        for (const auto& kv : res.headers) response += kv.first + ": " + kv.second + "\r\n";
        response += "\r\n" + res.body;
        sendAll(fd, response);
        closeSocket(fd);
    }

    static void parseHead(const std::string& head, HttpRequest& req) {
        std::size_t lineEnd = head.find("\r\n");
        std::string requestLine = lineEnd == std::string::npos ? head : head.substr(0, lineEnd);
        auto parts = utils::split(requestLine, ' ');
        if (parts.size() >= 2) {
            req.method = parts[0];
            std::string target = utils::urlDecode(parts[1]);
            std::size_t q = target.find('?');
            if (q == std::string::npos) {
                req.path = target;
            } else {
                req.path = target.substr(0, q);
                req.query = target.substr(q + 1);
            }
        }
        if (lineEnd == std::string::npos) return;
        std::string headerBlock = head.substr(lineEnd + 2);
        auto lines = utils::split(headerBlock, '\n');
        for (auto& line : lines) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            std::size_t colon = line.find(':');
            if (colon == std::string::npos) continue;
            std::string key = utils::toLower(utils::trim(line.substr(0, colon)));
            std::string value = utils::trim(line.substr(colon + 1));
            req.headers[key] = value;
        }
    }

    std::string host_;
    int port_;
    RequestHandler handler_;
    std::atomic<bool> running_;
    SocketHandle listenFd_;
};

HttpServer::HttpServer(std::string host, int port, RequestHandler handler)
    : impl_(new Impl(std::move(host), port, std::move(handler))) {}

HttpServer::~HttpServer() = default;

bool HttpServer::start() { return impl_->start(); }

void HttpServer::stop() { impl_->stop(); }

} // namespace a11y
