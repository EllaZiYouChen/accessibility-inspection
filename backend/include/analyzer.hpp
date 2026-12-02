#pragma once
// 分析引擎：视觉识别结果 + 规范知识库 -> 隐患清单 + 整改建议 + 评分
#include "knowledge_base.hpp"
#include "models.hpp"
#include "obstacle_classifier.hpp"
#include <string>
#include <vector>

namespace a11y {

struct AnalysisOutput {
    int score = 0;
    std::string summary;
    std::vector<Issue> issues;
};

class Analyzer {
public:
    explicit Analyzer(const ObstacleClassifier& classifier) : classifier_(classifier) {}

    AnalysisOutput analyze(const VisionResult& vision,
                           const std::vector<KnowledgeRule>& rules,
                           const Inspection& context) const;

private:
    const ObstacleClassifier& classifier_;
};

} // namespace a11y
