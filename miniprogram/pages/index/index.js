const api = require('../../utils/api');
const util = require('../../utils/util');

Page({
  data: {
    stats: null,
    recent: [],
    userName: '匿名用户',
    loading: true
  },

  onLoad() {
    this.setData({ userName: getApp().globalData.userName || '匿名用户' });
  },

  onShow() {
    this.loadDashboard();
  },

  onPullDownRefresh() {
    this.loadDashboard().then(() => wx.stopPullDownRefresh());
  },

  async loadDashboard() {
    this.setData({ loading: true });
    try {
      const [stats, issues] = await Promise.all([
        api.getStatistics(),
        api.getIssues({ status: 'pending' })
      ]);
      this.setData({
        stats,
        recent: (issues.issues || []).slice(0, 3),
        loading: false
      });
    } catch (e) {
      this.setData({ loading: false });
      util.toast('后端未连接：' + e.message);
    }
  },

  goInspect() { wx.navigateTo({ url: '/pages/inspect/inspect' }); },
  goIssues() { wx.switchTab({ url: '/pages/issues/issues' }); },
  goReports() { wx.switchTab({ url: '/pages/reports/reports' }); },
  goStaff() { wx.switchTab({ url: '/pages/staff/staff' }); },
  goKnowledge() { wx.navigateTo({ url: '/pages/knowledge/knowledge' }); },
  goDetail(e) {
    wx.navigateTo({ url: '/pages/detail/detail?id=' + e.currentTarget.dataset.id });
  }
});
