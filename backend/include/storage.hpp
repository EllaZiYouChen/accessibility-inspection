#pragma once
// 轻量 JSON 文件存储：保存体检记录、问题、反馈（线程安全）
#include "models.hpp"
#include <mutex>
#include <string>
#include <vector>

namespace a11y {

class Storage {
public:
    explicit Storage(std::string dataDir);
    bool load();
    bool save() const;   // 加锁后写入

private:
    bool saveUnlocked() const;  // 调用方已持有 mutex_
public:

    void addInspection(const Inspection& inspection);
    Inspection* findInspection(const std::string& id);

    void addIssue(const Issue& issue);
    Issue* findIssue(const std::string& id);
    std::vector<Issue> queryIssues(const std::string& status,
                                   const std::string& category,
                                   const std::string& keyword,
                                   double lat, double lng, double radiusKm) const;
    // 按上报人筛选（我的上报）
    std::vector<Issue> issuesByReporter(const std::string& reporter) const;
    void updateIssueStatus(const std::string& id, const std::string& status,
                           const std::string& handler, const std::string& note);
    void addFeedback(const std::string& issueId, const Feedback& feedback);
    // 初始化演示数据
    void seedDemoData();

    std::size_t inspectionCount() const;
    std::size_t issueCount() const;

private:
    mutable std::mutex mutex_;
    std::string dataDir_;
    std::vector<Inspection> inspections_;
    std::vector<Issue> issues_;
};

} // namespace a11y
