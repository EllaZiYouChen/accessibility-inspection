// 后端 API 封装（C++ 服务）
// 两种模式：
//  1) 在线模式：请求 C++ 后端（模拟器/局域网调试用，需在开发者工具勾选“不校验合法域名”）
//  2) 离线演示模式：使用小程序内置演示数据（体验版/正式版无公网 HTTPS 后端时使用）
// 默认离线演示模式，确保任何人扫码都能完整体验；如需连接 C++ 后端，
// 把 app.js 中 globalData.offlineMode 改为 false（此时必须配置公网 HTTPS 合法域名）。
const demo = require('./demo');

const DEFAULT_BASE = 'http://127.0.0.1:8080';

function getBaseUrl() {
  try {
    const app = getApp();
    return (app && app.globalData && app.globalData.baseUrl) || DEFAULT_BASE;
  } catch (e) {
    return DEFAULT_BASE;
  }
}

function isOffline() {
  try {
    const app = getApp();
    return !!(app && app.globalData && app.globalData.offlineMode);
  } catch (e) {
    return true;
  }
}

function request(path, method = 'GET', data = null) {
  // 离线模式：本地演示数据，零网络依赖
  if (isOffline()) {
    return new Promise((resolve, reject) => {
      try { resolve(demo.handle(path, method, data)); }
      catch (e) { reject(e); }
    });
  }

  // 在线模式：请求 C++ 后端；失败时自动降级到离线演示，保证体验不中断
  return new Promise((resolve, reject) => {
    wx.request({
      url: getBaseUrl() + path,
      method: method,
      data: data || undefined,
      header: { 'Content-Type': 'application/json' },
      timeout: 15000,
      success(res) {
        if (res.statusCode >= 200 && res.statusCode < 300) {
          resolve(res.data);
        } else {
          reject(new Error('服务返回 ' + res.statusCode));
        }
      },
      fail(err) {
        try {
          console.warn('[api] 后端不可达，降级离线演示模式：', err.errMsg);
          resolve(demo.handle(path, method, data));
        } catch (e) {
          reject(new Error(err.errMsg || '网络请求失败，请确认 C++ 后端已启动'));
        }
      }
    });
  });
}

function toQuery(params) {
  const parts = [];
  Object.keys(params || {}).forEach(key => {
    const v = params[key];
    if (v !== undefined && v !== null && v !== '') {
      parts.push(encodeURIComponent(key) + '=' + encodeURIComponent(v));
    }
  });
  return parts.length ? '?' + parts.join('&') : '';
}

module.exports = {
  getBaseUrl,
  isOffline,
  resetDemo: () => demo.reset(),
  health: () => request('/api/health'),
  getConfig: () => request('/api/config'),
  getKnowledge: () => request('/api/knowledge'),
  getObstacles: () => request('/api/obstacles'),
  getStatistics: () => request('/api/statistics'),

  getIssues: (params) => request('/api/issues' + toQuery(params)),
  getIssue: (id) => request('/api/issues/' + encodeURIComponent(id)),
  submitInspection: (payload) => request('/api/inspections', 'POST', payload),
  addFeedback: (id, payload) => request('/api/issues/' + encodeURIComponent(id) + '/feedback', 'POST', payload),
  updateStatus: (id, payload) => request('/api/issues/' + encodeURIComponent(id) + '/status', 'PATCH', payload),

  imageUrl: (path) => {
    if (!path) return '';
    // 本地临时图片路径（手机相册/拍照）直接显示，不拼后端域名
    if (path.indexOf('http') === 0 || path.indexOf('wxfile://') === 0 || path.indexOf('data:') === 0) return path;
    return getBaseUrl() + path;
  }
};
