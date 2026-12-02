#include "storage.hpp"
#include "utils.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>

namespace a11y {

namespace {
double haversine(double lat1, double lng1, double lat2, double lng2) {
    const double pi = 3.14159265358979323846;
    const double r = 6371.0;
    double dLat = (lat2 - lat1) * pi / 180.0;
    double dLng = (lng2 - lng1) * pi / 180.0;
    double a = std::sin(dLat / 2) * std::sin(dLat / 2) +
               std::cos(lat1 * pi / 180.0) * std::cos(lat2 * pi / 180.0) *
               std::sin(dLng / 2) * std::sin(dLng / 2);
    return 2 * r * std::asin(std::sqrt(std::min(1.0, a)));
}
}

Storage::Storage(std::string dataDir) : dataDir_(std::move(dataDir)) {}

bool Storage::load() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::string path = dataDir_ + "/store.json";
    if (!utils::fileExists(path)) return saveUnlocked();
    std::string text = utils::readFile(path);
    if (text.empty()) return false;
    try {
        mjson::Json root = mjson::Json::parse(text);
        inspections_.clear();
        issues_.clear();
        if (root.has("inspections")) {
            for (const auto& i : root["inspections"].asArray()) inspections_.push_back(Inspection::fromJson(i));
        }
        if (root.has("issues")) {
            for (const auto& i : root["issues"].asArray()) issues_.push_back(Issue::fromJson(i));
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool Storage::save() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return saveUnlocked();
}

bool Storage::saveUnlocked() const {
    mjson::Json root = mjson::Json::object();
    mjson::Json insArr = mjson::Json::array();
    for (const auto& i : inspections_) insArr.push_back(i.toJson());
    mjson::Json issArr = mjson::Json::array();
    for (const auto& i : issues_) issArr.push_back(i.toJson());
    root["inspections"] = insArr;
    root["issues"] = issArr;
    root["updatedAt"] = utils::nowIso8601();
    return utils::writeFile(dataDir_ + "/store.json", root.dump());
}

void Storage::addInspection(const Inspection& inspection) {
    std::lock_guard<std::mutex> lock(mutex_);
    inspections_.push_back(inspection);
    saveUnlocked();
}

Inspection* Storage::findInspection(const std::string& id) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& i : inspections_) if (i.id == id) return &i;
    return nullptr;
}

void Storage::addIssue(const Issue& issue) {
    std::lock_guard<std::mutex> lock(mutex_);
    issues_.push_back(issue);
}

Issue* Storage::findIssue(const std::string& id) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& i : issues_) if (i.id == id) return &i;
    return nullptr;
}

std::vector<Issue> Storage::queryIssues(const std::string& status,
                                        const std::string& category,
                                        const std::string& keyword,
                                        double lat, double lng, double radiusKm) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<Issue> result;
    for (const auto& i : issues_) {
        if (!status.empty() && i.status != status) continue;
        if (!category.empty() && i.category != category && i.obstacleType != category) continue;
        if (!keyword.empty()) {
            std::string hay = i.title + i.description + i.locationName + i.address + i.obstacleType;
            if (hay.find(keyword) == std::string::npos) continue;
        }
        if (radiusKm > 0 && (lat != 0 || lng != 0)) {
            if (haversine(lat, lng, i.latitude, i.longitude) > radiusKm) continue;
        }
        result.push_back(i);
    }
    std::sort(result.begin(), result.end(), [](const Issue& a, const Issue& b) {
        if (a.status != b.status) return a.status == "pending";
        return a.createdAt > b.createdAt;
    });
    return result;
}

std::vector<Issue> Storage::issuesByReporter(const std::string& reporter) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<Issue> result;
    for (const auto& i : issues_) if (i.reporter == reporter) result.push_back(i);
    std::sort(result.begin(), result.end(), [](const Issue& a, const Issue& b) { return a.createdAt > b.createdAt; });
    return result;
}

void Storage::updateIssueStatus(const std::string& id, const std::string& status,
                                const std::string& handler, const std::string& note) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& i : issues_) {
        if (i.id != id) continue;
        i.status = status;
        i.updatedAt = utils::nowIso8601();
        Feedback fb;
        fb.id = utils::generateId("FB");
        fb.issueId = id;
        fb.user = handler.empty() ? "工作人员" : handler;
        fb.type = "resolve";
        fb.content = "状态更新为[" + status + "]" + (note.empty() ? "" : ("：" + note));
        fb.createdAt = i.updatedAt;
        i.feedbacks.push_back(fb);
        break;
    }
    saveUnlocked();
}

