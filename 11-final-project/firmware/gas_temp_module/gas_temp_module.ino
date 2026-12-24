// gas_temp_module.ino
// 期末项目：气体与温度检测模块（ESP32 DevKit V1）
//
// 功能：
//   - 气体传感器（MQ-2 类，模拟输出）接 GPIO34，读取 ADC 原始值和电压
//   - 温度传感器 DHT11（DATA）接 GPIO27，读取温度与湿度
//   - 1.54 寸 ST7789 240x240 屏幕用中文显示：气体读数、电压、温度、湿度、阈值、状态
//   - 气体读数或温度超过阈值时：蜂鸣器（GPIO25）响，屏幕底部红色显示“报警”
//   - 串口 115200 同步输出一份数据
//
// 接线与说明见仓库 11-final-project/README.md；屏幕接线与 esp32/projects/tft_test 相同
// 中文字模 cn_font.h 由 esp32/tools/gen_cn_font.ps1 生成

#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include "dht11.h"
#include "cn_font.h"

// ---- 屏幕引脚 ----
#define TFT_SCLK 15
#define TFT_MOSI 2
#define TFT_RST  4
#define TFT_DC   5
#define TFT_CS   18
#define TFT_BL   19

// ---- 传感器与报警引脚 ----
#define GAS_PIN    34   // 气体传感器 AO（ADC1，经分压后电压不超过 3.3V）
#define DHT_PIN    27   // DHT11 DATA
#define BUZZER_PIN 25   // 蜂鸣器（高电平响）

// ---- 报警阈值 ----
#define GAS_THRESHOLD_ADC 2000   // 气体 ADC 原始值阈值（0~4095）
#define TEMP_THRESHOLD_C  35     // 温度阈值（摄氏度）

// ---- 颜色 (RGB565) ----
#define COLOR_BG        0x0000
#define COLOR_HEADER    0x023F
#define COLOR_LABEL     0x8410
#define COLOR_VALUE     0xFFFF
#define COLOR_DIV       0x3186
#define COLOR_GREEN     ST77XX_GREEN
#define COLOR_YELLOW    ST77XX_YELLOW
#define COLOR_RED       ST77XX_RED
#define COLOR_GREEN_BG  0x0320   // 深绿（正常状态横幅）

Adafruit_ST7789 tft = Adafruit_ST7789(TFT_CS, TFT_DC, TFT_RST);

// ---- 布局（240x240，中文字高 12px，行距 16px）----
#define LABEL_X    4
#define VALUE_X    56
#define ROW_GAS    34
#define ROW_VOLT   50
#define ROW_TEMP   66
#define ROW_HUM    82
#define ROW_GT     98
#define ROW_TT     114
#define DIV_Y      130
#define ROW_STATE  136
#define ROW_BUZZ   152
#define BANNER_Y   176
#define BANNER_H   52

// ===================== 中文点阵文字 =====================

// 解码一个 UTF-8 字符，返回码点并推进下标 i
uint32_t utf8Next(const String &s, unsigned int &i) {
  uint8_t c = (uint8_t)s[i];
  if (c < 0x80) { i += 1; return c; }
  if ((c & 0xE0) == 0xC0 && i + 1 < s.length()) {
    uint32_t cp = ((c & 0x1F) << 6) | ((uint8_t)s[i + 1] & 0x3F);
    i += 2;
    return cp;
  }
  if ((c & 0xF0) == 0xE0 && i + 2 < s.length()) {
    uint32_t cp = ((c & 0x0F) << 12) | (((uint8_t)s[i + 1] & 0x3F) << 6) |
                  ((uint8_t)s[i + 2] & 0x3F);
    i += 3;
    return cp;
  }
  if ((c & 0xF8) == 0xF0 && i + 3 < s.length()) {
    uint32_t cp = ((c & 0x07) << 18) | (((uint8_t)s[i + 1] & 0x3F) << 12) |
                  (((uint8_t)s[i + 2] & 0x3F) << 6) | ((uint8_t)s[i + 3] & 0x3F);
    i += 4;
    return cp;
  }
  i += 1;
  return 0xFFFD;  // 非法字节
}

const CnGlyph12 *findGlyph12(uint32_t cp) {
  for (size_t i = 0; i < sizeof(CN_FONT_12) / sizeof(CN_FONT_12[0]); i++) {
    if (CN_FONT_12[i].cp == cp) return &CN_FONT_12[i];
  }
  return nullptr;
}

const CnGlyph16 *findGlyph16(uint32_t cp) {
  for (size_t i = 0; i < sizeof(CN_FONT_16) / sizeof(CN_FONT_16[0]); i++) {
    if (CN_FONT_16[i].cp == cp) return &CN_FONT_16[i];
  }
  return nullptr;
}

// 正文文字：ASCII 用内置 6x8 字体（下移 2px 对齐），汉字用 12x12 点阵
int drawText12(int x, int y, const String &s, uint16_t fg, uint16_t bg) {
  unsigned int i = 0;
  while (i < s.length()) {
    uint32_t cp = utf8Next(s, i);
    if (cp == '\n' || cp == '\r') continue;
    if (cp < 0x80) {
      tft.drawChar(x, y + 2, (char)cp, fg, bg, 1);
      x += 6;
    } else {
      const CnGlyph12 *g = findGlyph12(cp);
      if (g) {
        tft.drawBitmap(x, y, g->bmp, 12, 12, fg, bg);
        x += 12;
      } else {
        tft.drawChar(x, y + 2, '?', fg, bg, 1);
        x += 6;
      }
    }
  }
  return x;
}

