// wifi_info.ino
// 连接路由器，并在 1.54 寸 ST7789 (240x240) 屏幕上用中文显示 WiFi 连接信息：
//   网络 / 状态 / IP地址 / 网关 / 子网掩码 / DNS / 本机MAC / BSSID / 信道 / 信号
//   信号强度每 2 秒刷新一次，并配有 4 格信号条和百分比
// 接线与 tft_test 相同（同一侧排针）：
//   GND  VCC  SCL  SDA  RST  DC   CS   BL
//   GND  3V3  D15  D2   D4   D5   D18  D19   -> GPIO: SCL=15, MOSI=2, RST=4, DC=5, CS=18, BL=19
// 注意：
//   - WiFi 名称/密码在 wifi_config.h 里修改
//   - 中文字模在 cn_font.h（由 tools\gen_cn_font.ps1 从宋体生成，界面汉字缺了要重新生成）

#include <SPI.h>
#include <WiFi.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include "wifi_config.h"
#include "cn_font.h"

// ---- 屏幕引脚 ----
#define TFT_SCLK 15
#define TFT_MOSI 2
#define TFT_RST  4
#define TFT_DC   5
#define TFT_CS   18
#define TFT_BL   19

Adafruit_ST7789 tft = Adafruit_ST7789(TFT_CS, TFT_DC, TFT_RST);

// ---- 颜色 (RGB565) ----
#define COLOR_BG       0x0000  // 黑
#define COLOR_HEADER   0x023F  // 深蓝标题栏
#define COLOR_LABEL    0x8410  // 灰（标签）
#define COLOR_VALUE    0xFFFF  // 白（数值）
#define COLOR_DIV      0x3186  // 深灰分隔线
#define COLOR_GREEN    ST77XX_GREEN
#define COLOR_YELLOW   ST77XX_YELLOW
#define COLOR_RED      ST77XX_RED
#define COLOR_BAR_OFF  0x4208  // 信号条未点亮部分

// ---- 布局（240x240，中文字高 12px，行距 16px）----
#define LABEL_X     4     // 标签列（最长 "子网掩码" 48px）
#define VALUE_X     56    // 数值列
#define ROW_SSID    34
#define ROW_STATUS  50
#define DIV1_Y      64
#define ROW_IP      68
#define ROW_GW      84
#define ROW_MASK    100
#define ROW_DNS     116
#define DIV2_Y      130
#define ROW_MAC     134
#define ROW_BSSID   150
#define ROW_CH      166
#define ROW_RSSI    182
#define BARS_TOP    198   // 信号条区域顶部
#define BARS_BOTTOM 222   // 信号条基线

enum ConnState { ST_CONNECTING, ST_CONNECTED };
ConnState state = ST_CONNECTING;

unsigned long lastRssiUpdate = 0;   // 上次刷新 RSSI 的时间
unsigned long lastReconnect = 0;    // 上次尝试重连的时间
unsigned long lastDot = 0;          // 连接动画计时
int dotCount = 0;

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

// 字符串显示宽度：ASCII 6px，汉字 12px（未知汉字按 6px 的 '?' 算）
int textWidth(const String &s) {
  int w = 0;
  unsigned int i = 0;
  while (i < s.length()) {
    uint32_t cp = utf8Next(s, i);
    if (cp < 0x80) w += 6;
    else w += findGlyph12(cp) ? 12 : 6;
  }
  return w;
}

// 截断到不超过 maxPx 像素宽，超长时末尾显示 "~"
String fitText(const String &s, int maxPx) {
  int w = 0;
  unsigned int i = 0;
  String out;
  while (i < s.length()) {
    unsigned int start = i;
    uint32_t cp = utf8Next(s, i);
    int cw = (cp < 0x80) ? 6 : (findGlyph12(cp) ? 12 : 6);
    if (w + cw > maxPx) {
      if (w + 6 <= maxPx) out += '~';
      break;
    }
    for (unsigned int k = start; k < i; k++) out += s[k];
    w += cw;
  }
  return out;
}

// 正文文字：ASCII 用内置 6x8 字体（下移 2px 与 12px 汉字居中对齐），汉字用 12x12 点阵
// y 为 12px 行顶，返回结束时的 x 坐标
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
        // 字库里没有的汉字（比如中文 SSID 里的字）显示为 '?'
        tft.drawChar(x, y + 2, '?', fg, bg, 1);
        x += 6;
      }
    }
  }
  return x;
}