void Storage::addFeedback(const std::string& issueId, const Feedback& feedback) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& i : issues_) {
        if (i.id != issueId) continue;
        i.feedbacks.push_back(feedback);
        if (feedback.type == "confirm") i.confirmCount++;
        i.updatedAt = utils::nowIso8601();
        break;
    }
    saveUnlocked();
}

std::size_t Storage::inspectionCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return inspections_.size();
}

std::size_t Storage::issueCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return issues_.size();
}

void Storage::seedDemoData() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!issues_.empty()) return;
    const double baseLat = 39.9087;
    const double baseLng = 116.3975;
    struct Demo {
        const char* title;
        const char* category;
        const char* obstacleType;
        const char* severity;
        const char* location;
        const char* address;
        double measured, standard;
        const char* unit;
        const char* suggestion;
        const char* status;
        int confirm;
        double dLat, dLng;
    };
    Demo demos[] = {
        {"入口坡道坡度不达标", "坡道", "坡道坡度超标", "high", "市民服务中心 东门", "东城区东侧路1号", 0.118, 0.0833, "高:水平", "按1:12重新铺设坡道，每升高1m配置12m水平长度。", "pending", 6, 0.0009, 0.0011},
        {"无障碍卫生间门宽不足", "卫生间", "通行净宽不足", "high", "市民服务中心 一层无障碍卫生间", "东城区东侧路1号 一层东侧", 0.72, 0.80, "m", "门洞净宽拓宽至≥0.80m，改为外开或平移门。", "processing", 3, 0.0007, 0.0014},
        {"走廊被清洁车占用", "通道", "占用堵塞", "high", "市民服务中心 二层走廊", "东城区东侧路1号 二层西侧", 0.38, 0.10, "占用比例", "立即移除占用物，设置禁放标识并纳入每日巡查。", "pending", 9, 0.0011, 0.0008},
        {"电梯厅回转空间不足", "通道", "回转空间不足", "medium", "市民服务中心 电梯厅", "东城区东侧路1号 一层中庭", 1.30, 1.50, "m", "清空直径1.50m回转区，调整宣传展架位置。", "resolved", 4, 0.0004, 0.0017},
        {"门槛高差未坡化", "出入口", "地面高差", "high", "社区医院 门诊入口", "东城区社区卫生服务中心", 0.035, 0.015, "m", "拆除门槛或做1:12缓坡，坡面做防滑处理。", "pending", 5, -0.0009, -0.0012},
        {"坡道扶手高度偏低", "扶手", "扶手缺失或高度不当", "low", "社区医院 无障碍坡道", "东城区社区卫生服务中心 西门", 0.78, 0.85, "m", "上层扶手调至0.85m～0.90m，增设0.65m下层扶手。", "pending", 1, -0.0011, -0.0009},
    };
    for (const auto& d : demos) {
        Issue i;
        i.id = utils::generateId("ISSUE");
        i.inspectionId = "DEMO";
        i.category = d.category;
        i.obstacleType = d.obstacleType;
        i.obstacleDomain = std::string(d.obstacleType) == "占用堵塞" ? "占用类" : "通行类";
        i.severity = d.severity;
        i.title = d.title;
        i.description = "现场巡查发现：" + std::string(d.title) + "。";
        i.measuredValue = d.measured;
        i.unit = d.unit;
        i.standardValue = d.standard;
        i.standardText = "应符合无障碍规范要求";
        i.source = "GB 50763-2012";
        i.suggestion = d.suggestion;
        i.latitude = baseLat + d.dLat;
        i.longitude = baseLng + d.dLng;
        i.locationName = d.location;
        i.address = d.address;
        i.imageName = "demo.jpg";
        i.status = d.status;
        i.reporter = "巡查员";
        i.confirmCount = d.confirm;
        i.createdAt = utils::nowIso8601();
        i.updatedAt = i.createdAt;
        i.tags.push_back(d.category);
        i.x = 0.2; i.y = 0.3; i.w = 0.4; i.h = 0.4;
        issues_.push_back(i);
    }
    saveUnlocked();
}

} // namespace a11y
