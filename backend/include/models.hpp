#pragma once
// 领域数据模型：隐患、反馈、体检任务、障碍物归类
#include "json.hpp"
#include <string>
#include <vector>

namespace a11y {

// 障碍物归类（用于"障碍物归类、界定"需求）
struct ObstacleCategory {
    std::string id;
    std::string name;        // 如：通行净宽不足
    std::string domain;      // 如：通行类 / 高差类 / 占用类 / 安全辅助类
    std::string definition;  // 界定标准说明
    std::string icon;
};

// 视觉大模型返回的单个识别目标
struct VisionDetection {
    std::string label;          // 识别标签，如"入口坡道"
    double confidence = 0;      // 置信度 0~1
    double x = 0, y = 0, w = 0, h = 0; // 归一化框
    std::string metricKey;      // 关联规范度量键，如 ramp_gradient
    double measuredValue = 0;   // 视觉估算测量值
    std::string unit;
    std::string note;
};

struct VisionResult {
    bool success = false;
    std::string rawText;
    std::vector<VisionDetection> detections;
    std::string error;
};

// 无障碍规范知识条目
struct KnowledgeRule {
    std::string id;
    std::string category;
    std::string name;
    std::string observation;    // 给视觉大模型的观察提示
    std::string standard;       // 规范化表述
    std::string source;         // 规范出处
    std::string metricKey;
    std::string comparison;     // lte / gte
    double threshold = 0;
    std::string unit;
    std::string severity;       // high / medium / low
    std::string suggestion;     // 整改尺寸建议
    std::string obstacleType;   // 关联障碍物归类
};

struct Feedback {
    std::string id;
    std::string issueId;
    std::string user;
    std::string type;      // confirm（我也遇到了）/ comment / resolve
    std::string content;
    std::vector<std::string> images;  // 反馈附图（本地路径/URL）
    std::string createdAt;
};

// 隐患问题（平台统一数据单元）
struct Issue {
    std::string id;
    std::string inspectionId;
    std::string category;
    std::string obstacleType;
    std::string obstacleDomain;
    std::string severity;
    std::string title;
    std::string description;
    double measuredValue = 0;
    std::string unit;
    double standardValue = 0;
    std::string comparison;   // lte（上限型 ≤）/ gte（下限型 ≥），用于前端正确显示"规范要求"
    std::string standardText;
    std::string source;
    std::string suggestion;
    double latitude = 0;
    double longitude = 0;
    std::string locationName;
    std::string address;
    std::string imageName;
    std::string status;      // pending / processing / resolved / ignored
    std::string reporter;
    int confirmCount = 0;
    std::string createdAt;
    std::string updatedAt;
    std::vector<std::string> tags;
    std::vector<Feedback> feedbacks;
    double x = 0, y = 0, w = 0, h = 0; // 标注框（归一化）

    mjson::Json toJson() const {
        mjson::Json j = mjson::Json::object();
        j["id"] = id;
        j["inspectionId"] = inspectionId;
        j["category"] = category;
        j["obstacleType"] = obstacleType;
        j["obstacleDomain"] = obstacleDomain;
        j["severity"] = severity;
        j["title"] = title;
        j["description"] = description;
        j["measuredValue"] = measuredValue;
        j["unit"] = unit;
        j["standardValue"] = standardValue;
        j["comparison"] = comparison;
        j["standardText"] = standardText;
        j["source"] = source;
        j["suggestion"] = suggestion;
        j["latitude"] = latitude;
        j["longitude"] = longitude;
        j["locationName"] = locationName;
        j["address"] = address;
        j["imageName"] = imageName;
        j["status"] = status;
        j["reporter"] = reporter;
        j["confirmCount"] = confirmCount;
        j["createdAt"] = createdAt;
        j["updatedAt"] = updatedAt;
        mjson::Json tagsJson = mjson::Json::array();
        for (const auto& t : tags) tagsJson.push_back(t);
        j["tags"] = tagsJson;
        mjson::Json fbJson = mjson::Json::array();
        for (const auto& f : feedbacks) {
            mjson::Json fj = mjson::Json::object();
            fj["id"] = f.id;
            fj["issueId"] = f.issueId;
            fj["user"] = f.user;
            fj["type"] = f.type;
            fj["content"] = f.content;
            mjson::Json imagesJson = mjson::Json::array();
            for (const auto& img : f.images) imagesJson.push_back(img);
            fj["images"] = imagesJson;
            fj["createdAt"] = f.createdAt;
            fbJson.push_back(fj);
        }
        j["feedbacks"] = fbJson;
        mjson::Json box = mjson::Json::object();
        box["x"] = x; box["y"] = y; box["w"] = w; box["h"] = h;
        j["box"] = box;
        return j;
    }

