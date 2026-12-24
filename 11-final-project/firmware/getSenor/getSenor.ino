// getSenor.ino
// 期末项目 云端监测版（ESP32 DevKit V1）：AHT20 温湿度 + MQ-2 气体 + 巴法云上报
//
// 接线（DevKit V1 30 针）：
//   AHT20   SDA=GPIO21(D21)  SCL=GPIO22(D22)  VCC=3V3  GND=GND
//   MQ-2    AO=GPIO4(D4，ADC1，5V 供电时 AO 需分压到 3.3V 以内)  VCC=VIN  GND=GND
//   按键    GPIO17(TX2) 另一端接 GND（按下进入 30 秒演示模式）
//   LED     GPIO18(D18) 经限流电阻到 GND（报警时点亮）
//
// 说明：GPIO8/9 是 ESP32 模组内部 Flash 引脚，DevKit V1 排针未引出，不能接 I2C，
//       所以 AHT20 改用排针上的 GPIO21(SDA)/GPIO22(SCL)。
// 工作流程：每 2 秒采样一次，预热 20 秒后取 8 个样本作为气体基线，每 5 秒通过
//           TCP 上报到巴法云主题 water；WiFi 账号、巴法云 UID 放在 secrets.h（不提交）。

#include <WiFi.h>
#include <Wire.h>
#include "secrets.h"

constexpr uint8_t AHT = 0x38, GAS = 4, LED = 18, BUTTON = 17;
constexpr uint8_t I2C_SDA = 21, I2C_SCL = 22;
constexpr uint32_t SAMPLE_MS = 2000, SEND_MS = 5000, WARMUP_MS = 120000;
constexpr int BASE_SAMPLES = 8;
WiFiClient cloud;
uint32_t bootAt, lastSample, lastSend, lastConnect, demoAt, buttonAt;
bool sampled, waitingAck, demo, lastButton = HIGH, stableButton = HIGH;
bool ahtOk;
float temperature, humidity;
int adc, baseline, baseCount, baseSum;
String reply;
bool replyOverflow;

bool commandAht(const uint8_t *bytes, size_t count) {
  Wire.beginTransmission(AHT);
  Wire.write(bytes, count);
  return Wire.endTransmission() == 0;
}

bool readAht() {
  if (Wire.requestFrom(AHT, uint8_t(1)) != 1) return false;
  if (!(Wire.read() & 8)) {
    const uint8_t init[] = {0xBE, 0x08, 0x00};
    if (!commandAht(init, sizeof init)) return false;
    delay(10);
  }
  const uint8_t trigger[] = {0xAC, 0x33, 0};
  if (!commandAht(trigger, sizeof trigger)) return false;
  delay(85);
  uint8_t data[7];
  if (Wire.requestFrom(AHT, uint8_t(sizeof data)) != sizeof data) return false;
  for (uint8_t &byte : data) byte = Wire.read();
  if ((data[0] & 0x88) != 0x08) return false;
  uint8_t crc = 0xff;
  for (int i = 0; i < 6; ++i) {
    crc ^= data[i];
    for (int bit = 0; bit < 8; ++bit) {
      crc = (crc & 0x80) ? (crc << 1) ^ 0x31 : crc << 1;
    }
  }
  if (crc != data[6]) return false;
  const uint32_t rawRh = (uint32_t(data[1]) << 12) | (uint32_t(data[2]) << 4) | (data[3] >> 4);
  const uint32_t rawT = (uint32_t(data[3] & 15) << 16) | (uint32_t(data[4]) << 8) | data[5];
  humidity = rawRh * (100.0f / 1048576);
  temperature = rawT * (200.0f / 1048576) - 50.0f;
  return true;
}

void sample(uint32_t now) {
  sampled = true;
  lastSample = now;
  ahtOk = readAht();
  int sum = 0;
  for (int i = 0; i < 16; ++i) {
    sum += analogRead(GAS);
    delay(2);
  }
  adc = sum / 16;
  if (now - bootAt >= WARMUP_MS && baseCount < BASE_SAMPLES) {
    baseSum += adc;
    if (++baseCount == BASE_SAMPLES) baseline = baseSum / BASE_SAMPLES;
  }
  if (!ahtOk) Serial.println("AHT20 read/CRC failed");
}

