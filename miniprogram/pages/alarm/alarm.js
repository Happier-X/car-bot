const api = require('../../utils/api');

// 设备时间由 OTA 的 server_time 写入，秒数按“墙上时间 + UTC”存放，
// 所以这里必须用 getUTC* 解析，直接 new Date(sec*1000) 会多偏一个时区。
function formatFire(sec) {
  if (!sec) return '--';
  const d = new Date(sec * 1000);
  const now = new Date();
  const pad = (n) => (n < 10 ? '0' + n : '' + n);
  const hh = pad(d.getUTCHours());
  const mm = pad(d.getUTCMinutes());
  const sameDay =
    d.getUTCFullYear() === now.getUTCFullYear() &&
    d.getUTCMonth() === now.getUTCMonth() &&
    d.getUTCDate() === now.getUTCDate();
  const beside = (d.getUTCMonth() + 1) + '/' + d.getUTCDate();
  return (sameDay ? '今天 ' : beside + ' ') + hh + ':' + mm;
}

Page({
  data: {
    connected: false,
    timeSynced: false,
    alarms: [],
    time: '07:30',
    repeatIndex: 0,
    repeats: ['once', 'daily'],
    repeatLabels: ['一次', '每天'],
    label: '',
    error: '',
    notice: ''
  },

  onShow() {
    const app = getApp();
    const device = app.globalData.device;
    if (!device || !device.ip) {
      this.setData({ connected: false, alarms: [], error: '尚未连接设备，请先回到首页连接' });
      return;
    }
    this.setData({ connected: true });
    this.load();
  },

  load() {
    return api.listAlarms()
      .then((res) => {
        if (!res || !res.ok) {
          this.setData({ error: '读取失败：' + ((res && res.error) || '未知错误') });
          return;
        }
        const alarms = (res.alarms || []).map((item) => ({
          id: item.id,
          time: item.time,
          repeat: item.repeat,
          repeatText: item.repeat === 'daily' ? '每天' : '一次',
          label: item.label || '',
          nextText: formatFire(item.next_fire)
        }));
        this.setData({
          alarms,
          timeSynced: !!res.time_synced,
          error: res.time_synced ? '' : '设备时间未同步，暂时不能新建闹钟'
        });
      })
      .catch((err) => this.setData({ error: '连不上机器人：' + err.message }));
  },

  onTime(e) {
    this.setData({ time: e.detail.value });
  },

  onRepeat(e) {
    this.setData({ repeatIndex: Number(e.detail.value) });
  },

  onLabel(e) {
    this.setData({ label: e.detail.value });
  },

  create() {
    const repeat = this.data.repeats[this.data.repeatIndex];
    this.setData({ error: '', notice: '' });
    api.setAlarm(this.data.time, repeat, (this.data.label || '').trim())
      .then((res) => {
        if (res && res.ok) {
          this.setData({ notice: '已添加 ' + this.data.time, label: '' });
          this.load();
        } else {
          this.setData({ error: this.describe(res && res.error) });
        }
      })
      .catch((err) => this.setData({ error: '设置失败：' + err.message }));
  },

  remove(e) {
    const id = e.currentTarget.dataset.id;
    this.setData({ error: '', notice: '' });
    api.cancelAlarm({ id })
      .then((res) => {
        if (res && res.ok) {
          this.setData({ notice: '已取消' });
          this.load();
        } else {
          this.setData({ error: this.describe(res && res.error) });
        }
      })
      .catch((err) => this.setData({ error: '取消失败：' + err.message }));
  },

  stopRing() {
    this.setData({ error: '', notice: '' });
    api.stopAlarm()
      .then(() => this.setData({ notice: '已停止响铃' }))
      .catch((err) => this.setData({ error: '停止失败：' + err.message }));
  },

  describe(code) {
    const map = {
      limit_reached: '最多只能设 5 个闹钟',
      duplicate_alarm: '同一时间、同一种重复方式已经存在',
      invalid_time: '时间格式不对，应为 HH:MM',
      time_not_synced: '设备时间未同步，稍后再试'
    };
    return map[code] || '操作失败：' + (code || '未知错误');
  }
});