    static Issue fromJson(const mjson::Json& j) {
        Issue i;
        i.id = j.getString("id");
        i.inspectionId = j.getString("inspectionId");
        i.category = j.getString("category");
        i.obstacleType = j.getString("obstacleType");
        i.obstacleDomain = j.getString("obstacleDomain");
        i.severity = j.getString("severity");
        i.title = j.getString("title");
        i.description = j.getString("description");
        i.measuredValue = j.getNumber("measuredValue");
        i.unit = j.getString("unit");
        i.standardValue = j.getNumber("standardValue");
        i.comparison = j.getString("comparison");
        i.standardText = j.getString("standardText");
        i.source = j.getString("source");
        i.suggestion = j.getString("suggestion");
        i.latitude = j.getNumber("latitude");
        i.longitude = j.getNumber("longitude");
        i.locationName = j.getString("locationName");
        i.address = j.getString("address");
        i.imageName = j.getString("imageName");
        i.status = j.getString("status", "pending");
        i.reporter = j.getString("reporter");
        i.confirmCount = static_cast<int>(j.getNumber("confirmCount"));
        i.createdAt = j.getString("createdAt");
        i.updatedAt = j.getString("updatedAt");
        if (j.has("tags")) {
            for (const auto& t : j["tags"].asArray()) i.tags.push_back(t.asString());
        }
        if (j.has("feedbacks")) {
            for (const auto& f : j["feedbacks"].asArray()) {
                Feedback fb;
                fb.id = f.getString("id");
                fb.issueId = f.getString("issueId");
                fb.user = f.getString("user");
                fb.type = f.getString("type");
                fb.content = f.getString("content");
                if (f.has("images")) {
                    for (const auto& img : f["images"].asArray()) fb.images.push_back(img.asString());
                }
                fb.createdAt = f.getString("createdAt");
                i.feedbacks.push_back(fb);
            }
        }
        if (j.has("box")) {
            i.x = j["box"].getNumber("x");
            i.y = j["box"].getNumber("y");
            i.w = j["box"].getNumber("w");
            i.h = j["box"].getNumber("h");
        }
        return i;
    }
};

struct Inspection {
    std::string id;
    std::string reporter;
    std::string sceneType;     // ramp / restroom / corridor / floorplan ...
    std::string fileName;
    std::string imagePath;
    double latitude = 0;
    double longitude = 0;
    std::string locationName;
    std::string address;
    std::string createdAt;
    int score = 0;
    std::string summary;
    std::vector<Issue> issues;

    mjson::Json toJson() const {
        mjson::Json j = mjson::Json::object();
        j["id"] = id;
        j["reporter"] = reporter;
        j["sceneType"] = sceneType;
        j["fileName"] = fileName;
        j["imagePath"] = imagePath;
        j["latitude"] = latitude;
        j["longitude"] = longitude;
        j["locationName"] = locationName;
        j["address"] = address;
        j["createdAt"] = createdAt;
        j["score"] = score;
        j["summary"] = summary;
        mjson::Json arr = mjson::Json::array();
        for (const auto& issue : issues) arr.push_back(issue.toJson());
        j["issues"] = arr;
        return j;
    }

    static Inspection fromJson(const mjson::Json& j) {
        Inspection ins;
        ins.id = j.getString("id");
        ins.reporter = j.getString("reporter");
        ins.sceneType = j.getString("sceneType");
        ins.fileName = j.getString("fileName");
        ins.imagePath = j.getString("imagePath");
        ins.latitude = j.getNumber("latitude");
        ins.longitude = j.getNumber("longitude");
        ins.locationName = j.getString("locationName");
        ins.address = j.getString("address");
        ins.createdAt = j.getString("createdAt");
        ins.score = static_cast<int>(j.getNumber("score"));
        ins.summary = j.getString("summary");
        if (j.has("issues")) {
            for (const auto& i : j["issues"].asArray()) ins.issues.push_back(Issue::fromJson(i));
        }
        return ins;
    }
};

} // namespace a11y
