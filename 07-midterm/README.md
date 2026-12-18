# 07 中期创客项目：ESP32 WiFi 信息显示屏

代码在 `project/wifi_info/`，日志页面是 `HTMLLog/7.html`。

## 做了什么

ESP32 连上路由器后，把当前的网络信息显示在 1.54 寸 ST7789 屏幕上，全部是中文：

- 网络（SSID）、状态、IP 地址、网关、子网掩码、DNS
- 本机 MAC、路由器 BSSID、信道
- 信号强度 RSSI（dBm），配 4 格信号条和百分比，2 秒刷新一次

连不上的时候显示“连接中…”，连上显示绿色“已连接”，掉线显示红色“已断开”并且每 8 秒自动重连。串口也会打印一份同样的信息。

## 接线

SCL=15，SDA=2，RST=4，DC=5，CS=18，BL=19，VCC=3V3，GND=GND。

## 文件

- `wifi_info.ino`：主程序
- `cn_font.h`：中文点阵字模（宋体 12px / 16px）
- `wifi_config.example.h`：WiFi 名称和密码的模板，复制成 `wifi_config.h` 后自己填

## 备注

- 屏幕脚不是默认 SPI 脚，要先 `SPI.begin(15, -1, 2, -1)`
- Adafruit 的字库没有汉字，界面上的汉字是用字模点阵画的，字库里没有的字会显示成 `?`
- 烧进去测过，能正常连上，RSSI 大概 -33 ~ -49 dBm，信道 10
