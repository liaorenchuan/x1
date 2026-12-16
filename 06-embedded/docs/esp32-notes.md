# ESP32 学习笔记

## 板子

- 开发板：30 针 ESP32 DevKit V1（ESP32-D0WD-V3，4MB Flash）
- 串口芯片 CP210x，电脑上识别为 COM4，波特率 115200
- 板载蓝灯接在 GPIO2，高电平亮；红灯是电源灯，一直亮
- 按键：EN 复位，BOOT 是 GPIO0

## 排针顺序

一侧（有 3V3 / GND）：3V3, GND, D15, D2, D4, RX2(GPIO16), TX2(GPIO17), D5, D18, D19, D21, RX0(GPIO3), TX0(GPIO1), D22, D23

另一侧（从 VIN 开始）：VIN, GND, D13, D12, D14, D27, D26, D25, D33, D32, D35, D34, VN(GPIO39), VP(GPIO36), EN

注意：

- GPIO34、35、36、39 只能输入，没有内部上下拉
- GPIO0、2、5、12、15 是启动配置脚，上电时别乱加电平（GPIO12 上电不要拉高）
- GPIO1、3 是串口 TX/RX（连电脑烧录用），一般别占用

## 屏幕接线（1.54 寸 ST7789，240x240）

| 屏幕引脚 | 接排针 | GPIO | 说明 |
|---|---|---|---|
| GND | GND | - | |
| VCC | 3V3 | - | 只能接 3V3，不能接 5V |
| SCL | D15 | 15 | SPI 时钟 |
| SDA | D2 | 2 | SPI 数据 MOSI（和板载蓝灯共用） |
| RST | D4 | 4 | 复位 |
| DC | D5 | 5 | 数据/命令 |
| CS | D18 | 18 | 片选 |
| BL | D19 | 19 | 背光，高电平亮 |

这组引脚不是默认 SPI 引脚，要先重映射：

```cpp
SPI.begin(15, -1, 2, -1);
tft.init(240, 240);
```

## 踩过的坑

1. 套件里带的原理图是 38 针 CH340C 版本的，和实物 30 针 CP2102 的板子对不上。一开始按图用 GPIO1 点灯没反应，后来查了引脚图才确认板载 LED 接在 GPIO2。
2. 屏幕点不亮：忘了在 `tft.init()` 前调用 `SPI.begin(15, -1, 2, -1)`。
3. 烧录一直卡在 Connecting：按住 BOOT，短按一下 EN，再松开 BOOT 就能下进去。
4. 刷新屏幕时板载蓝灯会闪，因为 SDA 和 LED 都在 GPIO2，属于正常现象。
5. 接线前先拔 USB，核对好 GND 和 3V3 别接反。

## 常用命令

```powershell
$CLI = "D:\d\x1\esp32\tools\arduino-cli\arduino-cli.exe"

# 看板子连上没有
& $CLI board list

# 编译
& $CLI compile --fqbn esp32:esp32:esp32doit-devkit-v1 --build-path "D:\d\x1\esp32\build\tft_test" "D:\d\x1\06-embedded\projects\tft_test"

# 烧录
& $CLI upload -p COM4 --fqbn esp32:esp32:esp32doit-devkit-v1 --input-dir "D:\d\x1\esp32\build\tft_test"

# 串口监视
& $CLI monitor -p COM4 -c baudrate=115200
```
