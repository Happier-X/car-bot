const PORT = 9527;

function currentDevice() {
  return getApp().globalData.device;
}

function request(method, path, data) {
  const device = currentDevice();
  if (!device || !device.ip) {
    return Promise.reject(new Error('尚未连接设备'));
  }
  const base = 'http://' + device.ip + ':' + (device.port || PORT);
  return new Promise((resolve, reject) => {
    wx.request({
      url: base + path,
      method,
      data,
      timeout: 8000,
      success(res) {
        if (res.statusCode >= 200 && res.statusCode < 300) {
          resolve(res.data);
        } else {
          reject(new Error('HTTP ' + res.statusCode));
        }
      },
      fail(err) {
        reject(new Error(err && err.errMsg ? err.errMsg : '请求失败'));
      }
    });
  });
}

module.exports = {
  PORT,
  ping: () => request('GET', '/api/ping'),
  status: () => request('GET', '/api/status'),
  setEmotion: (name) => request('POST', '/api/emotion', { name }),
  setVolume: (value) => request('POST', '/api/volume', { value }),
  setBrightness: (value) => request('POST', '/api/brightness', { value }),
  say: (text) => request('POST', '/api/say', { text }),
  look: (pan) => request('POST', '/api/look', { pan }),
  setAlarm: (time, repeat, label) => request('POST', '/api/alarm/set', { time, repeat, label }),
  listAlarms: () => request('GET', '/api/alarm/list'),
  cancelAlarm: (payload) => request('POST', '/api/alarm/cancel', payload),
  stopAlarm: () => request('POST', '/api/alarm/stop', {}),
  groove: () => request('GET', '/api/groove'),
  setGroove: (on) => request('POST', '/api/groove', { on }),
  weather: () => request('GET', '/api/weather'),
  setWeatherCity: (payload) => request('POST', '/api/weather/city', typeof payload === 'string' ? { city: payload } : payload),
};