// 标题文字：16x16 点阵
void drawText16(int x, int y, const String &s, uint16_t fg, uint16_t bg) {
  unsigned int i = 0;
  while (i < s.length()) {
    uint32_t cp = utf8Next(s, i);
    const CnGlyph16 *g = findGlyph16(cp);
    if (g) {
      tft.drawBitmap(x, y, g->bmp, 16, 16, fg, bg);
      x += 16;
    }
  }
}

// ===================== 界面绘制 =====================

// RSSI -> 信号质量百分比 0~100（-50dBm 及以上约 100%，-90dBm 约 20%）
int signalQuality(int rssi) {
  return constrain(2 * (rssi + 100), 0, 100);
}

uint16_t qualityColor(int q) {
  if (q >= 70) return COLOR_GREEN;
  if (q >= 40) return COLOR_YELLOW;
  return COLOR_RED;
}

// 画一整行：标签（灰）+ 数值（指定颜色）
void drawRow(int y, const char *label, const String &value, uint16_t valueColor) {
  tft.fillRect(0, y - 1, 240, 14, COLOR_BG);
  drawText12(LABEL_X, y, String(label), COLOR_LABEL, COLOR_BG);
  drawText12(VALUE_X, y, value, valueColor, COLOR_BG);
}

void drawStatus(const String &status, uint16_t color) {
  drawRow(ROW_STATUS, "状态", status, color);
}

// 画 4 格信号条 + 大号百分比
void drawBars(int quality) {
  tft.fillRect(0, BARS_TOP, 240, 240 - BARS_TOP, COLOR_BG);

  int active;
  if (quality >= 75) active = 4;
  else if (quality >= 50) active = 3;
  else if (quality >= 25) active = 2;
  else if (quality > 0) active = 1;
  else active = 0;

  const int heights[4] = {8, 12, 16, 20};
  uint16_t barColor = qualityColor(quality);
  for (int i = 0; i < 4; i++) {
    int x = 6 + i * 20;
    int h = heights[i];
    tft.fillRect(x, BARS_BOTTOM - h, 16, h, (i < active) ? barColor : COLOR_BAR_OFF);
  }

  char buf[8];
  snprintf(buf, sizeof(buf), "%d%%", quality);
  tft.setTextSize(2);
  tft.setTextColor(barColor, COLOR_BG);
  tft.setCursor(100, 202);
  tft.print(buf);
}

// 刷新信号行 + 信号条
void drawRssi() {
  int rssi = WiFi.RSSI();
  int q = signalQuality(rssi);
  char buf[16];
  snprintf(buf, sizeof(buf), "%d dBm", (int)rssi);
  drawRow(ROW_RSSI, "信号", buf, COLOR_VALUE);
  drawBars(q);
}

// 未连接时的占位内容
void drawPlaceholders() {
  drawRow(ROW_IP, "IP地址", "--", COLOR_LABEL);
  drawRow(ROW_GW, "网关", "--", COLOR_LABEL);
  drawRow(ROW_MASK, "子网掩码", "--", COLOR_LABEL);
  drawRow(ROW_DNS, "DNS", "--", COLOR_LABEL);
  drawRow(ROW_MAC, "本机MAC", WiFi.macAddress(), COLOR_VALUE);
  drawRow(ROW_BSSID, "BSSID", "--", COLOR_LABEL);
  drawRow(ROW_CH, "信道", "--", COLOR_LABEL);
  drawRow(ROW_RSSI, "信号", "--", COLOR_LABEL);
  tft.fillRect(0, BARS_TOP, 240, 240 - BARS_TOP, COLOR_BG);
}

