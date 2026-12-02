#include "obstacle_classifier.hpp"
#include "utils.hpp"

namespace a11y {

ObstacleClassifier::ObstacleClassifier() {
    categories_ = {
        {"O01", "通行净宽不足", "通行类", "门洞、通道、坡道等可通行净宽小于规范要求，导致轮椅、助行器无法通过或需侧身通过。", "↔"},
        {"O02", "地面高差", "高差类", "门槛、台阶、地面接缝形成超过15mm的高差且未做坡化处理，形成通行阻断或绊倒风险。", "⬆"},
        {"O03", "坡道坡度超标", "坡面类", "坡道高差与水平长度之比大于1:12，独立使用轮椅难以安全上行。", "◢"},
        {"O04", "回转空间不足", "空间尺度类", "走廊尽端、电梯厅或卫生间门口缺少直径1.50m的圆形回转空间，轮椅无法掉头。", "◎"},
        {"O05", "占用堵塞", "占用类", "杂物、垃圾箱、违规停放车辆、临时展架等占用无障碍通道或回转区，属可立即整改的管理类问题。", "⚠"},
        {"O06", "扶手缺失或高度不当", "安全辅助类", "坡道/台阶扶手缺失、仅单侧设置或高度不在0.85m～0.90m范围内。", "∥"},
        {"O07", "卫生间尺度不足", "空间尺度类", "无障碍卫生间单间净宽/净深低于1.80m×1.40m，轮椅无法进入或完成侧向转移。", "▦"},
        {"O08", "垂直交通不便", "设施类", "电梯轿厢尺寸、按钮高度或盲文标识不满足无障碍要求，影响轮椅用户垂直通行。", "⇅"},
    };
}

const ObstacleCategory* ObstacleClassifier::find(const std::string& id) const {
    for (const auto& c : categories_) {
        if (c.id == id) return &c;
    }
    return nullptr;
}

std::string ObstacleClassifier::classify(const std::string& label, const std::string& metricKey) const {
    static const std::map<std::string, std::string> byMetric = {
        {"ramp_gradient", "O03"},
        {"ramp_landing_depth", "O03"},
        {"ramp_width", "O01"},
        {"door_clear_width", "O01"},
        {"corridor_width", "O01"},
        {"threshold_height", "O02"},
        {"turning_diameter", "O04"},
        {"passage_occupancy", "O05"},
        {"handrail_height", "O06"},
        {"restroom_clear_width", "O07"},
        {"restroom_clear_depth", "O07"},
        {"elevator_width", "O08"},
    };
    auto it = byMetric.find(metricKey);
    if (it != byMetric.end()) return it->second;

    std::string l = label;
    if (l.find("坡") != std::string::npos && (l.find("度") != std::string::npos || l.find("平台") != std::string::npos)) return "O03";
    if (l.find("垃圾") != std::string::npos || l.find("杂物") != std::string::npos ||
        l.find("占用") != std::string::npos || l.find("堵塞") != std::string::npos ||
        l.find("车辆") != std::string::npos || l.find("阻挡") != std::string::npos) return "O05";
    if (l.find("回转") != std::string::npos || l.find("掉头") != std::string::npos) return "O04";
    if (l.find("卫生间") != std::string::npos || l.find("厕所") != std::string::npos) return "O07";
    if (l.find("扶手") != std::string::npos) return "O06";
    if (l.find("门槛") != std::string::npos || l.find("台阶") != std::string::npos || l.find("高差") != std::string::npos) return "O02";
    if (l.find("门") != std::string::npos || l.find("通道") != std::string::npos || l.find("净宽") != std::string::npos) return "O01";
    if (l.find("电梯") != std::string::npos) return "O08";
    return "O01";
}

mjson::Json ObstacleClassifier::toJson() const {
    mjson::Json arr = mjson::Json::array();
    for (const auto& c : categories_) {
        mjson::Json j = mjson::Json::object();
        j["id"] = c.id;
        j["name"] = c.name;
        j["domain"] = c.domain;
        j["definition"] = c.definition;
        j["icon"] = c.icon;
        arr.push_back(j);
    }
    return arr;
}

} // namespace a11y
