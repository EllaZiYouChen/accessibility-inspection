#include "app.hpp"
#include "utils.hpp"
#ifdef _WIN32
#include <direct.h>
#define MKDIR(path) _mkdir(path)
#else
#include <sys/stat.h>
#define MKDIR(path) mkdir(path, 0777)
#endif
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <map>

namespace a11y {

namespace {
mjson::Json ok(const std::string& key, const mjson::Json& value) {
    mjson::Json j = mjson::Json::object();
    j["ok"] = true;
    j[key] = value;
    return j;
}
mjson::Json fail(int code, const std::string& message) {
    mjson::Json j = mjson::Json::object();
    j["ok"] = false;
    j["code"] = code;
    j["error"] = message;
    return j;
}
std::string queryValue(const std::string& query, const std::string& key) {
    std::size_t pos = 0;
    while (pos < query.size()) {
        std::size_t end = query.find('&', pos);
        if (end == std::string::npos) end = query.size();
        std::string pair = query.substr(pos, end - pos);
        std::size_t eq = pair.find('=');
        if (eq != std::string::npos && pair.substr(0, eq) == key) return utils::urlDecode(pair.substr(eq + 1));
        pos = end + 1;
    }
    return "";
}
}

App::App(const std::string& baseDir, int port)
    : baseDir_(baseDir), port_(port), storage_(baseDir + "/data"), analyzer_(classifier_) {
    MKDIR(baseDir_.c_str());
    MKDIR((baseDir_ + "/data").c_str());
    MKDIR((baseDir_ + "/data/uploads").c_str());

    std::string configPath = baseDir_ + "/data/config.json";
    std::string mode = "mock", endpoint, apiKey, model;
    if (utils::fileExists(configPath)) {
        try {
            mjson::Json cfg = mjson::Json::parse(utils::readFile(configPath));
            if (cfg.has("server")) port_ = static_cast<int>(cfg["server"].getNumber("port", port_));
            if (cfg.has("vision")) {
                mode = cfg["vision"].getString("mode", mode);
                endpoint = cfg["vision"].getString("endpoint");
                apiKey = cfg["vision"].getString("apiKey");
                model = cfg["vision"].getString("model", "vision-accessibility-v1");
            }
        } catch (...) { /* 配置异常时回退默认值 */ }
    }
    // 环境变量优先：A11Y_VISION_APIKEY（避免把真实密钥写进 config.json 误传到公开仓库）
    {
        const char* envKey = std::getenv("A11Y_VISION_APIKEY");
        if (envKey && *envKey) apiKey = envKey;
    }
    visionMode_ = mode;
    visionModel_ = model;
    vision_.reset(VisionApiFactory::create(mode, endpoint, apiKey, model));

    std::string knowledgePath = baseDir_ + "/data/knowledge_base.json";
    if (!knowledge_.load(knowledgePath)) {
        knowledge_.useDefaults();
        // 落盘一份可读的默认知识库，方便用户自行增补条款
        utils::writeFile(knowledgePath, knowledge_.toJson().dump());
    }
    storage_.load();
    storage_.seedDemoData();
}

HttpResponse App::handle(const HttpRequest& req) {
    if (req.method == "GET") return handleGet(req);
    if (req.method == "POST") return handlePost(req);
    if (req.method == "PATCH") return handlePatch(req);
    return HttpResponse::json(405, fail(405, "不支持的请求方法").dump());
}

HttpResponse App::handleGet(const HttpRequest& req) {
    const std::string& path = req.path;

    if (path == "/api/health") {
        mjson::Json j = mjson::Json::object();
        j["ok"] = true;
        j["service"] = "无障碍设施体检 C++ 后端";
        j["version"] = "1.0.0";
        j["visionMode"] = visionMode_;
        j["time"] = utils::nowIso8601();
        return HttpResponse::json(200, j.dump());
    }
    if (path == "/api/config") {
        mjson::Json j = mjson::Json::object();
        j["ok"] = true;
        j["visionMode"] = visionMode_;
        j["visionModel"] = visionModel_;
        j["knowledgeCount"] = static_cast<int>(knowledge_.rules().size());
        j["obstacleCount"] = static_cast<int>(classifier_.categories().size());
        return HttpResponse::json(200, j.dump());
    }
    if (path == "/api/knowledge") return HttpResponse::json(200, knowledge_.toJson().dump());
    if (path == "/api/obstacles") return HttpResponse::json(200, classifier_.toJson().dump());

    if (path == "/api/inspections") {
        std::string id = queryValue(req.query, "id");
        if (!id.empty()) {
            Inspection* ins = storage_.findInspection(id);
            if (!ins) return HttpResponse::json(404, fail(404, "体检记录不存在").dump());
            return HttpResponse::json(200, ok("inspection", ins->toJson()).dump());
        }
        mjson::Json arr = mjson::Json::array();
        // 最近记录通过 issues 反查不便，这里返回统计信息
        return HttpResponse::json(200, ok("inspections", arr).dump());
    }

    if (path == "/api/issues") {
        std::string status = queryValue(req.query, "status");
        std::string category = queryValue(req.query, "category");
        std::string keyword = queryValue(req.query, "keyword");
        std::string reporter = queryValue(req.query, "reporter");
        double lat = std::stod(queryValue(req.query, "lat").empty() ? "0" : queryValue(req.query, "lat"));
        double lng = std::stod(queryValue(req.query, "lng").empty() ? "0" : queryValue(req.query, "lng"));
        double radius = std::stod(queryValue(req.query, "radius").empty() ? "0" : queryValue(req.query, "radius"));
        std::vector<Issue> list = reporter.empty()
            ? storage_.queryIssues(status, category, keyword, lat, lng, radius)
            : storage_.issuesByReporter(reporter);
        if (!reporter.empty()) {
            std::vector<Issue> filtered;
            for (const auto& i : list) {
                if (!status.empty() && i.status != status) continue;
                filtered.push_back(i);
            }
            list = filtered;
        }
        mjson::Json arr = mjson::Json::array();
        for (const auto& i : list) arr.push_back(i.toJson());
        mjson::Json result = mjson::Json::object();
        result["ok"] = true;
        result["total"] = static_cast<int>(list.size());
        result["issues"] = arr;
        return HttpResponse::json(200, result.dump());
    }

    if (utils::startsWith(path, "/api/issues/")) {
        std::string rest = path.substr(std::string("/api/issues/").size());
        auto parts = utils::split(rest, '/');
        if (parts.size() == 1) {
            Issue* issue = storage_.findIssue(parts[0]);
            if (!issue) return HttpResponse::json(404, fail(404, "问题不存在").dump());
            return HttpResponse::json(200, ok("issue", issue->toJson()).dump());
        }
    }

    if (path == "/api/statistics") {
        std::vector<Issue> all = storage_.queryIssues("", "", "", 0, 0, 0);
        std::map<std::string, int> byStatus, bySeverity, byCategory, byObstacle;
        int confirms = 0;
        for (const auto& i : all) {
            byStatus[i.status]++;
            bySeverity[i.severity]++;
            byCategory[i.category]++;
            byObstacle[i.obstacleType]++;
            confirms += i.confirmCount;
        }
        auto toJsonMap = [](const std::map<std::string, int>& m) {
            mjson::Json j = mjson::Json::object();
            for (const auto& kv : m) j[kv.first] = kv.second;
            return j;
        };
        mjson::Json j = mjson::Json::object();
        j["ok"] = true;
        j["total"] = static_cast<int>(all.size());
        j["pending"] = byStatus["pending"];
        j["processing"] = byStatus["processing"];
        j["resolved"] = byStatus["resolved"];
        j["confirmTotal"] = confirms;
        j["inspections"] = static_cast<int>(storage_.inspectionCount());
        j["byStatus"] = toJsonMap(byStatus);
        j["bySeverity"] = toJsonMap(bySeverity);
        j["byCategory"] = toJsonMap(byCategory);
        j["byObstacle"] = toJsonMap(byObstacle);
        return HttpResponse::json(200, j.dump());
    }

    if (path == "/api/image") {
        std::string name = queryValue(req.query, "name");
        if (name.empty() || name.find("..") != std::string::npos ||
            name.find('/') != std::string::npos || name.find('\\') != std::string::npos) {
            return HttpResponse::json(400, fail(400, "非法的图片名").dump());
        }
        std::string full = baseDir_ + "/data/uploads/" + name;
        if (!utils::fileExists(full)) return HttpResponse::json(404, fail(404, "图片不存在").dump());
        std::string lower = utils::toLower(name);
        std::string mime = "image/jpeg";
        if (lower.size() >= 4 && lower.substr(lower.size() - 4) == ".png") mime = "image/png";
        else if (lower.size() >= 4 && lower.substr(lower.size() - 4) == ".gif") mime = "image/gif";
        else if (lower.size() >= 5 && lower.substr(lower.size() - 5) == ".webp") mime = "image/webp";
        return HttpResponse::binary(200, utils::readFile(full), mime);
    }

    return HttpResponse::json(404, fail(404, "接口不存在：" + path).dump());
}

HttpResponse App::handlePost(const HttpRequest& req) {
    const std::string& path = req.path;

    if (path == "/api/demo/seed") {
        storage_.seedDemoData();
        return HttpResponse::json(200, ok("total", static_cast<int>(storage_.issueCount())).dump());
    }

    if (path == "/api/inspections") {
        mjson::Json body;
        try { body = mjson::Json::parse(req.body); }
        catch (...) { return HttpResponse::json(400, fail(400, "请求体不是合法 JSON").dump()); }

        std::string imageBase64 = body.getString("imageBase64");
        if (imageBase64.empty()) return HttpResponse::json(400, fail(400, "缺少 imageBase64").dump());
        std::vector<unsigned char> bytes = utils::base64Decode(imageBase64);
        if (bytes.empty()) return HttpResponse::json(400, fail(400, "图片数据解码失败").dump());

        Inspection ins;
        ins.id = utils::generateId("INS");
        ins.reporter = body.getString("reporter", "匿名用户");
        ins.sceneType = body.getString("sceneType", "auto");
        ins.fileName = body.getString("fileName", "photo.jpg");
        if (ins.fileName.find("..") != std::string::npos) ins.fileName = "photo.jpg";
        // 仅保留安全文件名
        for (char& c : ins.fileName) {
            if (c == '/' || c == '\\' || c == ':' || c == '?' || c == '*' || c == '"' || c == '<' || c == '>' || c == '|') c = '_';
        }
        if (body.has("location")) {
            const auto& loc = body["location"];
            ins.latitude = loc.getNumber("lat");
            ins.longitude = loc.getNumber("lng");
            ins.locationName = loc.getString("name");
            ins.address = loc.getString("address");
        }
        ins.createdAt = utils::nowIso8601();
        std::string savedName = ins.id + "_" + ins.fileName;
        std::string savedPath = baseDir_ + "/data/uploads/" + savedName;
        if (!utils::writeFile(savedPath, std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size()))) {
            return HttpResponse::json(500, fail(500, "图片保存失败").dump());
        }
        ins.imagePath = "/api/image?name=" + utils::urlEncode(savedName);
        ins.fileName = savedName;

        VisionResult vision = vision_->recognize(imageBase64, ins.fileName, ins.sceneType, knowledge_.rules());
        AnalysisOutput analysis = analyzer_.analyze(vision, knowledge_.rules(), ins);
        ins.issues = analysis.issues;
        ins.score = analysis.score;
        ins.summary = analysis.summary;

        storage_.addInspection(ins);
        for (const auto& issue : ins.issues) storage_.addIssue(issue);
        storage_.save();

        mjson::Json out = mjson::Json::object();
        out["ok"] = true;
        out["inspection"] = ins.toJson();
        out["vision"] = vision.rawText;
        out["visionMode"] = vision_->name();
        return HttpResponse::json(201, out.dump());
    }

