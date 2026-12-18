// dht11.cpp
// DHT11 单总线时序：主机拉低 ≥18ms 起始 -> DHT11 应答 80us 低 + 80us 高
// 之后 40 位数据：每位先 50us 低电平，再高电平（26~28us 为 0，70us 为 1）

#include "dht11.h"

// 等待引脚变为指定电平，超时返回 false
static bool waitLevel(uint8_t pin, uint8_t level, uint16_t timeoutUs) {
  while (digitalRead(pin) != level) {
    if (timeoutUs-- == 0) return false;
    delayMicroseconds(1);
  }
  return true;
}

// 发送起始信号并等待 DHT11 应答结束
static bool dht11Start(uint8_t pin) {
  pinMode(pin, OUTPUT);
  digitalWrite(pin, LOW);
  delay(20);                  // 拉低至少 18ms
  digitalWrite(pin, HIGH);
  delayMicroseconds(30);      // 主机拉高 20~40us
  pinMode(pin, INPUT_PULLUP);

  if (!waitLevel(pin, LOW, 200)) return false;   // DHT11 拉低 80us 应答
  if (!waitLevel(pin, HIGH, 200)) return false;  // 再拉高 80us
  if (!waitLevel(pin, LOW, 200)) return false;   // 进入第一位数据的 50us 低电平
  return true;
}

// 读取一位
static bool dht11ReadBit(uint8_t pin, uint8_t *bit) {
  if (!waitLevel(pin, HIGH, 200)) return false;  // 等 50us 低电平结束
  delayMicroseconds(40);                         // 40us 后采样：仍为高则是 1
  *bit = digitalRead(pin) ? 1 : 0;
  if (!waitLevel(pin, LOW, 200)) return false;   // 等这一位的高电平结束
  return true;
}

static bool dht11ReadByte(uint8_t pin, uint8_t *out) {
  uint8_t v = 0;
  for (uint8_t i = 0; i < 8; i++) {
    uint8_t b;
    if (!dht11ReadBit(pin, &b)) return false;
    v = (v << 1) | b;
  }
  *out = v;
  return true;
}

bool dht11Read(uint8_t pin, int *tempC, int *humiPct) {
  uint8_t buf[5];

  noInterrupts();  // 时序敏感，读取期间关闭中断
  bool ok = dht11Start(pin);
  for (uint8_t i = 0; i < 5 && ok; i++) {
    ok = dht11ReadByte(pin, &buf[i]);
  }
  interrupts();

  if (!ok) return false;
  // 校验和：前 4 字节之和的低 8 位应等于第 5 字节
  if ((uint8_t)(buf[0] + buf[1] + buf[2] + buf[3]) != buf[4]) return false;

  *humiPct = buf[0];
  *tempC = buf[2];
  return true;
}

bool dht11Init(uint8_t pin) {
  pinMode(pin, OUTPUT);
  digitalWrite(pin, HIGH);
  delay(1000);  // 上电后等待 1 秒，DHT11 稳定
  pinMode(pin, INPUT_PULLUP);
  int t, h;
  return dht11Read(pin, &t, &h);
}
