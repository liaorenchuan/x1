// tft_test.ino
// 1.54 寸 ST7789 SPI TFT IPS (240x240) 测试程序
// 全部接线在同一侧排针，并尽量按屏幕引脚顺序一一对应：
//   屏幕: GND  VCC  SCL  SDA  RST  DC   CS   BL
//   排针: GND  3V3  D15  D2   D4   D5   D18  D19
// 即 GPIO: SCL=15, SDA(MOSI)=2, RST=4, DC=5, CS=18, BL=19
// 注意：这组引脚不是 ESP32 默认 SPI 引脚，需用 SPI.begin() 重映射。

#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>

#define TFT_SCLK 15
#define TFT_MOSI 2
#define TFT_RST  4
#define TFT_DC   5
#define TFT_CS   18
#define TFT_BL   19

Adafruit_ST7789 tft = Adafruit_ST7789(TFT_CS, TFT_DC, TFT_RST);

void setup() {
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);            // 打开背光

  // 把硬件 SPI 映射到自定义引脚（MISO/SS 不用，填 -1）
  // 之后 tft.init() 内部再调用 SPI.begin() 会直接返回，不会改回默认引脚
  SPI.begin(TFT_SCLK, -1, TFT_MOSI, -1);

  tft.init(240, 240);                    // 1.54 寸 ST7789: 240x240
  tft.setRotation(0);
  tft.fillScreen(ST77XX_BLACK);

  tft.setTextColor(ST77XX_CYAN);
  tft.setTextSize(2);
  tft.setCursor(30, 60);
  tft.println("Hello ESP32");

  tft.setTextColor(ST77XX_YELLOW);
  tft.setTextSize(1);
  tft.setCursor(40, 100);
  tft.println("ST7789 1.54\" 240x240");

  // 红绿蓝三个色块，顺便检查颜色是否正常
  tft.fillRect(30, 130, 40, 40, ST77XX_RED);
  tft.fillRect(100, 130, 40, 40, ST77XX_GREEN);
  tft.fillRect(170, 130, 40, 40, ST77XX_BLUE);
}

void loop() {
}
