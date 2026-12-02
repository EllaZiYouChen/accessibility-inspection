const api = require('../../utils/api');
const util = require('../../utils/util');

Page({
  data: {
    inspection: null,
    imageUrl: '',
    boxes: [],
    scoreLevel: '',
    visionMode: '',
    offlineMode: false
  },

  onLoad() {
    const inspection = getApp().globalData.lastInspection;
    if (!inspection) {
      util.toast('还没有体检结果，请先上传图片');
      return;
    }
    const issues = (inspection.issues || []).map(i => Object.assign({}, i, {
      severityLabel: util.severityText[i.severity] || i.severity,
      measuredText: util.formatValue(i.measuredValue, i.unit),
      standardLabel: util.formatStandard(i.standardValue, i.unit, i.comparison)
    }));
    const boxes = issues.map(i => ({
      style: 'left:' + (i.x * 100).toFixed(1) + '%;top:' + (i.y * 100).toFixed(1) +
             '%;width:' + (i.w * 100).toFixed(1) + '%;height:' + (i.h * 100).toFixed(1) + '%;',
      cls: 'box-' + i.severity,
      label: i.category
    }));
    const score = inspection.score;
    this.setData({
      inspection: Object.assign({}, inspection, { issues }),
      imageUrl: api.imageUrl(inspection.imagePath),
      boxes,
      scoreLevel: score >= 80 ? 'good' : (score >= 50 ? 'warn' : 'bad'),
      offlineMode: api.isOffline()
    });
    api.getConfig().then(cfg => {
      let modeText = '';
      if (api.isOffline()) {
        modeText = '离线演示引擎（内置规范库比对）';
      } else if (cfg.visionMode === 'mock') {
        modeText = '模拟识别（无需密钥）';
      } else {
        // 真实视觉大模型：显示具体模型名，让使用者一目了然
        const model = cfg.visionModel || '视觉大模型';
        modeText = '视觉大模型 · ' + model;
      }
      this.setData({ visionMode: modeText });
    }).catch(() => {});
  },

  goDetail(e) {
    wx.navigateTo({ url: '/pages/detail/detail?id=' + e.currentTarget.dataset.id });
  },

  goIssues() { wx.switchTab({ url: '/pages/issues/issues' }); },
  reInspect() { wx.navigateTo({ url: '/pages/inspect/inspect' }); },

  async confirmAll() {
    const issues = this.data.inspection.issues || [];
    if (!issues.length) return;
    const ok = await util.confirm('同步到平台', '将把这 ' + issues.length + ' 项问题标记为“我也遇到了”，方便工作人员按热度优先处理。');
    if (!ok) return;
    wx.showLoading({ title: '同步中…' });
    try {
      const reporter = getApp().globalData.userName || '匿名用户';
      await Promise.all(issues.map(i => api.addFeedback(i.id, {
        user: reporter, type: 'confirm', content: '拍照体检发现，情况属实'
      })));
      wx.hideLoading();
      util.toast('已同步 ' + issues.length + ' 项问题', 'success');
    } catch (e) {
      wx.hideLoading();
      util.toast('同步失败：' + e.message);
    }
  }
});
