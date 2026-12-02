const api = require('../../utils/api');
const util = require('../../utils/util');

Page({
  data: {
    stats: null,
    tab: 'pending',
    tabs: [
      { value: 'pending', label: '待处理' },
      { value: 'processing', label: '处理中' },
      { value: 'resolved', label: '已解决' }
    ],
    issues: [],
    loading: true
  },

  onLoad() { this.load(); },
  onShow() { this.load(); },
  onPullDownRefresh() { this.load().then(() => wx.stopPullDownRefresh()); },

  onTab(e) { this.setData({ tab: e.currentTarget.dataset.value }); this.load(); },

  async load() {
    this.setData({ loading: true });
    try {
      const [stats, res] = await Promise.all([
        api.getStatistics(),
        api.getIssues({ status: this.data.tab })
      ]);
      const issues = (res.issues || []).map(i => Object.assign({}, i, {
        severityLabel: util.severityText[i.severity] || i.severity,
        statusLabel: util.statusText[i.status] || i.status,
        timeText: util.formatTime(i.createdAt),
        latestFeedback: (i.feedbacks && i.feedbacks.length) ? i.feedbacks[i.feedbacks.length - 1].content : ''
      }));
      this.setData({ stats, issues, loading: false });
    } catch (e) {
      this.setData({ loading: false });
      util.toast('加载失败：' + e.message);
    }
  },

  async update(e) {
    const status = e.currentTarget.dataset.status;
    const ok = await util.confirm('工单状态更新', '确认标记为「' + util.statusText[status] + '」？处理结果将同步给所有平台用户。');
    if (!ok) return;
    try {
      await api.updateStatus(e.currentTarget.dataset.id, {
        status,
        handler: getApp().globalData.userName || '工作人员',
        note: status === 'resolved' ? '现场已完成整改并复核' : '已接单，安排现场处理'
      });
      util.toast('工单已更新', 'success');
      this.load();
    } catch (err) {
      util.toast('更新失败：' + err.message);
    }
  },

  goDetail(e) { wx.navigateTo({ url: '/pages/detail/detail?id=' + e.currentTarget.dataset.id }); },
  goKnowledge() { wx.navigateTo({ url: '/pages/knowledge/knowledge' }); }
});
