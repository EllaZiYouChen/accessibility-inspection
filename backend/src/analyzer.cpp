#include "analyzer.hpp"
#include "utils.hpp"
#include <algorithm>
#include <set>

namespace a11y {

AnalysisOutput Analyzer::analyze(const VisionResult& vision,
                                 const std::vector<KnowledgeRule>& rules,
                                 const Inspection& context) const {
    AnalysisOutput output;
    if (!vision.success) {
        output.score = 0;
        output.summary = "识别失败：" + vision.error;
        return output;
    }

    std::set<std::string> seenMetrics;
    int high = 0, medium = 0, low = 0;

    for (const auto& detection : vision.detections) {
        const KnowledgeRule* rule = nullptr;
        for (const auto& r : rules) {
            if (r.metricKey == detection.metricKey) { rule = &r; break; }
        }
        if (!rule) continue;

        bool violated = false;
        const double eps = 1e-6;
        if (rule->comparison == "lte") violated = detection.measuredValue > rule->threshold + eps;
        else if (rule->comparison == "gte") violated = detection.measuredValue < rule->threshold - eps;
        if (!violated) continue;
        if (seenMetrics.count(rule->metricKey)) continue;
        seenMetrics.insert(rule->metricKey);

        Issue issue;
        issue.id = utils::generateId("ISSUE");
        issue.inspectionId = context.id;
        issue.category = rule->category;
        issue.obstacleType = rule->obstacleType.empty() ? classifier_.classify(detection.label, detection.metricKey) : rule->obstacleType;
        const ObstacleCategory* cat = classifier_.find(issue.obstacleType);
        issue.obstacleDomain = cat ? cat->domain : "其他";
        issue.severity = rule->severity;
        issue.title = rule->name + "不达标";
        issue.description = detection.note + "；对照要求：" + rule->standard + "。";
        issue.measuredValue = detection.measuredValue;
        issue.unit = detection.unit;
        issue.standardValue = rule->threshold;
        issue.comparison = rule->comparison;
        issue.standardText = rule->standard;
        issue.source = rule->source;
        issue.suggestion = rule->suggestion;
        issue.latitude = context.latitude;
        issue.longitude = context.longitude;
        issue.locationName = context.locationName;
        issue.address = context.address;
        issue.imageName = context.fileName;
        issue.status = "pending";
        issue.reporter = context.reporter;
        issue.createdAt = utils::nowIso8601();
        issue.updatedAt = issue.createdAt;
        issue.tags.push_back(rule->category);
        issue.tags.push_back(rule->id);
        issue.tags.push_back(issue.obstacleDomain);
        issue.x = detection.x;
        issue.y = detection.y;
        issue.w = detection.w;
        issue.h = detection.h;

        if (rule->severity == "high") ++high;
        else if (rule->severity == "medium") ++medium;
        else ++low;
        output.issues.push_back(issue);
    }

    int deduction = high * 14 + medium * 8 + low * 4;
    output.score = std::max(10, 100 - deduction);

    std::ostringstream ss;
    if (output.issues.empty()) {
        ss << "本次共识别 " << vision.detections.size() << " 处候选无障碍要素，未发现明显不达标项，综合评分 "
           << output.score << " 分。建议保持定期巡查。";
    } else {
        ss << "本次共识别 " << vision.detections.size() << " 处候选无障碍要素，发现 "
           << output.issues.size() << " 项潜在隐患（高 " << high << " / 中 " << medium << " / 低 " << low
           << "），综合评分 " << output.score << " 分。建议优先处理高风险项，并在现场复核尺寸。";
    }
    output.summary = ss.str();
    return output;
}

} // namespace a11y
