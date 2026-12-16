# 06 嵌入式计算（ESP32 / Arduino）

这学期用 Arduino 写的 ESP32 实验程序，开发板是 DOIT ESP32 DevKit V1（30 针）。

## 里面有什么

- `projects/`：三个基础实验
  - `hello_test`：GPIO2 上的板载 LED 每 0.5 秒闪一次，串口打印
  - `gpio2_test`：只翻转 GPIO2，不用串口，确认 LED 在哪
  - `tft_test`：ST7789 屏幕显示测试文字和红绿蓝色块
- `docs/esp32-notes.md`：开发板、排针、屏幕接线和踩坑的笔记
- `tools/gen_cn_font.ps1`：从宋体生成中文点阵字模的脚本

> wifi 信息屏是中期项目，代码放在 [`07-midterm/project/wifi_info`](../07-midterm/project/wifi_info/)。

## 硬件

- 开发板：30 针 ESP32 DevKit V1，USB 转串口 CP210x（COM4）
- 板载 LED：GPIO2，高电平点亮
- 屏幕：1.54 寸 ST7789 SPI IPS，240×240
  - SCL=15，SDA=2，RST=4，DC=5，CS=18，BL=19，VCC=3V3，GND=GND

## 编译烧录

```powershell
$CLI = "D:\d\x1\esp32\tools\arduino-cli\arduino-cli.exe"
& $CLI compile --fqbn esp32:esp32:esp32doit-devkit-v1 --build-path "D:\d\x1\esp32\build\tft_test" "D:\d\x1\06-embedded\projects\tft_test"
& $CLI upload -p COM4 --fqbn esp32:esp32:esp32doit-devkit-v1 --input-dir "D:\d\x1\esp32\build\tft_test"
```

用到的库：Adafruit GFX、Adafruit ST7735 and ST7789。完整的 arduino-cli 工具和资料放在本地的 `esp32/` 目录里，没传到 git。
