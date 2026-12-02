#pragma once
// 视觉大模型接口：真实 HTTP API 预留 + 本地 Mock 实现
#include "models.hpp"
#include <string>

namespace a11y {

class VisionApi {
public:
    virtual ~VisionApi() = default;
    virtual VisionResult recognize(const std::string& imageBase64,
                                   const std::string& fileName,
                                   const std::string& sceneType,
                                   const std::vector<KnowledgeRule>& rules) = 0;
    virtual std::string name() const = 0;
};

// 本地模拟：无需密钥即可跑通识别→归类→整改建议全流程
class MockVisionApi : public VisionApi {
public:
    VisionResult recognize(const std::string& imageBase64,
                           const std::string& fileName,
                           const std::string& sceneType,
                           const std::vector<KnowledgeRule>& rules) override;
    std::string name() const override { return "mock"; }
};

// 真实视觉大模型 HTTP 接口（OpenAI 兼容 / 自定义 JSON 协议）
// 配置：endpoint、apiKey、model；请求体为 {"model":..,"messages":[..],"image":..}
// 响应期望 {"detections":[{label,metricKey,measuredValue,unit,confidence,box}],"text":..}
class HttpVisionApi : public VisionApi {
public:
    HttpVisionApi(std::string endpoint, std::string apiKey, std::string model)
        : endpoint_(std::move(endpoint)), apiKey_(std::move(apiKey)), model_(std::move(model)) {}

    VisionResult recognize(const std::string& imageBase64,
                           const std::string& fileName,
                           const std::string& sceneType,
                           const std::vector<KnowledgeRule>& rules) override;
    std::string name() const override { return "http"; }

private:
    std::string endpoint_;
    std::string apiKey_;
    std::string model_;
};

// 工厂：根据配置选择 Mock 或 HTTP 实现
class VisionApiFactory {
public:
    static VisionApi* create(const std::string& mode,
                             const std::string& endpoint,
                             const std::string& apiKey,
                             const std::string& model);
};

} // namespace a11y