// 大号标题/横幅文字：16x16 点阵
int drawText16(int x, int y, const String &s, uint16_t fg, uint16_t bg) {
  unsigned int i = 0;
  while (i < s.length()) {
    uint32_t cp = utf8Next(s, i);
    const CnGlyph16 *g = findGlyph16(cp);
    if (g) {
      tft.drawBitmap(x, y, g->bmp, 16, 16, fg, bg);
      x += 16;
    }
  }
  return x;
}

// ===================== 界面绘制 =====================

// 画一整行：标签（灰）+ 数值（指定颜色）
void drawRow(int y, const char *label, const String &value, uint16_t valueColor) {
  tft.fillRect(0, y - 1, 240, 14, COLOR_BG);
  drawText12(LABEL_X, y, String(label), COLOR_LABEL, COLOR_BG);
  drawText12(VALUE_X, y, value, valueColor, COLOR_BG);
}

// 底部状态横幅：正常（绿底）/ 报警（红底）
void drawBanner(bool alarm) {
  tft.fillRect(8, BANNER_Y, 224, BANNER_H, alarm ? COLOR_RED : COLOR_GREEN_BG);
  String text = alarm ? "报警" : "正常";
  int x = (240 - 32) / 2;              // 2 个 16px 汉字
  int y = BANNER_Y + (BANNER_H - 16) / 2;
  drawText16(x, y, text, COLOR_VALUE, alarm ? COLOR_RED : COLOR_GREEN_BG);
}

void drawInitialScreen() {
  tft.fillRect(0, 0, 240, 28, COLOR_HEADER);
  drawText16((240 - 64) / 2, 6, "环境检测", COLOR_VALUE, COLOR_HEADER);

  tft.drawFastHLine(6, DIV_Y, 228, COLOR_DIV);

  drawRow(ROW_GAS, "气体", "--", COLOR_LABEL);
  drawRow(ROW_VOLT, "电压", "--", COLOR_LABEL);
  drawRow(ROW_TEMP, "温度", "--", COLOR_LABEL);
  drawRow(ROW_HUM, "湿度", "--", COLOR_LABEL);
  drawRow(ROW_GT, "气体阈值", String(GAS_THRESHOLD_ADC), COLOR_LABEL);
  drawRow(ROW_TT, "温度阈值", String(TEMP_THRESHOLD_C) + " C", COLOR_LABEL);
  drawRow(ROW_STATE, "状态", "--", COLOR_LABEL);
  drawRow(ROW_BUZZ, "蜂鸣器", "--", COLOR_LABEL);
  drawBanner(false);
}

void setup() {
  Serial.begin(115200);

  // 蜂鸣器初始关闭
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  // 气体传感器 ADC：12 位分辨率，11dB 衰减（量程约 0~3.1V）
  analogReadResolution(12);
  analogSetPinAttenuation(GAS_PIN, ADC_11db);

  // 屏幕初始化（同 tft_test）
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);
  SPI.begin(TFT_SCLK, -1, TFT_MOSI, -1);
  tft.init(240, 240);
  tft.setRotation(0);
  tft.fillScreen(COLOR_BG);

  drawInitialScreen();

  // DHT11 初始化（内部会等 1 秒）
  dht11Init(DHT_PIN);

  Serial.println();
  Serial.println("=== 气体与温度检测模块 启动 ===");
}

void loop() {
  // 1. 采集气体传感器
  int gasRaw = analogRead(GAS_PIN);                         // 0~4095
  float gasVolt = analogReadMilliVolts(GAS_PIN) / 1000.0f;  // 伏特

  // 2. 采集 DHT11 温度/湿度
  int tempC = 0, humiPct = 0;
  bool dhtOk = dht11Read(DHT_PIN, &tempC, &humiPct);

  // 3. 报警判断
  bool gasAlarm = gasRaw > GAS_THRESHOLD_ADC;
  bool tempAlarm = dhtOk && tempC >= TEMP_THRESHOLD_C;
  bool alarm = gasAlarm || tempAlarm;
  digitalWrite(BUZZER_PIN, alarm ? HIGH : LOW);

  // 4. 刷新屏幕
  drawRow(ROW_GAS, "气体", String(gasRaw), gasAlarm ? COLOR_RED : COLOR_VALUE);

  char buf[16];
  snprintf(buf, sizeof(buf), "%.2f V", gasVolt);
  drawRow(ROW_VOLT, "电压", buf, COLOR_VALUE);

  if (dhtOk) {
    drawRow(ROW_TEMP, "温度", String(tempC) + " C", tempAlarm ? COLOR_RED : COLOR_VALUE);
    drawRow(ROW_HUM, "湿度", String(humiPct) + " %", COLOR_VALUE);
  } else {
    drawRow(ROW_TEMP, "温度", "读取失败", COLOR_YELLOW);
    drawRow(ROW_HUM, "湿度", "--", COLOR_LABEL);
  }

  drawRow(ROW_STATE, "状态", alarm ? "报警" : "正常", alarm ? COLOR_RED : COLOR_GREEN);
  drawRow(ROW_BUZZ, "蜂鸣器", alarm ? "开启" : "关闭", alarm ? COLOR_RED : COLOR_VALUE);
  drawBanner(alarm);

  // 5. 串口输出
  Serial.printf("气体ADC=%d (%.2fV)  温度=%dC  湿度=%d%%  报警=%s\r\n",
                gasRaw, gasVolt, dhtOk ? tempC : -99, dhtOk ? humiPct : -1,
                alarm ? "YES" : "NO");

  delay(2000);  // 每 2 秒检测一次
}
