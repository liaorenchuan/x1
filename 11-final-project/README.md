# 期末项目：气体与温度检测模块

基于 ESP32 DevKit V1 的小型环境检测模块：同时装有**气体传感器**和**温度传感器**，实时采集气体浓度与温度，显示在 1.54 寸 ST7789 屏幕（中文界面）上，数值超过阈值时蜂鸣器报警。

对应课程日志：`HTMLLog/11.html`

## 目录结构

```text
11-final-project/
├─ README.md                        # 本说明
├─ photos/                          # 制作过程照片
└─ firmware/
   └─ gas_temp_module/
      ├─ gas_temp_module.ino        # 主程序
      ├─ dht11.h / dht11.cpp        # DHT11 单总线驱动
      └─ cn_font.h                  # 中文字模（由 esp32/tools/gen_cn_font.ps1 生成）
```

## 制作过程照片（photos/）

| 文件 | 内容 |
|---|---|
| `esp32-board-front.jpg` / `esp32-board-back.jpg` | ESP32 DevKit V1 开发板正反面 |
| `st7789-hello-test.jpg` | ST7789 屏幕 “Hello ESP32” 测试画面 |
| `phone-monitor-page.jpg` | 手机网页上的环境监测数据（温度、湿度、MQ-2 ADC 值） |
| `phone-hotspot.jpg` | 调试 WiFi 用的手机 2.4GHz 热点设置 |
| `finished-device.jpg` | 装进白色 3D 打印外壳后的成品 |

## 硬件组成

| 部分 | 选型 | 作用 |
|---|---|---|
| 主控 | ESP32 DevKit V1（30 针） | 采集数据、控制显示和报警 |
| 气体传感器 | MQ-2 类气体传感器模块 | 检测烟雾、可燃气体等，输出模拟电压 |
| 温度传感器 | DHT11 温湿度传感器 | 单总线读取温度和湿度 |
| 显示 | 1.54 寸 ST7789 SPI IPS（240×240） | 中文显示气体读数、电压、温湿度、状态 |
| 报警 | 有源蜂鸣器 | 超阈值时鸣叫 |
| 外壳 | 白色 3D 打印外壳 | 顶部露出气体传感器探头，侧面留 USB 口 |

## 接线

| 模块引脚 | 接 ESP32 | 说明 |
|---|---|---|
| 气体传感器 AO | GPIO34（ADC1） | 模拟输出；**若模块用 5V 供电，AO 需经分压电阻降到 3.3V 以内** |
| 气体传感器 VCC / GND | 5V（VIN） / GND | 加热丝需要 5V 供电 |
| DHT11 DATA | GPIO27 | 单总线，模块自带或外加 10kΩ 上拉 |
| DHT11 VCC / GND | 3V3 / GND | 3.3V 供电 |
| 蜂鸣器信号（+） | GPIO25 | 高电平响（有源蜂鸣器） |
| 蜂鸣器 GND（-） | GND | — |
| ST7789 SCL | GPIO15（D15） | SPI 时钟 |
| ST7789 SDA | GPIO2（D2） | SPI 数据 MOSI |
| ST7789 RST | GPIO4（D4） | 复位 |
| ST7789 DC | GPIO5（D5） | 数据 / 命令 |
| ST7789 CS | GPIO18（D18） | 片选 |
| ST7789 BL | GPIO19（D19） | 背光（高电平亮） |
| ST7789 VCC / GND | 3V3 / GND | **只能接 3V3，不要接 5V** |

> 接线前先拔掉 USB；核对 3V3 / GND 不要接反。

## 功能与显示

每 2 秒采集一次并在屏幕上刷新：

```text
┌──────────────────────┐
│       环境检测        │  蓝色标题栏
├──────────────────────┤
│ 气体      1234       │  ADC 原始值（0~4095），超阈值变红
│ 电压      1.23 V     │  气体传感器 AO 电压
│ 温度      26 C       │  DHT11 温度；读取失败时显示“读取失败”
│ 湿度      45 %       │  DHT11 湿度
│ 气体阈值  2000       │  阈值常量
│ 温度阈值  35 C       │  阈值常量
├──────────────────────┤
│ 状态      正常       │  正常（绿）/ 报警（红）
│ 蜂鸣器    关闭       │  关闭 / 开启
├──────────────────────┤
│        正常          │  底部大号横幅：绿底“正常” / 红底“报警”
└──────────────────────┘
```

- 报警条件：气体 ADC 原始值 > `GAS_THRESHOLD_ADC`（默认 2000）**或** 温度 ≥ `TEMP_THRESHOLD_C`（默认 35°C）。
- 报警时 GPIO25 输出高电平，蜂鸣器鸣叫；恢复正常后自动解除。
- 串口 115200 每 2 秒输出一行数据：`气体ADC=... 温度=... 湿度=... 报警=...`。
- 阈值在 `gas_temp_module.ino` 顶部的 `GAS_THRESHOLD_ADC` / `TEMP_THRESHOLD_C` 修改。

## 编译与烧录

使用仓库外的 arduino-cli（`D:\d\x1\esp32\tools\arduino-cli\arduino-cli.exe`），开发板选项 `esp32:esp32:esp32doit-devkit-v1`：

```powershell
$CLI = "D:\d\x1\esp32\tools\arduino-cli\arduino-cli.exe"

# 编译（产物放到 esp32\build\gas_temp_module，保持仓库干净）
& $CLI compile --fqbn esp32:esp32:esp32doit-devkit-v1 --build-path "D:\d\x1\esp32\build\gas_temp_module" "D:\d\x1\11-final-project\firmware\gas_temp_module"

# 烧录（端口按 board list 实际结果，一般为 COM4）
& $CLI upload -p COM4 --fqbn esp32:esp32:esp32doit-devkit-v1 --input-dir "D:\d\x1\esp32\build\gas_temp_module"
```

依赖库：Adafruit GFX Library、Adafruit ST7735 and ST7789 Library（已安装）。

## 备注

- MQ-2 上电后需要预热（约 20 秒以上）读数才趋于稳定，刚上电时数值偏高属正常现象。
- `cn_font.h` 中只包含界面用到的汉字；修改界面文字后需重新生成（见 `esp32/tools/gen_cn_font.ps1`，脚本参数 `-Chars12` / `-Chars16` / `-OutFile`）。
- 固件已通过 arduino-cli 编译；实际烧录和传感器读数需接上模块后验证。
