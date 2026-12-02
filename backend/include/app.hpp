#pragma once
// 业务应用层：负责路由分发、配置加载与业务编排
#include "analyzer.hpp"
#include "http_server.hpp"
#include "knowledge_base.hpp"
#include "obstacle_classifier.hpp"
#include "storage.hpp"
#include "vision_api.hpp"
#include <memory>
#include <string>

namespace a11y {

class App {
public:
    App(const std::string& baseDir, int port);
    HttpResponse handle(const HttpRequest& req);
    int port() const { return port_; }
    std::string baseDir() const { return baseDir_; }

private:
    HttpResponse handleGet(const HttpRequest& req);
    HttpResponse handlePost(const HttpRequest& req);
    HttpResponse handlePatch(const HttpRequest& req);

    std::string baseDir_;
    int port_;
    KnowledgeBase knowledge_;
    ObstacleClassifier classifier_;
    Storage storage_;
    std::unique_ptr<VisionApi> vision_;
    Analyzer analyzer_;
    std::string visionMode_;
    std::string visionModel_;
};

} // namespace a11y
