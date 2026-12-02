#include "vision_api.hpp"
#include "utils.hpp"
#include <cstdlib>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#endif
#else
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
// HTTPS 支持（TLS）：链接 OpenSSL
#include <openssl/ssl.h>
#include <openssl/err.h>
#include <map>
#include <sstream>

namespace a11y {

namespace {

struct DetectionTemplate {
    const char* label;
    const char* metricKey;
    double value;
    const char* unit;
    double confidence;
    double x, y, w, h;
    const char* note;
};

// 四组演示场景：每组均包含"超标项 + 合规项"，便于展示知识库判定逻辑
const DetectionTemplate kPresets[4][6] = {
    { // A 入口 / 坡道
        {"入口坡道", "ramp_gradient", 0.118, "高:水平", 0.94, 0.08, 0.30, 0.42, 0.55, "坡面较陡，目测高差与水平长度比约1:8.5"},
        {"入口门槛", "threshold_height", 0.032, "m", 0.90, 0.40, 0.68, 0.18, 0.07, "门扇下方可见明显高差，未见坡化"},
        {"入口门洞", "door_clear_width", 0.72, "m", 0.88, 0.31, 0.20, 0.26, 0.62, "门扇全开后净宽约720mm"},
        {"坡道两侧", "ramp_width", 1.05, "m", 0.86, 0.10, 0.34, 0.38, 0.50, "两侧扶手之间净宽约1050mm"},
        {"坡道扶手", "handrail_height", 0.78, "m", 0.83, 0.13, 0.28, 0.34, 0.10, "上层扶手偏低，仅见单层扶手"},
        {"入口回转区", "turning_diameter", 1.42, "m", 0.81, 0.55, 0.48, 0.30, 0.30, "门后可用回转空间约1.42m"},
    },
    { // B 无障碍卫生间
        {"无障碍厕位", "restroom_clear_width", 1.62, "m", 0.93, 0.12, 0.18, 0.40, 0.58, "单间横向净宽约1620mm"},
        {"无障碍厕位", "restroom_clear_depth", 1.30, "m", 0.91, 0.14, 0.20, 0.36, 0.56, "单间进深约1300mm，轮椅侧向转移受限"},
        {"卫生间门", "door_clear_width", 0.75, "m", 0.89, 0.34, 0.15, 0.20, 0.66, "卫生间门净宽约750mm，向内开启"},
        {"门前空间", "turning_diameter", 1.20, "m", 0.85, 0.48, 0.42, 0.34, 0.36, "门前可利用圆形空间直径约1.20m"},
        {"卫生间外通道", "passage_occupancy", 0.22, "占用比例", 0.87, 0.62, 0.55, 0.22, 0.25, "清洁工具与垃圾桶占用通道约22%"},
        {"洗手台区域", "restroom_clear_width", 1.92, "m", 0.82, 0.52, 0.24, 0.30, 0.44, "洗手台侧操作空间较充足"},
    },
    { // C 走廊 / 通道
        {"走廊最窄处", "corridor_width", 0.98, "m", 0.95, 0.20, 0.25, 0.22, 0.60, "两侧隔断之间净宽约980mm"},
        {"堆放杂物", "passage_occupancy", 0.38, "占用比例", 0.96, 0.46, 0.48, 0.30, 0.32, "纸箱与清洁车占用通道约38%"},
        {"走廊尽端", "turning_diameter", 1.30, "m", 0.88, 0.60, 0.20, 0.34, 0.52, "尽端回转空间直径约1.30m"},
        {"通道门槛", "threshold_height", 0.028, "m", 0.84, 0.38, 0.70, 0.20, 0.08, "地面接缝处高差约28mm"},
        {"普通门洞", "door_clear_width", 0.92, "m", 0.86, 0.74, 0.26, 0.18, 0.50, "该门洞净宽约920mm，符合要求"},
        {"侧向通道", "corridor_width", 1.45, "m", 0.80, 0.10, 0.62, 0.28, 0.28, "该段通道净宽约1.45m"},
    },
    { // D 平面图 / 综合
        {"主入口坡道", "ramp_gradient", 0.095, "高:水平", 0.92, 0.10, 0.36, 0.36, 0.48, "图上标注高差0.95m、水平10.00m"},
        {"中途休息平台", "ramp_landing_depth", 1.10, "m", 0.87, 0.36, 0.44, 0.16, 0.28, "平台进深标注1.10m"},
        {"无障碍电梯", "elevator_width", 1.30, "m", 0.89, 0.66, 0.24, 0.24, 0.48, "轿厢净宽标注1300mm"},
        {"公共走廊", "corridor_width", 1.10, "m", 0.85, 0.28, 0.62, 0.40, 0.18, "走廊净宽标注1.10m"},
        {"无障碍卫生间", "restroom_clear_width", 1.85, "m", 0.83, 0.72, 0.60, 0.22, 0.28, "单间净宽标注1850mm，符合要求"},
        {"电梯厅", "turning_diameter", 1.55, "m", 0.81, 0.58, 0.60, 0.28, 0.30, "电梯厅回转直径标注1.55m"},
    },
};

int presetIndexFor(const std::string& sceneType, std::size_t hash) {
    std::string s = utils::toLower(sceneType);
    if (s.find("restroom") != std::string::npos || sceneType.find("卫生间") != std::string::npos || sceneType.find("厕所") != std::string::npos) return 1;
    if (s.find("ramp") != std::string::npos || sceneType.find("坡道") != std::string::npos || sceneType.find("入口") != std::string::npos) return 0;
    if (s.find("corridor") != std::string::npos || sceneType.find("通道") != std::string::npos || sceneType.find("走廊") != std::string::npos) return 2;
    if (s.find("floorplan") != std::string::npos || sceneType.find("平面") != std::string::npos) return 3;
    return static_cast<int>(hash % 4);
}

} // namespace

VisionResult MockVisionApi::recognize(const std::string& imageBase64,
                                      const std::string& fileName,
                                      const std::string& sceneType,
                                      const std::vector<KnowledgeRule>& /*rules*/) {
    VisionResult result;
    result.success = true;
    std::size_t hash = utils::hashString(fileName + "|" + sceneType + "|" + std::to_string(imageBase64.size()));
    int preset = presetIndexFor(sceneType, hash);
    const auto& items = kPresets[preset];

    std::ostringstream text;
    text << "【模拟视觉大模型输出】场景=" << (sceneType.empty() ? "自动判断" : sceneType)
         << "；共识别 " << 6 << " 处候选无障碍要素。";
    for (const auto& item : items) {
        VisionDetection d;
        d.label = item.label;
        d.confidence = item.confidence;
        d.metricKey = item.metricKey;
        d.measuredValue = item.value;
        d.unit = item.unit;
        d.x = item.x; d.y = item.y; d.w = item.w; d.h = item.h;
        d.note = item.note;
        result.detections.push_back(d);
        text << "\n- " << d.label << "：" << d.note << "（置信度" << static_cast<int>(d.confidence * 100) << "%）";
    }
    result.rawText = text.str();
    return result;
}

// ---------- 真实 HTTP 接口 ----------
namespace {

bool parseUrl(const std::string& url, std::string& scheme, std::string& host, int& port, std::string& path) {
    std::size_t pos = url.find("://");
    if (pos == std::string::npos) return false;
    scheme = url.substr(0, pos);
    std::string rest = url.substr(pos + 3);
    std::size_t slash = rest.find('/');
    std::string authority = slash == std::string::npos ? rest : rest.substr(0, slash);
    path = slash == std::string::npos ? "/" : rest.substr(slash);
    std::size_t colon = authority.find(':');
    if (colon == std::string::npos) {
        host = authority;
        port = scheme == "https" ? 443 : 80;
    } else {
        host = authority.substr(0, colon);
        port = std::stoi(authority.substr(colon + 1));
    }
    return !host.empty();
}

// 临时保存 SSL_CTX（在请求生命周期内）
SSL_CTX* sslCtxStore = nullptr;

// 还原 chunked 编码的响应体
std::string dechunk(const std::string& in) {
    std::string out;
    std::size_t pos = 0;
    while (pos < in.size()) {
        std::size_t lineEnd = in.find("\r\n", pos);
        if (lineEnd == std::string::npos) break;
        std::string sizeHex = in.substr(pos, lineEnd - pos);
        // 去掉可能的分块扩展（;xxx）
        std::size_t semi = sizeHex.find(';');
        if (semi != std::string::npos) sizeHex = sizeHex.substr(0, semi);
        unsigned long long chunkSize = 0;
        try { chunkSize = std::stoull(sizeHex, nullptr, 16); } catch (...) { break; }
        if (chunkSize == 0) break;
        pos = lineEnd + 2;
        if (pos + chunkSize > in.size()) chunkSize = in.size() - pos;
        out.append(in.substr(pos, chunkSize));
        pos += chunkSize + 2; // 跳过块尾 CRLF
    }
    return out;
}

bool sendAllFd(
#ifdef _WIN32
    SOCKET fd,
#else
    int fd,
#endif
    SSL* ssl, const std::string& data) {
    std::size_t sent = 0;
    while (sent < data.size()) {
        int n;
        if (ssl) n = SSL_write(ssl, data.data() + sent, static_cast<int>(data.size() - sent));
        else {
#ifdef _WIN32
            n = send(fd, data.data() + sent, static_cast<int>(data.size() - sent), 0);
#else
            n = static_cast<int>(send(fd, data.data() + sent, data.size() - sent, 0));
#endif
        }
        if (n <= 0) return false;
        sent += static_cast<std::size_t>(n);
    }
    return true;
}

std::string recvAllFd(
#ifdef _WIN32
    SOCKET fd,
#else
    int fd,
#endif
    SSL* ssl) {
    std::string response;
    char buffer[16384];
    while (true) {
        int n;
        if (ssl) n = SSL_read(ssl, buffer, sizeof(buffer));
        else {
#ifdef _WIN32
            n = recv(fd, buffer, sizeof(buffer), 0);
#else
            n = static_cast<int>(recv(fd, buffer, sizeof(buffer), 0));
#endif
        }
        if (n <= 0) break;
        response.append(buffer, static_cast<std::size_t>(n));
    }
    return response;
}

bool httpPost(const std::string& url, const std::string& apiKey,
              const std::string& body, std::string& out) {
    std::string scheme, host, path;
    int port = 80;
    if (!parseUrl(url, scheme, host, port, path)) return false;
    bool isTls = scheme == "https";
#ifdef _WIN32
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* result = nullptr;
    std::string portStr = std::to_string(port);
    if (getaddrinfo(host.c_str(), portStr.c_str(), &hints, &result) != 0) return false;

#ifdef _WIN32
    SOCKET fd = INVALID_SOCKET;
#else
    int fd = -1;
#endif
    for (addrinfo* p = result; p != nullptr; p = p->ai_next) {
        fd = socket(p->ai_family, p->ai_protocol ? p->ai_protocol : p->ai_socktype, 0);
        if (p->ai_protocol == 0) {
#ifdef _WIN32
            closesocket(fd);
#else
            close(fd);
#endif
            fd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        }
#ifdef _WIN32
        if (fd == INVALID_SOCKET) continue;
#else
        if (fd < 0) continue;
#endif
        if (connect(fd, p->ai_addr, static_cast<int>(p->ai_addrlen)) == 0) break;
#ifdef _WIN32
        closesocket(fd);
        fd = INVALID_SOCKET;
#else
        close(fd);
        fd = -1;
#endif
    }
    freeaddrinfo(result);
#ifdef _WIN32
    if (fd == INVALID_SOCKET) return false;
#else
    if (fd < 0) return false;
#endif

    // TLS 握手（HTTPS）
    SSL* ssl = nullptr;
    if (isTls) {
        static bool sslInited = false;
        if (!sslInited) { SSL_library_init(); SSL_load_error_strings(); sslInited = true; }
        const SSL_METHOD* method = TLS_client_method();
        SSL_CTX* ctx = SSL_CTX_new(method);
        if (!ctx) {
#ifdef _WIN32
            closesocket(fd);
#else
            close(fd);
#endif
            out = "OpenSSL CTX 初始化失败";
            return false;
        }
        ssl = SSL_new(ctx);
        SSL_set_fd(ssl, static_cast<int>(fd));
        SSL_set_tlsext_host_name(ssl, host.c_str());
        if (SSL_connect(ssl) <= 0) {
            SSL_free(ssl);
            SSL_CTX_free(ctx);
#ifdef _WIN32
            closesocket(fd);
#else
            close(fd);
#endif
            out = "TLS 握手失败：" + std::to_string(ERR_get_error());
            return false;
        }
        sslCtxStore = ctx; // 保存到文件级变量，响应结束后释放
    }

    std::string request =
        "POST " + path + " HTTP/1.1\r\n"
        "Host: " + host + "\r\n"
        "Content-Type: application/json; charset=utf-8\r\n"
        "Authorization: Bearer " + apiKey + "\r\n"
        "Connection: close\r\n"
        "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
    if (!sendAllFd(fd, ssl, request)) {
        if (ssl) { SSL_free(ssl); SSL_CTX_free(sslCtxStore); sslCtxStore = nullptr; }
#ifdef _WIN32
        closesocket(fd); WSACleanup();
#else
        close(fd);
#endif
        out = "发送请求失败";
        return false;
    }
    std::string response = recvAllFd(fd, ssl);
    if (ssl) { SSL_free(ssl); SSL_CTX_free(sslCtxStore); sslCtxStore = nullptr; }
#ifdef _WIN32
    closesocket(fd);
    WSACleanup();
#else
    close(fd);
#endif
    std::size_t split = response.find("\r\n\r\n");
    if (split == std::string::npos) return false;
    out = response.substr(split + 4);
    // 处理 chunked 编码：拼接分块内容
    if (response.find("Transfer-Encoding: chunked") != std::string::npos ||
        response.find("transfer-encoding: chunked") != std::string::npos ||
        response.find("Transfer-encoding: chunked") != std::string::npos) {
        out = dechunk(out);
    }
    return true;
}

} // namespace

VisionResult HttpVisionApi::recognize(const std::string& imageBase64,
                                      const std::string& fileName,
                                      const std::string& sceneType,
                                      const std::vector<KnowledgeRule>& rules) {
    VisionResult result;
    if (endpoint_.empty()) {
        result.error = "未配置视觉大模型 endpoint";
        return result;
    }
    // 拼接 OpenAI 兼容地址：/v1 或 /compatible-mode/v1 结尾时自动补 /chat/completions
    std::string url = endpoint_;
    while (url.size() && url.back() == '/') url.pop_back();
    if (url.rfind("/chat/completions") != url.size() - std::string("/chat/completions").size()) {
        url += "/chat/completions";
    }

    // 提示词：任务说明 + 规范规则 + 严格 JSON 输出要求
    mjson::Json rulesArr = mjson::Json::array();
    for (const auto& r : rules) {
        mjson::Json item = mjson::Json::object();
        item["metricKey"] = r.metricKey;
        item["name"] = r.name;
        item["observation"] = r.observation;
        item["standard"] = r.standard;
        item["unit"] = r.unit;
        rulesArr.push_back(item);
    }
    mjson::Json taskObj = mjson::Json::object();
    taskObj["sceneType"] = sceneType;
    taskObj["fileName"] = fileName;
    taskObj["task"] = "识别图中的无障碍隐患：对每个可观测目标给出标签 label、规范指标键 metricKey、估算值 measuredValue、单位 unit、置信度 confidence(0~1)、归一化框 box{x,y,w,h}（相对全图 0~1）以及说明 note。只输出 JSON。";
    taskObj["rules"] = rulesArr;
    taskObj["outputFormat"] = "{\"detections\":[{\"label\":\"\",\"metricKey\":\"\",\"measuredValue\":0,\"unit\":\"\",\"confidence\":0.9,\"box\":{\"x\":0,\"y\":0,\"w\":0,\"h\":0},\"note\":\"\"}],\"text\":\"总结\"}";

    std::string promptText =
        std::string("你是无障碍设施体检专家。") + taskObj.dump() +
        "\n请严格只输出一个 JSON 对象（不要 markdown 代码块、不要解释文字），格式为：" +
        std::string(taskObj.getString("outputFormat"));

    // OpenAI 兼容多模态请求体
    mjson::Json contentArr = mjson::Json::array();
    mjson::Json imgUrl = mjson::Json::object();
    imgUrl["url"] = "data:image/png;base64," + imageBase64;
    mjson::Json imgPart = mjson::Json::object();
    imgPart["type"] = "image_url";
    imgPart["image_url"] = imgUrl;
    contentArr.push_back(imgPart);
    mjson::Json textPart = mjson::Json::object();
    textPart["type"] = "text";
    textPart["text"] = promptText;
    contentArr.push_back(textPart);

    mjson::Json message = mjson::Json::object();
    message["role"] = "user";
    message["content"] = contentArr;
    mjson::Json messages = mjson::Json::array();
    messages.push_back(message);

    mjson::Json body = mjson::Json::object();
    body["model"] = model_;
    body["messages"] = messages;
    body["temperature"] = 0.2;

    std::string responseBody;
    if (!httpPost(url, apiKey_, body.dump(), responseBody)) {
        result.error = "调用视觉大模型失败：" + (responseBody.empty() ? "网络错误" : responseBody);
        return result;
    }

    try {
        mjson::Json j = mjson::Json::parse(responseBody);
        // OpenAI 格式错误响应
        if (j.has("error")) {
            std::string errMsg = j["error"].getString("message");
            if (errMsg.empty()) errMsg = j["error"].dump();
            result.error = "模型返回错误：" + errMsg;
            return result;
        }
        // 取 choices[0].message.content
        std::string content;
        if (j.has("choices") && j["choices"].asArray().size() > 0) {
            const mjson::Json& choice0 = j["choices"].asArray()[0];
            if (choice0.has("message")) {
                const mjson::Json& msg = choice0["message"];
                if (msg.has("content")) {
                    if (msg["content"].isString()) content = msg["content"].asString();
                    else content = msg["content"].dump();
                }
            }
        }
        if (content.empty()) {
            result.error = "模型响应中未找到 choices[0].message.content：" + responseBody.substr(0, 300);
            return result;
        }

        // 从 content 中提取 JSON（容忍 markdown 代码块包裹）
        std::size_t start = content.find('{');
        std::size_t end = content.rfind('}');
        if (start == std::string::npos || end == std::string::npos || end <= start) {
            // 没有 JSON，则把内容当作纯文本总结
            result.rawText = content;
            result.success = true;
            return result;
        }
        std::string jsonText = content.substr(start, end - start + 1);
        mjson::Json parsed = mjson::Json::parse(jsonText);
        if (parsed.has("text")) result.rawText = parsed.getString("text");
        if (parsed.has("detections")) {
            for (const auto& d : parsed["detections"].asArray()) {
                VisionDetection item;
                item.label = d.getString("label");
                item.metricKey = d.getString("metricKey");
                item.measuredValue = d.getNumber("measuredValue");
                item.unit = d.getString("unit");
                item.confidence = d.getNumber("confidence", 0.8);
                item.note = d.getString("note");
                if (d.has("box")) {
                    item.x = d["box"].getNumber("x");
                    item.y = d["box"].getNumber("y");
                    item.w = d["box"].getNumber("w");
                    item.h = d["box"].getNumber("h");
                }
                result.detections.push_back(item);
            }
        }
        result.success = !result.detections.empty() || !result.rawText.empty();
        if (!result.success) result.error = "模型内容中未包含 detections 或 text";
    } catch (const std::exception& e) {
        result.error = std::string("解析模型响应失败：") + e.what() + "；原始响应前 300 字：" + responseBody.substr(0, 300);
    }
    return result;
}

VisionApi* VisionApiFactory::create(const std::string& mode,
                                    const std::string& endpoint,
                                    const std::string& apiKey,
                                    const std::string& model) {
    if (mode == "http") return new HttpVisionApi(endpoint, apiKey, model);
    return new MockVisionApi();
}

} // namespace a11y
