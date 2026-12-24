<template>
  <view class="screen" :class="{ 'screen-alert': thresholdAlert }">
    <view class="top">
      <text class="topic">ESP32 / water</text>
      <text class="title">室内环境监测</text>
      <text class="status" aria-live="polite">{{ status }}</text>
    </view>

    <view v-if="sample && sample.demo" class="notice">演示模式 · 下列数值为模拟数据</view>
    <view v-if="thresholdAlert" class="notice">超过阈值 · {{ thresholdAlert }}</view>

    <view class="grid">
      <view class="card">
        <text class="label">温度</text>
        <text class="value">{{ metric('temp') }}<text class="unit"> °C</text></text>
      </view>
      <view class="card">
        <text class="label">相对湿度</text>
        <text class="value">{{ metric('rh') }}<text class="unit"> %</text></text>
      </view>
    </view>
    <view class="card gas-card">
      <text class="label">MQ‑2 气体响应</text>
      <text class="value">{{ sample ? sample.adc : '—' }}<text class="unit"> / 4095 ADC</text></text>
      <text class="detail">{{ gasStatus }}</text>
    </view>
    <view class="footer">
      <text>{{ sample ? '云端记录 · ' + sample.time : '等待第一条监测记录' }}</text>
      <button size="mini" :disabled="busy" @click="refresh">刷新</button>
    </view>
  </view>
</template>

<script>
import { uid } from '../../bemfa.local.js'

const thresholds = [
  { key: 'temp', limit: 30, label: '温度 > 30 °C' },
  { key: 'rh', limit: 80, label: '湿度 > 80% RH' },
  { key: 'adc', limit: 2000, label: 'ADC > 2000' }
]
const endpoint = 'https://apis.bemfa.com/va/getmsg'
const isFlag = value => value === 0 || value === 1
const isAdc = value => Number.isInteger(value) && value >= 0 && value <= 4095

function parseRecord(record) {
  if (!record || typeof record.msg !== 'string') return null
  let value
  try {
    value = JSON.parse(record.msg)
  } catch (_) {
    return null
  }
  const epoch = Number(record.unix)
  const timestamp = epoch > 1e12 ? epoch : epoch * 1000
  if (!value || value.v !== 1 || !isAdc(value.adc) || !isAdc(value.base)
      || !['ready', 'gas', 'alert', 'demo'].every(key => isFlag(value[key]))
      || !(value.temp === null || Number.isFinite(value.temp))
      || !(value.rh === null || (Number.isFinite(value.rh) && value.rh >= 0 && value.rh <= 100))
      || !Number.isFinite(timestamp) || timestamp <= 0) return null
  return { ...value, timestamp, time: record.time || new Date(timestamp).toLocaleString() }
}

export default {
  data() {
    return { sample: null, now: Date.now(), message: '', busy: false, alertActive: false }
  },
  computed: {
    fresh() {
      return !this.message && this.sample && Math.abs(this.now - this.sample.timestamp) <= 20000
    },
    thresholdAlert() {
      if (!this.fresh) return ''
      return thresholds
        .filter(({ key, limit }) => Number.isFinite(this.sample[key]) && this.sample[key] > limit)
        .map(({ label }) => label)
        .join('、')
    },
    status() {
      if (this.message) return this.message
      if (!this.sample) return '正在等待设备数据'
      if (!this.fresh) return '历史数据 · 超过 20 秒未更新或手机时间有偏差'
      if (this.sample.temp === null) return 'AHT20 读取失败'
      return '数据正在更新'
    },
    gasStatus() {
      if (!this.sample) return '显示 12 位相对读数'
      if (!this.sample.ready) return '预热及建立基线中'
      const { adc, base, gas } = this.sample
      return '基线 ' + base + ' · 差值 ' + (adc - base) + (gas ? ' · 响应升高' : '')
    }
  },
  onShow() {
    this.refresh()
    this.pollTimer = setInterval(() => this.refresh(), 5000)
    this.clockTimer = setInterval(() => { this.now = Date.now() }, 1000)
  },
  onHide() { this.stop() },
  onUnload() { this.stop() },
  methods: {
    metric(key) {
      const value = this.sample && this.sample[key]
      return Number.isFinite(value) ? value.toFixed(1) : '—'
    },
    stop() {
      clearInterval(this.pollTimer)
      clearInterval(this.clockTimer)
      const request = this.requestTask
      this.requestTask = null
      this.busy = false
      if (request) request.abort()
    },
    refresh() {
      if (this.busy) return
      this.busy = true
      const request = uni.request({
        url: endpoint,
        data: { uid, topic: 'water', type: 3, num: 1 },
        timeout: 8000,
        success: ({ statusCode, data }) => {
          if (this.requestTask !== request) return
          if (statusCode !== 200 || !data || data.code !== 0) {
            this.message = data && data.code === 40004 ? '请检查巴法云私钥和主题' : '巴法云读取失败'
            return
          }
          const record = Array.isArray(data.data) && data.data[0]
          const sample = parseRecord(record)
          if (!sample) {
            this.sample = null
            this.message = record ? '主题最新消息不是本项目的数据格式' : '主题暂无数据'
            return
          }
          this.now = Date.now()
          this.sample = sample
          this.message = ''
          if (this.fresh) {
            const active = sample.alert === 1
            // #ifdef APP-PLUS
            if (active && !this.alertActive) uni.vibrateLong({})
            // #endif
            this.alertActive = active
          }
        },
        fail: () => {
          if (this.requestTask === request) this.message = '网络请求失败 · 正在重试'
        },
        complete: () => {
          if (this.requestTask === request) {
            this.requestTask = null
            this.busy = false
          }
        }
      })
      this.requestTask = request
    }
  }
}
</script>

<style scoped>
.screen { min-height: 100vh; box-sizing: border-box; background: #f3f6f5; color: #142a25; padding: 48rpx 32rpx; }
.top { display: flex; flex-direction: column; padding: 36rpx 32rpx; border-radius: 28rpx; background: #163f35; color: #fff; }
.topic { font-size: 22rpx; color: #a8d6c9; letter-spacing: 2rpx; }
.title { font-size: 48rpx; font-weight: 700; margin: 14rpx 0; }
.status { font-size: 26rpx; color: #ddebe5; }
.grid { display: flex; gap: 20rpx; margin-top: 24rpx; }
.card { flex: 1; min-width: 0; display: flex; flex-direction: column; border-radius: 24rpx; background: #fff; padding: 28rpx; }
.gas-card { margin-top: 20rpx; }
.label, .detail { font-size: 25rpx; color: #486058; }
.value { font-size: 54rpx; font-weight: 700; margin: 12rpx 0; font-variant-numeric: tabular-nums; }
.unit { font-size: 23rpx; font-weight: 400; color: #486058; }
.notice { margin-top: 18rpx; padding: 20rpx 24rpx; border-radius: 16rpx; background: #fff1d8; color: #693e0b; font-size: 26rpx; }
.footer { margin: 28rpx 0; display: flex; gap: 12rpx; justify-content: space-between; align-items: center; font-size: 23rpx; color: #486058; }
.footer button { margin: 0; flex-shrink: 0; }
.screen-alert { background: #ac1929; color: #fff; }
.screen-alert .top { background: #710f1c; }
.screen-alert .topic, .screen-alert .status { color: #ffe4e8; }
.screen-alert .card, .screen-alert .notice { background: #fff1f2; color: #661320; }
.screen-alert .label, .screen-alert .unit, .screen-alert .detail { color: #792533; }
</style>
