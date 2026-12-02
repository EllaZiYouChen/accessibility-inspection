App({
  globalData: {
    // 体验版：默认离线演示模式，内置演示数据，扫码即可完整体验，无需后端和公网域名。
    // 需要连接本机 C++ 后端做联调时，把 offlineMode 改为 false，并把 baseUrl 改为电脑局域网 IP。
    offlineMode: false,
    // 手机真机调试地址：电脑当前 WLAN 的 IPv4（当前为 100.64.86.250）。
    // 模拟器调试用 http://127.0.0.1:8080；换 WiFi 后需运行 ipconfig 查新 IP 并修改这里；正式上线需 HTTPS 域名。
    baseUrl: 'http://127.0.0.1:8080',
    userName: '',
    lastInspection: null,
    currentLocation: null,
    stats: null
  },

  onLaunch() {
    const savedName = wx.getStorageSync('a11y_user_name');
    if (savedName) this.globalData.userName = savedName;
  },

  setUserName(name) {
    this.globalData.userName = name;
    wx.setStorageSync('a11y_user_name', name);
  }
});