    // /api/issues/<id>/feedback
    if (utils::startsWith(path, "/api/issues/")) {
        std::string rest = path.substr(std::string("/api/issues/").size());
        auto parts = utils::split(rest, '/');
        if (parts.size() == 2 && parts[1] == "feedback") {
            mjson::Json body;
            try { body = mjson::Json::parse(req.body); }
            catch (...) { return HttpResponse::json(400, fail(400, "请求体不是合法 JSON").dump()); }
            if (!storage_.findIssue(parts[0])) return HttpResponse::json(404, fail(404, "问题不存在").dump());
            Feedback fb;
            fb.id = utils::generateId("FB");
            fb.issueId = parts[0];
            fb.user = body.getString("user", "匿名用户");
            fb.type = body.getString("type", "comment");
            fb.content = body.getString("content");
            if (body.has("images")) {
                for (const auto& img : body["images"].asArray()) {
                    if (fb.images.size() >= 9) break;
                    fb.images.push_back(img.asString());
                }
            }
            fb.createdAt = utils::nowIso8601();
            storage_.addFeedback(parts[0], fb);
            Issue* updated = storage_.findIssue(parts[0]);
            return HttpResponse::json(200, ok("issue", updated ? updated->toJson() : mjson::Json()).dump());
        }
    }
    return HttpResponse::json(404, fail(404, "接口不存在：" + path).dump());
}

HttpResponse App::handlePatch(const HttpRequest& req) {
    std::string path = req.path;
    std::string id;
    if (utils::startsWith(path, "/api/issues/")) {
        std::string rest = path.substr(std::string("/api/issues/").size());
        auto parts = utils::split(rest, '/');
        if (parts.size() == 2 && parts[1] == "status") id = parts[0];
    }
    if (id.empty()) return HttpResponse::json(404, fail(404, "接口不存在：" + path).dump());

    mjson::Json body;
    try { body = mjson::Json::parse(req.body); }
    catch (...) { return HttpResponse::json(400, fail(400, "请求体不是合法 JSON").dump()); }
    std::string status = body.getString("status");
    if (status != "pending" && status != "processing" && status != "resolved" && status != "ignored") {
        return HttpResponse::json(400, fail(400, "非法状态值").dump());
    }
    if (!storage_.findIssue(id)) return HttpResponse::json(404, fail(404, "问题不存在").dump());
    storage_.updateIssueStatus(id, status, body.getString("handler"), body.getString("note"));
    Issue* updated = storage_.findIssue(id);
    return HttpResponse::json(200, ok("issue", updated ? updated->toJson() : mjson::Json()).dump());
}

} // namespace a11y