// 已连接：显示全部信息
void drawConnectedInfo() {
  drawRow(ROW_SSID, "网络", fitText(WiFi.SSID(), 240 - VALUE_X - 4), COLOR_VALUE);
  drawStatus("已连接", COLOR_GREEN);
  drawRow(ROW_IP, "IP地址", WiFi.localIP().toString(), COLOR_VALUE);
  drawRow(ROW_GW, "网关", WiFi.gatewayIP().toString(), COLOR_VALUE);
  drawRow(ROW_MASK, "子网掩码", WiFi.subnetMask().toString(), COLOR_VALUE);
  drawRow(ROW_DNS, "DNS", WiFi.dnsIP(0).toString(), COLOR_VALUE);
  drawRow(ROW_MAC, "本机MAC", WiFi.macAddress(), COLOR_VALUE);
  drawRow(ROW_BSSID, "BSSID", WiFi.BSSIDstr(), COLOR_VALUE);

  char buf[12];
  snprintf(buf, sizeof(buf), "%d", (int)WiFi.channel());
  drawRow(ROW_CH, "信道", buf, COLOR_VALUE);

  drawRssi();

  // 串口同步打印一份，方便电脑端核对
  Serial.println();
  Serial.println("=== WiFi connected ===");
  Serial.print("SSID:   "); Serial.println(WiFi.SSID());
  Serial.print("IP:     "); Serial.println(WiFi.localIP());
  Serial.print("Gateway:"); Serial.println(WiFi.gatewayIP());
  Serial.print("Mask:   "); Serial.println(WiFi.subnetMask());
  Serial.print("DNS:    "); Serial.println(WiFi.dnsIP(0));
  Serial.print("MAC:    "); Serial.println(WiFi.macAddress());
  Serial.print("BSSID:  "); Serial.println(WiFi.BSSIDstr());
  Serial.print("Channel:"); Serial.println(WiFi.channel());
  Serial.print("RSSI:   "); Serial.print(WiFi.RSSI()); Serial.println(" dBm");
}

void setup() {
  Serial.begin(115200);

  // 屏幕初始化（同 tft_test）
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);            // 打开背光
  SPI.begin(TFT_SCLK, -1, TFT_MOSI, -1); // 硬件 SPI 重映射到自定义引脚
  tft.init(240, 240);
  tft.setRotation(0);
  tft.fillScreen(COLOR_BG);

  // 顶部标题栏："WiFi 信息" 居中（"WiFi " 为 12px 大字，信息 为 16px 点阵）
  tft.fillRect(0, 0, 240, 28, COLOR_HEADER);
  tft.setTextSize(2);
  tft.setTextColor(COLOR_VALUE, COLOR_HEADER);
  tft.setCursor(74, 6);
  tft.print("WiFi ");
  drawText16(74 + 60, 6, "信息", COLOR_VALUE, COLOR_HEADER);

  // 分隔线
  tft.drawFastHLine(6, DIV1_Y, 228, COLOR_DIV);
  tft.drawFastHLine(6, DIV2_Y, 228, COLOR_DIV);

  // 先显示基础信息与连接中状态
  drawRow(ROW_SSID, "网络", fitText(String(WIFI_SSID), 240 - VALUE_X - 4), COLOR_VALUE);
  drawStatus("连接中", COLOR_YELLOW);
  drawPlaceholders();

  // 开始连接 WiFi（2.4GHz）
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("esp32-wifi-info");
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  lastReconnect = millis();
  lastDot = millis();
}

void loop() {
  unsigned long now = millis();

  if (WiFi.status() == WL_CONNECTED) {
    if (state != ST_CONNECTED) {
      state = ST_CONNECTED;
      drawConnectedInfo();
      lastRssiUpdate = now;
    } else if (now - lastRssiUpdate >= 2000) {
      // 每 2 秒刷新信号强度 / 信号条
      lastRssiUpdate = now;
      drawRssi();
    }
  } else {
    if (state == ST_CONNECTED) {
      // 刚掉线
      state = ST_CONNECTING;
      drawStatus("已断开", COLOR_RED);
      drawPlaceholders();
      lastReconnect = now;
      lastDot = now;
      dotCount = 0;
      Serial.println("WiFi disconnected");
    }

    // "连接中..." 动画，每 0.5 秒加一个点
    if (now - lastDot >= 500) {
      lastDot = now;
      String s = "连接中";
      for (int i = 0; i < dotCount; i++) s += ".";
      drawStatus(s, COLOR_YELLOW);
      dotCount = (dotCount + 1) % 4;
    }

    // 每 8 秒重试一次连接
    if (now - lastReconnect >= 8000) {
      lastReconnect = now;
      WiFi.disconnect();
      WiFi.begin(WIFI_SSID, WIFI_PASS);
    }
  }

  delay(20);
}
