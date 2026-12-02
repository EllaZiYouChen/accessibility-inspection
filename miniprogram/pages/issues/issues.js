const api = require('../../utils/api');
const util = require('../../utils/util');

const DEFAULT_CENTER = { latitude: 39.9087, longitude: 116.3975 };

Page({
  data: {
    mode: 'list',
    statusFilter: '',
    statusOptions: [
      { value: '', label: '全部' },
      { value: 'pending', label: '待处理' },
      { value: 'processing', label: '处理中' },
      { value: 'resolved', label: '已解决' }
    ],
    issues: [],
    markers: [],
    center: DEFAULT_CENTER,
    loading: true
  },

  onLoad() { this.initLocation(); },
  onShow() { this.loadIssues(); },

  onPullDownRefresh() {
    this.loadIssues().then(() => wx.stopPullDownRefresh());
  },

  initLocation() {
    wx.getLocation({
      type: 'gcj02',
      success: (res) => this.setData({ center: { latitude: res.latitude, longitude: res.longitude } }),
      fail: () => {}
    });
  },

  switchMode(e) { this.setData({ mode: e.currentTarget.dataset.mode }); },

  onFilter(e) {
    this.setData({ statusFilter: e.currentTarget.dataset.value });
    this.loadIssues();
  },

  async loadIssues() {
    this.setData({ loading: true });
    try {
      const res = await api.getIssues({ status: this.data.statusFilter });
      const issues = (res.issues || []).map(i => Object.assign({}, i, {
        severityLabel: util.severityText[i.severity] || i.severity,
        statusLabel: util.statusText[i.status] || i.status,
        timeText: util.formatTime(i.createdAt),
        distance: util.distanceText(this.data.center.latitude, this.data.center.longitude, i.latitude, i.longitude)
      }));
      const markers = issues.map((i, idx) => ({
        id: idx + 1,
        issueId: i.id,
        latitude: i.latitude,
        longitude: i.longitude,
        title: i.title,
        callout: { content: i.locationName + '｜' + i.statusLabel, display: 'ALWAYS', fontSize: 12, borderRadius: 6, padding: 6, bgColor: '#FFFFFF', color: '#1D2B28' }
      }));
      this.setData({ issues, markers, loading: false });
    } catch (e) {
      this.setData({ loading: false });
      util.toast('加载失败：' + e.message);
    }
  },

  goDetail(e) {
    const id = e.currentTarget.dataset.id || e.detail.issueId;
    if (id) wx.navigateTo({ url: '/pages/detail/detail?id=' + id });
  },

  onMarkerTap(e) {
    const markerId = e.detail.markerId;
    const marker = this.data.markers.find(m => m.id === markerId);
    if (marker) this.goDetail({ currentTarget: { dataset: { id: marker.issueId } } });
  },

  goInspect() { wx.navigateTo({ url: '/pages/inspect/inspect' }); }
});
