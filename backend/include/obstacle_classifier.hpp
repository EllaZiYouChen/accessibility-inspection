#pragma once
// 障碍物归类与界定：把识别标签映射到统一的障碍类型与管理域
#include "models.hpp"
#include <string>
#include <vector>

namespace a11y {

class ObstacleClassifier {
public:
    ObstacleClassifier();
    const std::vector<ObstacleCategory>& categories() const { return categories_; }
    const ObstacleCategory* find(const std::string& id) const;
    // 根据识别标签/度量键推断归类，返回归类 ID
    std::string classify(const std::string& label, const std::string& metricKey) const;
    mjson::Json toJson() const;

private:
    std::vector<ObstacleCategory> categories_;
};

} // namespace a11y
