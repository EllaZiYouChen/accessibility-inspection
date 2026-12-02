const api = require('../../utils/api');
const util = require('../../utils/util');

Page({
  data: {
    reporter: '',
    issues: [],
    loading: true,
    editing: false
  },

  onLoad() {
    const name = getApp().globalData.userName || '';
    this.setData({ reporter: name });
  },

  onShow() { this.load(); },

  onPullDownRefresh() { this.load().then(() => wx.stopPullDownRefresh()); },

  toggleEdit() { this.setData({ editing: !this.data.editing }); },

  onNameInput(e) { this.setData({ reporter: e.detail.value }); },

  saveName() {
    const name = this.data.reporter.trim() || '匿名用户';
    getApp().setUserName(name);
    this.setData({ reporter: name, editing: false });
    this.load();
  },

  useDemoReporter() {
    this.setData({ reporter: '巡查员' });
    getApp().setUserName('巡查员');
    this.load();
  },

  async load() {
    this.setData({ loading: true });
    try {
      const res = await api.getIssues({ reporter: this.data.reporter || '匿名用户' });
      const issues = (res.issues || []).map(i => Object.assign({}, i, {
        severityLabel: util.severityText[i.severity] || i.severity,
        statusLabel: util.statusText[i.status] || i.status,
        timeText: util.formatTime(i.createdAt)
      }));
      this.setData({ issues, loading: false });
    } catch (e) {
      this.setData({ loading: false });
      util.toast('加载失败：' + e.message);
    }
  },

  goDetail(e) { wx.navigateTo({ url: '/pages/detail/detail?id=' + e.currentTarget.dataset.id }); },
  goInspect() { wx.navigateTo({ url: '/pages/inspect/inspect' }); }
});