void checkButton(uint32_t now) {
  const bool reading = digitalRead(BUTTON);
  if (reading != lastButton) {
    lastButton = reading;
    buttonAt = now;
  }
  if (reading != stableButton && now - buttonAt >= 35) {
    stableButton = reading;
    if (!stableButton) {
      demo = true;
      demoAt = now;
    }
  }
  if (demo && now - demoAt >= 30000) demo = false;
}

void disconnectCloud() {
  cloud.stop();
  waitingAck = false;
  reply = "";
  replyOverflow = false;
}

void readCloud() {
  for (int budget = 256; budget > 0 && cloud.available(); --budget) {
    const char c = cloud.read();
    if (c == '\r') continue;
    if (c == '\n') {
      if (waitingAck && !replyOverflow && reply.startsWith("cmd=2&res=")) {
        if (reply != "cmd=2&res=1") {
          Serial.println("Bemfa rejected publish; check UID and topic");
          disconnectCloud();
          return;
        }
        waitingAck = false;
        Serial.println("Bemfa publish acknowledged");
      }
      reply = "";
      replyOverflow = false;
    } else if (reply.length() < 96) {
      reply += c;
    } else {
      replyOverflow = true;
    }
  }
}

void publish(uint32_t now, bool ready, int value, int base, bool gasHigh, bool alert) {
  if (WiFi.status() != WL_CONNECTED) {
    if (waitingAck || cloud.connected()) disconnectCloud();
    return;
  }
  readCloud();
  if (waitingAck && now - lastSend >= SEND_MS) {
    Serial.println("Bemfa acknowledgement timeout");
    disconnectCloud();
  }
  if (now - lastSend < SEND_MS) return;
  if (!cloud.connected()) {
    disconnectCloud();
    if (now - lastConnect < SEND_MS) return;
    lastConnect = now;
    if (!cloud.connect("tcp.bemfa.com", 8344, 1500)) {
      Serial.println("Bemfa TCP connection failed");
      return;
    }
  }

  char t[16] = "null", rh[16] = "null";
  if (ahtOk || demo) {
    snprintf(t, sizeof t, "%.1f", demo ? 26.0 : temperature);
    snprintf(rh, sizeof rh, "%.1f", demo ? 78.0 : humidity);
  }
  char payload[180], frame[300];
  snprintf(payload, sizeof payload,
           "{\"v\":1,\"temp\":%s,\"rh\":%s,\"adc\":%d,\"base\":%d,\"ready\":%d,\"gas\":%d,\"alert\":%d,\"demo\":%d}",
           t, rh, value, base, ready, gasHigh, alert, demo);
  const int length = snprintf(frame, sizeof frame, "cmd=2&uid=%s&topic=water&msg=%s\r\n",
                              BEMFA_UID, payload);
  lastSend = millis();
  Serial.println(payload);
  if (length > 0 && length < int(sizeof frame)
      && cloud.write(reinterpret_cast<const uint8_t *>(frame), size_t(length)) == size_t(length)) {
    waitingAck = true;
  } else {
    disconnectCloud();
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(LED, OUTPUT);
  pinMode(BUTTON, INPUT_PULLUP);
  analogReadResolution(12);
  analogSetPinAttenuation(GAS, ADC_11db);
  Wire.begin(I2C_SDA, I2C_SCL, 100000);
  Wire.setTimeOut(50);
  reply.reserve(96);
  bootAt = millis();
  lastSend = lastConnect = bootAt - SEND_MS;
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  delay(100);
}

void loop() {
  const uint32_t now = millis();
  checkButton(now);
  if (!sampled || now - lastSample >= SAMPLE_MS) sample(now);

  const bool ready = demo || baseCount == BASE_SAMPLES;
  const int value = demo ? 1450 : adc;
  const int base = demo ? 800 : baseline;
  const bool gasHigh = ready && value >= base + max(250, base / 5);
  const bool alert = gasHigh && (demo || (ahtOk && humidity >= 70.0f));
  digitalWrite(LED, alert);
  publish(now, ready, value, base, gasHigh, alert);
  delay(10);
}
