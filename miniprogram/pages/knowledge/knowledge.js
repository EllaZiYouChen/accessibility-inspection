const api = require('../../utils/api');
const util = require('../../utils/util');

Page({
  data: {
    tab: 'rules',
    groups: [],
    obstacles: [],
    expanded: '',
    total: 0,
    sourceNote: '',
    loading: true
  },

  onLoad() { this.load(); },

  switchTab(e) { this.setData({ tab: e.currentTarget.dataset.tab }); },

  toggle(e) {
    const id = e.currentTarget.dataset.id;
    this.setData({ expanded: this.data.expanded === id ? '' : id });
  },

  async load() {
    this.setData({ loading: true });
    try {
      const [knowledge, obstacles] = await Promise.all([api.getKnowledge(), api.getObstacles()]);
      const map = {};
      (knowledge.rules || []).forEach(r => {
        if (!map[r.category]) map[r.category] = { category: r.category, rules: [] };
        map[r.category].rules.push(r);
      });
      this.setData({
        groups: Object.keys(map).map(k => map[k]),
        obstacles: obstacles || [],
        total: knowledge.total || 0,
        sourceNote: knowledge.source || '',
        loading: false
      });
    } catch (e) {
      this.setData({ loading: false });
      util.toast('加载失败：' + e.message);
    }
  }
});
