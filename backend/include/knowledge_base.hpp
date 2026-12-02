#pragma once
// 无障碍规范知识库：内置 GB 50763 等常用条款，可加载外部 JSON 覆盖
#include "models.hpp"
#include <string>
#include <vector>

namespace a11y {

class KnowledgeBase {
public:
    // 加载外部规则文件；文件不存在或解析失败时自动使用内置规则
    bool load(const std::string& path);
    // 使用内置默认规则
    void useDefaults();

    const std::vector<KnowledgeRule>& rules() const { return rules_; }
    const KnowledgeRule* findByMetric(const std::string& metricKey) const;
    std::vector<KnowledgeRule> byCategory(const std::string& category) const;

    mjson::Json toJson() const;

private:
    std::vector<KnowledgeRule> rules_;
    static std::vector<KnowledgeRule> defaultRules();
};

} // namespace a11y
