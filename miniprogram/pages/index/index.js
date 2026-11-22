const api = require('../../utils/api');

const EMOTIONS = [
  { key: 'idle', label: '待机', icon: '😐' },
  { key: 'happy', label: '开心', icon: '😄' },
  { key: 'surprised', label: '惊喜', icon: '😲' },
  { key: 'thinking', label: '思考', icon: '🤔' },
  { key: 'sad', label: '难过', icon: '😢' },
  { key: 'angry', label: '生气', icon: '😠' },
  { key: 'sleepy', label: '困了', icon: '😴' },
  { key: 'listening', label: '聆听', icon: '👂' }
];

const DEMO_STATUS = {
  name: '车机机器人',
  fw: '2.3.5',
  wifi_rssi: -52,
  temp: 24.6,
  humi: 48.0,
  volume: 80,
  brightness: 45,
  emotion: 'idle',
  uptime: 754,
  pan: 0
};

Page({
  data: {
    connected: false,
    demo: false,
    deviceName: '未连接',
    deviceIp: '',
    emotions: EMOTIONS,
    emotion: 'idle',
    volume: 80,
    brightness: 45,
    stats: [],
    text: '',
    groove: false,
    grooveBusy: false,
    city: '',
    cityLabel: '',
    weather: null,
    weatherError: '',
    error: ''
  },

  onShow() {
    this.refreshConnection();
  },

  onHide() {
    this.stopPolling();
  },

  onUnload() {
    this.stopPolling();
  },

  onPullDownRefresh() {
    this.sync().then(() => wx.stopPullDownRefresh());
  },

  refreshConnection() {
    const app = getApp();
    const device = app.globalData.device;
    this.setData({
      demo: !!app.globalData.demo,
      deviceName: app.globalData.demo ? '演示模式' : (device ? (device.name || '车机机器人') : '未连接'),
      deviceIp: app.globalData.demo ? '不接硬件也能预览界面' : (device ? device.ip : '')
    });

    if (app.globalData.demo) {
      this.applyStatus(DEMO_STATUS);
      this.setData({ connected: true });
      return;
    }

    if (!device || !device.ip) {
      this.setData({ connected: false, stats: [] });
      return;
    }
    this.sync();
    this.loadGroove();
    this.loadWeather();
    this.startPolling();
  },

  loadGroove() {
    return api.groove()
      .then((res) => {
        if (res && res.ok) this.setData({ groove: !!res.on });
      })
      .catch(() => {});
  },

  onGroove(e) {
    const next = !!e.detail.value;
    const prev = this.data.groove;
    this.setData({ groove: next, grooveBusy: true, error: '' });
    api.setGroove(next)
      .then((res) => {
        if (!res || !res.ok) throw new Error((res && res.error) || '设置失败');
        this.setData({ groove: !!res.on, grooveBusy: false });
      })
      .catch((err) => {
        this.setData({ groove: prev, grooveBusy: false, error: '律动开关失败：' + err.message });
      });
  },

  loadWeather() {
    return api.weather()
      .then((res) => {
        if (res && res.ok) {
          this.setData({
            weather: res,
            city: res.city || this.data.city,
            cityLabel: (res.city || '') + (res.source === 'manual' ? '（手动）' : '（自动）'),
            weatherError: ''
          });
        } else {
          this.setData({
            weather: null,
            weatherError: this.describeWeatherError(res && res.error)
          });
        }
      })
      .catch((err) => this.setData({ weather: null, weatherError: '天气查询失败：' + err.message }));
  },

  describeWeatherError(code) {
    const map = {
      city_not_set: '还没设置城市',
      unknown_city: '不认识这个城市',
      network: '联网失败，稍后再试',
      parse: '天气数据解析失败'
    };
    return map[code] || ('天气不可用：' + (code || '未知错误'));
  },

  onCity(e) {
    this.setData({ city: e.detail.value });
  },

  saveCity() {
    const city = (this.data.city || '').trim();
    if (!city) {
      this.setData({ weatherError: '请先填城市名' });
      return;
    }
    api.setWeatherCity(city)
      .then((res) => {
        if (!res || !res.ok) {
          this.setData({ weatherError: this.describeWeatherError(res && res.error) });
          return;
        }
        this.setData({ weatherError: '' });
        this.loadWeather();
      })
      .catch((err) => this.setData({ weatherError: '保存失败：' + err.message }));
  },

  restoreAutoCity() {
    this.setData({ weatherError: '' });
    api.setWeatherCity({ auto: true })
      .then(() => this.loadWeather())
      .catch((err) => this.setData({ weatherError: '恢复自动定位失败：' + err.message }));
  },

  startPolling() {
    this.stopPolling();
    this.timer = setInterval(() => this.sync(), 2500);
  },

  stopPolling() {
    if (this.timer) {
      clearInterval(this.timer);
      this.timer = null;
    }
  },

  sync() {
    if (getApp().globalData.demo) {
      return Promise.resolve();
    }
    return api.status()
      .then((status) => {
        this.setData({ connected: true, error: '' });
        this.applyStatus(status);
      })
      .catch((err) => {
        this.setData({ connected: false, error: '连不上机器人：' + err.message });
      });
  },

  applyStatus(status) {
    if (!status) return;
    const minutes = Math.floor((status.uptime || 0) / 60);
    this.setData({
      emotion: status.emotion || 'idle',
      volume: typeof status.volume === 'number' ? status.volume : this.data.volume,
      brightness: typeof status.brightness === 'number' ? status.brightness : this.data.brightness,
      stats: [
        { label: '温度', value: status.temp != null ? status.temp.toFixed(1) + ' ℃' : '--' },
        { label: '湿度', value: status.humi != null ? status.humi.toFixed(1) + ' %' : '--' },
        { label: 'Wi-Fi', value: status.wifi_rssi != null ? status.wifi_rssi + ' dBm' : '--' },
        { label: '已运行', value: minutes + ' 分钟' }
      ]
    });
  },

  pickEmotion(e) {
    const key = e.currentTarget.dataset.key;
    this.setData({ emotion: key });
    if (getApp().globalData.demo) return;
    api.setEmotion(key).catch((err) => this.setData({ error: err.message }));
  },

  onVolume(e) {
    const value = e.detail.value;
    this.setData({ volume: value });
    if (getApp().globalData.demo) return;
    api.setVolume(value).catch((err) => this.setData({ error: err.message }));
  },

  onBrightness(e) {
    const value = e.detail.value;
    this.setData({ brightness: value });
    if (getApp().globalData.demo) return;
    api.setBrightness(value).catch((err) => this.setData({ error: err.message }));
  },

  onText(e) {
    this.setData({ text: e.detail.value });
  },

  sendSay() {
    const text = (this.data.text || '').trim();
    if (!text) return;
    if (getApp().globalData.demo) {
      this.setData({ text: '', error: '演示模式不会真的说话' });
      return;
    }
    api.say(text)
      .then(() => this.setData({ text: '', error: '' }))
      .catch((err) => this.setData({ error: err.message }));
  },

  goAlarm() {
    wx.navigateTo({ url: '/pages/alarm/alarm' });
  },

  goConnect() {
    wx.navigateTo({ url: '/pages/connect/connect' });
  }
});
