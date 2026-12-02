// 通用展示工具
const severityText = { high: '高风险', medium: '中风险', low: '低风险' };
const statusText = { pending: '待处理', processing: '处理中', resolved: '已解决', ignored: '已忽略' };

const sceneOptions = [
  { value: 'ramp', label: '坡道 / 出入口' },
  { value: 'restroom', label: '无障碍卫生间' },
  { value: 'corridor', label: '通道 / 走廊' },
  { value: 'floorplan', label: '平面图' },
  { value: 'auto', label: '其他 / 自动判断' }
];

function formatTime(iso) {
  if (!iso) return '';
  const s = String(iso).replace('T', ' ');
  return s.length >= 16 ? s.substring(5, 16) : s;
}

function formatValue(value, unit) {
  if (value === undefined || value === null) return '-';
  if (unit === '高:水平') return '1 : ' + (1 / value).toFixed(1);
  if (unit === '占用比例') return (value * 100).toFixed(0) + '%';
  const digits = Math.abs(value) < 1 ? 3 : 2;
  return Number(value).toFixed(digits) + (unit || '');
}

function formatStandard(value, unit, comparison) {
  // comparison: 'lte'（上限型 ≤）/ 'gte'（下限型 ≥）
  if (unit === '高:水平') return '≤ 1 : ' + (1 / value).toFixed(0);
  if (unit === '占用比例') return '≤ ' + (value * 100).toFixed(0) + '%';
  const cmp = comparison || 'gte';
  const digits = Math.abs(value) < 1 ? 3 : 2;
  return (cmp === 'lte' ? '≤ ' : '≥ ') + Number(value).toFixed(digits) + (unit || '');
}

function distanceText(lat1, lng1, lat2, lng2) {
  if (!lat1 || !lng1 || !lat2 || !lng2) return '';
  const rad = Math.PI / 180;
  const R = 6371000;
  const dLat = (lat2 - lat1) * rad;
  const dLng = (lng2 - lng1) * rad;
  const a = Math.sin(dLat / 2) ** 2 + Math.cos(lat1 * rad) * Math.cos(lat2 * rad) * Math.sin(dLng / 2) ** 2;
  const d = 2 * R * Math.asin(Math.sqrt(Math.min(1, a)));
  return d < 1000 ? Math.round(d) + ' m' : (d / 1000).toFixed(1) + ' km';
}

function toast(title, icon = 'none') {
  wx.showToast({ title, icon, duration: 1800 });
}

function confirm(title, content) {
  return new Promise(resolve => {
    wx.showModal({
      title,
      content,
      success(res) { resolve(!!res.confirm); },
      fail() { resolve(false); }
    });
  });
}

module.exports = {
  severityText, statusText, sceneOptions,
  formatTime, formatValue, formatStandard, distanceText, toast, confirm
};
