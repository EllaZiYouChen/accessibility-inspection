#include "knowledge_base.hpp"
#include "utils.hpp"
#include <fstream>

namespace a11y {

void KnowledgeBase::useDefaults() { rules_ = defaultRules(); }

bool KnowledgeBase::load(const std::string& path) {
    if (!utils::fileExists(path)) {
        useDefaults();
        return false;
    }
    std::string text = utils::readFile(path);
    if (text.empty()) {
        useDefaults();
        return false;
    }
    try {
        mjson::Json root = mjson::Json::parse(text);
        const auto& arr = root.has("rules") ? root["rules"].asArray()
                                             : (root.isArray() ? root.asArray() : std::vector<mjson::Json>());
        if (arr.empty()) {
            useDefaults();
            return false;
        }
        std::vector<KnowledgeRule> parsed;
        for (const auto& item : arr) {
            KnowledgeRule r;
            r.id = item.getString("id");
            r.category = item.getString("category");
            r.name = item.getString("name");
            r.observation = item.getString("observation");
            r.standard = item.getString("standard");
            r.source = item.getString("source");
            r.metricKey = item.getString("metricKey");
            r.comparison = item.getString("comparison", "lte");
            r.threshold = item.getNumber("threshold");
            r.unit = item.getString("unit");
            r.severity = item.getString("severity", "medium");
            r.suggestion = item.getString("suggestion");
            r.obstacleType = item.getString("obstacleType");
            if (!r.metricKey.empty()) parsed.push_back(r);
        }
        rules_ = parsed.empty() ? defaultRules() : parsed;
        return true;
    } catch (...) {
        useDefaults();
        return false;
    }
}

const KnowledgeRule* KnowledgeBase::findByMetric(const std::string& metricKey) const {
    for (const auto& r : rules_) {
        if (r.metricKey == metricKey) return &r;
    }
    return nullptr;
}

std::vector<KnowledgeRule> KnowledgeBase::byCategory(const std::string& category) const {
    std::vector<KnowledgeRule> result;
    for (const auto& r : rules_) {
        if (r.category == category) result.push_back(r);
    }
    return result;
}

mjson::Json KnowledgeBase::toJson() const {
    mjson::Json root = mjson::Json::object();
    root["total"] = static_cast<int>(rules_.size());
    root["source"] = "GB 50763-2012《无障碍设计规范》及常用工程实践（演示版，请以最新正式规范为准）";
    mjson::Json arr = mjson::Json::array();
    for (const auto& r : rules_) {
        mjson::Json j = mjson::Json::object();
        j["id"] = r.id;
        j["category"] = r.category;
        j["name"] = r.name;
        j["observation"] = r.observation;
        j["standard"] = r.standard;
        j["source"] = r.source;
        j["metricKey"] = r.metricKey;
        j["comparison"] = r.comparison;
        j["threshold"] = r.threshold;
        j["unit"] = r.unit;
        j["severity"] = r.severity;
        j["suggestion"] = r.suggestion;
        j["obstacleType"] = r.obstacleType;
        arr.push_back(j);
    }
    root["rules"] = arr;
    return root;
}

std::vector<KnowledgeRule> KnowledgeBase::defaultRules() {
    std::vector<KnowledgeRule> r;
    r.push_back({"R01", "坡道", "坡道坡度",
        "观察坡道起点、终点与水平投影长度，估算高差与水平长度之比",
        "坡道坡度不应大于1:12（高:水平）；困难地段不大于1:8并须设扶手",
        "GB 50763-2012 3.4.4", "ramp_gradient", "lte", 0.0833, "高:水平", "high",
        "按每升高1.00m配置不少于12.00m水平长度；条件受限时分坡段设置，每段高差≤0.75m、中间设≥1.50m×1.50m休息平台。", "坡道坡度超标"});

    r.push_back({"R02", "坡道", "坡道净宽",
        "观察坡道两侧扶手或挡墙之间的可通行净宽",
        "无障碍坡道净宽不应小于1.20m",
        "GB 50763-2012 3.4.4", "ramp_width", "gte", 1.20, "m", "medium",
        "将坡道通行净宽拓宽至≥1.20m；两侧固定物不得侵入通行带。", "通行净宽不足"});

    r.push_back({"R03", "出入口", "门洞净宽",
        "观察门扇完全开启后门框之间的净通行宽度",
        "无障碍门洞净宽不应小于0.80m",
        "GB 50763-2012 3.5.7", "door_clear_width", "gte", 0.80, "m", "high",
        "门洞净宽改造至≥0.80m；采用平移门或外开门，避免门槛占用净宽。", "通行净宽不足"});

    r.push_back({"R04", "出入口", "门槛高差",
        "观察门口地面是否存在台阶、门槛及高差",
        "门槛高度不应大于15mm，且应做坡化或平整处理",
        "GB 50763-2012 3.5.7", "threshold_height", "lte", 0.015, "m", "high",
        "移除门槛或将高差控制在≤0.015m；无法移除时用1:12缓坡过渡，坡面做防滑处理。", "地面高差"});

    r.push_back({"R05", "通道", "轮椅回转直径",
        "观察走廊尽头、电梯厅、卫生间门口是否有直径1.50m的无障碍圆形回转空间",
        "轮椅回转直径不应小于1.50m",
        "GB 50763-2012 3.2.4", "turning_diameter", "gte", 1.50, "m", "high",
        "清空并标记直径≥1.50m的轮椅回转区；不可摆放垃圾桶、展架、停用设备等。", "回转空间不足"});

    r.push_back({"R06", "通道", "通道净宽",
        "观察通道两侧固定障碍物之间的最窄通行宽度",
        "单人无障碍通道净宽不应小于1.20m",
        "GB 50763-2012 3.2.4", "corridor_width", "gte", 1.20, "m", "medium",
        "保证通道净宽≥1.20m；将杂物、占用物移至专用存放区，必要时拓宽隔断。", "通行净宽不足"});

    r.push_back({"R07", "卫生间", "无障碍卫生间净宽",
        "观察无障碍厕所单间的横向净尺寸",
        "无障碍厕所单间净宽不应小于1.80m",
        "GB 50763-2012 3.9.2", "restroom_clear_width", "gte", 1.80, "m", "medium",
        "单间净宽按≥1.80m设置；调整隔断位置或合并相邻普通厕位。", "卫生间尺度不足"});

    r.push_back({"R08", "卫生间", "无障碍卫生间净深",
        "观察无障碍厕所单间的进深尺寸及轮椅进入后的操作空间",
        "无障碍厕所单间净深不应小于1.40m",
        "GB 50763-2012 3.9.2", "restroom_clear_depth", "gte", 1.40, "m", "medium",
        "单间净深按≥1.40m设置；洗手盆与坐便器间保留轮椅侧向转移空间。", "卫生间尺度不足"});

    r.push_back({"R09", "扶手", "坡道扶手高度",
        "观察坡道双侧扶手的上层扶手面距地面高度",
        "坡道扶手高度宜为0.85m～0.90m，应设双层扶手",
        "GB 50763-2012 3.4.7", "handrail_height", "gte", 0.85, "m", "low",
        "将上层扶手调整至0.85m～0.90m，并增设0.65m下层扶手。", "扶手缺失或高度不当"});

    r.push_back({"R10", "垂直交通", "电梯轿厢净宽",
        "观察无障碍电梯轿厢内净宽度",
        "无障碍电梯轿厢净宽不应小于1.40m",
        "GB 50763-2012 3.7.2", "elevator_width", "gte", 1.40, "m", "medium",
        "选用净宽≥1.40m的轿厢；轿厢内壁设0.90m高扶手与盲文按钮。", "垂直交通不便"});

    r.push_back({"R11", "通道", "通道被占用",
        "观察通道、安全出口、轮椅回转区内是否存在杂物、车辆、垃圾箱等占用",
        "无障碍通道与回转区应保持畅通，不应被物体占用",
        "GB 50763-2012 3.2.4 / 管理要求", "passage_occupancy", "lte", 0.10, "占用比例", "high",
        "立即清除占用物，划定禁放区并张贴标识；建立每日巡查机制。", "占用堵塞"});

    r.push_back({"R12", "坡道", "坡道休息平台",
        "观察长坡道中段是否设置平台及其净尺寸",
        "坡道高度超过0.75m时应设深度≥1.50m的休息平台",
        "GB 50763-2012 3.4.4", "ramp_landing_depth", "gte", 1.50, "m", "medium",
        "在坡道每段高差≤0.75m处增设≥1.50m深休息平台，平台坡度≤1:20。", "坡道休息平台缺失"});
    return r;
}

} // namespace a11y
