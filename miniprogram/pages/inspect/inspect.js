const api = require('../../utils/api');
const util = require('../../utils/util');

// 1x1 演示图片：Mock 模式下无需真实照片即可体验完整流程
const DEMO_BASE64 = 'iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8DwHwAFAAH/q842iQAAAABJRU5ErkJggg==';

Page({
  data: {
    sceneOptions: util.sceneOptions,
    sceneIndex: 0,
    imagePath: '',
    isDemo: false,
    location: { name: '', address: '', lat: 0, lng: 0 },
    reporter: '',
    submitting: false
  },

  onLoad() {
    const app = getApp();
    this.setData({
      reporter: app.globalData.userName || '',
      location: app.globalData.currentLocation || this.data.location
    });
  },

  onSceneChange(e) {
    this.setData({ sceneIndex: Number(e.currentTarget.dataset.index) });
  },

  chooseImage() {
    wx.chooseMedia({
      count: 1,
      mediaType: ['image'],
      sourceType: ['album', 'camera'],
      success: (res) => {
        const file = res.tempFiles[0];
        this.setData({ imagePath: file.tempFilePath, isDemo: false });
      },
      fail: (err) => {
        if (err.errMsg && err.errMsg.indexOf('cancel') === -1) util.toast('选择图片失败');
      }
    });
  },

  useDemo() {
    this.setData({ imagePath: '', isDemo: true });
    util.toast('已载入演示图片');
  },

  chooseLocation() {
    wx.chooseLocation({
      success: (res) => {
        const loc = {
          name: res.name || '已选地点',
          address: res.address || '',
          lat: res.latitude,
          lng: res.longitude
        };
        this.setData({ location: loc });
        getApp().globalData.currentLocation = loc;
      },
      fail: (err) => {
        if (err.errMsg && err.errMsg.indexOf('cancel') === -1) {
          util.toast('定位失败，可直接使用演示位置');
        }
      }
    });
  },

  getLocation() {
    wx.getLocation({
      type: 'gcj02',
      success: (res) => {
        const loc = {
          name: '当前位置（定位点）',
          address: '经度 ' + res.longitude.toFixed(5) + '，纬度 ' + res.latitude.toFixed(5),
          lat: res.latitude,
          lng: res.longitude
        };
        this.setData({ location: loc });
        getApp().globalData.currentLocation = loc;
      },
      fail: () => util.toast('未获得定位权限，请在设置中开启')
    });
  },

  onReporterInput(e) {
    this.setData({ reporter: e.detail.value });
  },

  async submit() {
    if (!this.data.imagePath && !this.data.isDemo) {
      util.toast('请先拍照或选择一张图片');
      return;
    }
    const loc = this.data.location;
    if (!loc.lat || !loc.lng) {
      const useDemo = await util.confirm('尚未标记地点', '没有获取到位置。是否使用演示坐标（北京·市民服务中心）继续体验？');
      if (!useDemo) return;
      loc.lat = 39.9087;
      loc.lng = 116.3975;
      loc.name = '市民服务中心（演示位置）';
      loc.address = '演示数据，仅用于流程体验';
      this.setData({ location: loc });
    }

    this.setData({ submitting: true });
    wx.showLoading({ title: 'AI 正在体检…' });
    try {
      let base64 = DEMO_BASE64;
      let fileName = 'demo.png';
      if (this.data.imagePath) {
        base64 = await this.readFileBase64(this.data.imagePath);
        const parts = this.data.imagePath.split('/');
        fileName = parts[parts.length - 1] || 'photo.jpg';
      }
      const scene = util.sceneOptions[this.data.sceneIndex].value;
      const reporter = this.data.reporter.trim() || '匿名用户';
      getApp().setUserName(reporter);

      const res = await api.submitInspection({
        imageBase64: base64,
        fileName: fileName,
        sceneType: scene,
        reporter: reporter,
        location: loc,
        localImagePath: this.data.imagePath || '' // 离线模式下直接显示用户拍摄/选择的本地图片
      });
      getApp().globalData.lastInspection = res.inspection;
      wx.hideLoading();
      wx.navigateTo({ url: '/pages/result/result' });
    } catch (e) {
      wx.hideLoading();
      util.toast('体检失败：' + e.message);
    } finally {
      this.setData({ submitting: false });
    }
  },

  readFileBase64(path) {
    return new Promise((resolve, reject) => {
      wx.getFileSystemManager().readFile({
        filePath: path,
        encoding: 'base64',
        success: (res) => resolve(res.data),
        fail: (err) => reject(new Error(err.errMsg || '读取图片失败'))
      });
    });
  }
});
