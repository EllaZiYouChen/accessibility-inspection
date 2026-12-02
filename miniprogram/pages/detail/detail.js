const api = require('../../utils/api');
const util = require('../../utils/util');

Page({
  data: {
    issue: null,
    comment: '',
    feedbackImages: [],   // 本次待提交反馈的本地永久图片路径
    markers: [],
    center: { latitude: 39.9087, longitude: 116.3975 }
  },

  onLoad(options) {
    this.issueId = options.id;
    this.load();
  },

  onPullDownRefresh() { this.load().then(() => wx.stopPullDownRefresh()); },

  async load() {
    if (!this.issueId) return;
    try {
      const res = await api.getIssue(this.issueId);
      const i = res.issue;
      const center = { latitude: i.latitude, longitude: i.longitude };
      this.setData({
        issue: Object.assign({}, i, {
          severityLabel: util.severityText[i.severity] || i.severity,
          statusLabel: util.statusText[i.status] || i.status,
          timeText: util.formatTime(i.createdAt),
          measuredText: util.formatValue(i.measuredValue, i.unit),
          standardLabel: util.formatStandard(i.standardValue, i.unit, i.comparison)
        }),
        center,
        markers: [{ id: 1, latitude: i.latitude, longitude: i.longitude, title: i.title }]
      });
    } catch (e) {
      util.toast('加载失败：' + e.message);
    }
  },

  onCommentInput(e) { this.setData({ comment: e.detail.value }); },

  // 选择反馈图片：最多 9 张，保存到小程序本地永久目录，避免临时路径失效
  chooseFeedbackImage() {
    const rest = 9 - this.data.feedbackImages.length;
    if (rest <= 0) { util.toast('最多上传 9 张图片'); return; }
    wx.chooseMedia({
      count: rest,
      mediaType: ['image'],
      sourceType: ['album', 'camera'],
      sizeType: ['compressed'],
      success: (res) => {
        const files = (res.tempFiles || []).map(f => f.tempFilePath);
        this.persistImages(files);
      },
      fail: (err) => {
        if (err.errMsg && err.errMsg.indexOf('cancel') < 0) util.toast('选择图片失败');
      }
    });
  },

  persistImages(paths) {
    const fs = wx.getFileSystemManager();
    const dir = wx.env.USER_DATA_PATH + '/feedback';
    try { fs.mkdirSync(dir); } catch (e) { /* 目录已存在 */ }
    const saved = [];
    paths.forEach((p, idx) => {
      const dest = dir + '/fb_' + Date.now() + '_' + idx + '.png';
      try {
        fs.saveFileSync(p, dest);
        saved.push(dest);
      } catch (e) {
        saved.push(p); // 保存失败则退回临时路径，本次仍可显示
      }
    });
    this.setData({ feedbackImages: this.data.feedbackImages.concat(saved) });
  },

  removeFeedbackImage(e) {
    const idx = e.currentTarget.dataset.index;
    const images = this.data.feedbackImages.slice();
    images.splice(idx, 1);
    this.setData({ feedbackImages: images });
  },

  previewFeedbackImage(e) {
    const idx = e.currentTarget.dataset.index;
    wx.previewImage({ current: this.data.feedbackImages[idx], urls: this.data.feedbackImages });
  },

  previewIssueImage(e) {
    const fidx = e.currentTarget.dataset.fidx;
    const idx = e.currentTarget.dataset.index;
    const fb = this.data.issue && this.data.issue.feedbacks[fidx];
    if (!fb || !fb.images || !fb.images.length) return;
    wx.previewImage({ current: fb.images[idx], urls: fb.images });
  },

  async sendFeedback(e) {
    const type = e.currentTarget.dataset.type;
    if (type === 'comment' && !this.data.comment.trim()) {
      util.toast('请先填写反馈内容');
      return;
    }
    const user = getApp().globalData.userName || '匿名用户';
    try {
      await api.addFeedback(this.issueId, {
        user,
        type,
        content: type === 'confirm' ? '我也遇到了，请尽快处理' : this.data.comment.trim(),
        images: this.data.feedbackImages.slice()
      });
      this.setData({ comment: '', feedbackImages: [] });
      util.toast(type === 'confirm' ? '已记录，谢谢反馈' : '反馈已提交', 'success');
      this.load();
    } catch (err) {
      util.toast('提交失败：' + err.message);
    }
  },

  async changeStatus(e) {
    const status = e.currentTarget.dataset.status;
    const ok = await util.confirm('更新处理状态', '确定将该问题标记为「' + util.statusText[status] + '」吗？');
    if (!ok) return;
    try {
      await api.updateStatus(this.issueId, {
        status,
        handler: getApp().globalData.userName || '工作人员',
        note: '来自小程序工作台的状态更新'
      });
      util.toast('状态已更新', 'success');
      this.load();
    } catch (err) {
      util.toast('更新失败：' + err.message);
    }
  },

  openMap() {
    const i = this.data.issue;
    if (!i) return;
    wx.openLocation({
      latitude: i.latitude,
      longitude: i.longitude,
      name: i.locationName || '问题地点',
      address: i.address || i.locationName || '',
      scale: 18
    });
  }
});
