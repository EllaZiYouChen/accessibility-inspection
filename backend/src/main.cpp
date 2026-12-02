#include "app.hpp"
#include "http_server.hpp"
#include "utils.hpp"
#include <iostream>

#ifdef _WIN32
#include <windows.h>
#endif

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    std::string baseDir = argc > 1 ? argv[1] : ".";
    std::string host = "0.0.0.0";
    int port = 8080;

    std::string configPath = baseDir + "/data/config.json";
    if (utils::fileExists(configPath)) {
        try {
            mjson::Json cfg = mjson::Json::parse(utils::readFile(configPath));
            if (cfg.has("server")) {
                host = cfg["server"].getString("host", host);
                port = static_cast<int>(cfg["server"].getNumber("port", port));
            }
        } catch (...) { /* 使用默认值 */ }
    }

    a11y::App app(baseDir, port);
    a11y::HttpServer server(host, app.port(), [&app](const a11y::HttpRequest& req) {
        return app.handle(req);
    });

    std::cout << "========================================================\n";
    std::cout << "  无障碍设施体检 - C++ 后端服务 v1.0.0\n";
    std::cout << "========================================================\n";
    std::cout << "  监听地址   : http://" << (host == "0.0.0.0" ? "127.0.0.1" : host) << ":" << app.port() << "\n";
    std::cout << "  数据目录   : " << baseDir << "/data\n";
    std::cout << "  健康检查   : GET /api/health\n";
    std::cout << "  拍照体检   : POST /api/inspections\n";
    std::cout << "  问题列表   : GET  /api/issues\n";
    std::cout << "  规范知识库 : GET  /api/knowledge\n";
    std::cout << "  障碍物归类 : GET  /api/obstacles\n";
    std::cout << "  统计看板   : GET  /api/statistics\n";
    std::cout << "  按 Ctrl+C 退出\n";
    std::cout << "========================================================\n" << std::flush;

    if (!server.start()) {
        std::cerr << "服务启动失败，请检查端口是否被占用。\n";
        return 1;
    }
    return 0;
}
