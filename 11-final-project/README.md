# 期末项目：气体与温度检测模块

基于 ESP32 DevKit V1 的小型环境检测模块：同时装有**气体传感器**和**温度传感器**，实时采集气体浓度与温度，超过阈值时报警。项目包含两个固件版本：

| 目录 | 版本 | 硬件 | 说明 |
|---|---|---|---|
| `firmware/gas_temp_module/` | 本地屏幕版 | MQ-2 + DHT11 + ST7789 + 蜂鸣器 | 屏幕中文显示，超阈值蜂鸣器鸣叫 |
| `firmware/getSenor/` + `app/` + `enclosure/` | 云端监测版（交付包） | MQ-2 + AHT20 + 按键 + LED | 上报到巴法云，手机 App 查看，配 3D 打印外壳模型 |

对应课程日志：`HTMLLog/11.html`

## 目录结构

```text
11-final-project/
├─ README.md                          # 本说明
├─ photos/                            # 制作过程照片
├─ app/                               # 云端监测版手机端（uni-app，HBuilderX 工程）
│  ├─ bemfa.example.js                # 复制为 bemfa.local.js 并填巴法云 UID
│  └─ pages/index/index.vue           # 监测页面：温湿度、MQ-2、阈值提醒、震动
├─ enclosure/                         # 云端监测版 3D 打印外壳
│  ├─ esp32_getSenor.STL / .SLDPRT    # 盒体
│  └─ geSenor_gaizi.STL / .SLDPRT     # 盖子
└─ firmware/
   ├─ gas_temp_module/                # 本地屏幕版
   │  ├─ gas_temp_module.ino          # 主程序
   │  ├─ dht11.h / dht11.cpp          # DHT11 单总线驱动
   │  └─ cn_font.h                    # 中文字模（由 esp32/tools/gen_cn_font.ps1 生成）
   └─ getSenor/                       # 云端监测版
      ├─ getSenor.ino                 # 主程序
      └─ secrets.h.example            # 复制为 secrets.h 并填 WiFi 和巴法云 UID
```

## 制作过程照片（photos/）

| 文件 | 内容 |
|---|---|
| `esp32-board-front.jpg` / `esp32-board-back.jpg` | ESP32 DevKit V1 开发板正反面 |
| `st7789-hello-test.jpg` | ST7789 屏幕 “Hello ESP32” 测试画面 |
| `phone-monitor-page.jpg` | 手机网页上的环境监测数据（温度、湿度、MQ-2 ADC 值） |
| `phone-hotspot.jpg` | 调试 WiFi 用的手机 2.4GHz 热点设置 |
| `finished-device.jpg` | 装进白色 3D 打印外壳后的成品 |

---

## 版本一：本地屏幕版（gas_temp_module）

### 硬件组成

| 部分 | 选型 | 作用 |
|---|---|---|
| 主控 | ESP32 DevKit V1（30 针） | 采集数据、控制显示和报警 |
| 气体传感器 | MQ-2 类气体传感器模块 | 检测烟雾、可燃气体等，输出模拟电压 |
| 温度传感器 | DHT11 温湿度传感器 | 单总线读取温度和湿度 |
| 显示 | 1.54 寸 ST7789 SPI IPS（240×240） | 中文显示气体读数、电压、温湿度、状态 |
| 报警 | 有源蜂鸣器 | 超阈值时鸣叫 |
| 外壳 | 白色 3D 打印外壳 | 顶部露出气体传感器探头，侧面留 USB 口 |

### 接线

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

### 功能与显示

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

### 编译与烧录

使用仓库外的 arduino-cli（`D:\d\x1\esp32\tools\arduino-cli\arduino-cli.exe`），开发板选项 `esp32:esp32:esp32doit-devkit-v1`：

```powershell
$CLI = "D:\d\x1\esp32\tools\arduino-cli\arduino-cli.exe"

# 编译（产物放到 esp32\build\gas_temp_module，保持仓库干净）
& $CLI compile --fqbn esp32:esp32:esp32doit-devkit-v1 --build-path "D:\d\x1\esp32\build\gas_temp_module" "D:\d\x1\11-final-project\firmware\gas_temp_module"

# 烧录（端口按 board list 实际结果，一般为 COM4）
& $CLI upload -p COM4 --fqbn esp32:esp32:esp32doit-devkit-v1 --input-dir "D:\d\x1\esp32\build\gas_temp_module"
```

依赖库：Adafruit GFX Library、Adafruit ST7735 and ST7789 Library（已安装）。

---

## 版本二：云端监测版（getSenor + 手机 App + 外壳模型）

### 硬件组成与接线

| 部分 | 接 ESP32 | 说明 |
|---|---|---|
| 主控 | — | ESP32 DevKit V1（30 针） |
| 温湿度传感器 AHT20 | SDA=GPIO21（D21），SCL=GPIO22（D22） | I2C 地址 0x38，VCC=3V3 / GND |
| 气体传感器 MQ-2 AO | GPIO4（D4，ADC1） | 模拟输出；**5V 供电时 AO 需分压到 3.3V 以内** |
| 气体传感器 VCC / GND | 5V（VIN） / GND | 加热丝需要 5V 供电 |
| 按键 | GPIO17（TX2）与 GND 之间 | 内部上拉，按一下进入 30 秒演示模式 |
| LED | GPIO18（D18） | 串联限流电阻到 GND，报警时点亮 |

> 交付包原代码把 AHT20 的 I2C 写在 GPIO8/9，但这两个脚是 ESP32 模组内部 Flash 引脚、DevKit V1 排针没有引出，无法使用；已改为排针上的 GPIO21/22（`getSenor.ino` 顶部 `I2C_SDA` / `I2C_SCL`，需要换引脚时改这里）。

### 本地配置（不提交到仓库）

- 固件：把 `firmware/getSenor/secrets.h.example` 复制为同目录的 `secrets.h`，填入 `WIFI_SSID`、`WIFI_PASSWORD`、`BEMFA_UID`（巴法云私钥）。
- 手机端：把 `app/bemfa.example.js` 复制为 `app/bemfa.local.js`，填入巴法云私钥 `uid`。

`secrets.h` 和 `bemfa.local.js` 已在 `.gitignore` 中忽略。

### 工作流程与数据格式

- 每 2 秒采样：AHT20 读取温湿度（带 CRC 校验），MQ-2 ADC 连续读 16 次取平均。
- 上电预热 20 秒（`WARMUP_MS`）后，取 8 个样本平均作为气体基线 `base`。
- `gas=1`：`adc >= base + max(250, base / 5)`。
- `alert=1`：`gas=1` 且（湿度 ≥ 70% 或演示模式），同时点亮 GPIO18 的 LED。
- 每 5 秒通过 TCP 上报到巴法云 `tcp.bemfa.com:8344`，主题 `water`，等待 `cmd=2&res=1` 应答，超时 5 秒后重连。
- 演示模式：按下按键后 30 秒内上报模拟数据（温度 26.0、湿度 78.0、adc 1450、base 800），没接传感器时也能演示 App。
- 上报的 JSON（主题消息）：

```json
{"v":1,"temp":26.0,"rh":78.0,"adc":1450,"base":800,"ready":1,"gas":0,"alert":0,"demo":0}
```

| 字段 | 含义 |
|---|---|
| `v` | 数据格式版本，固定为 1 |
| `temp` / `rh` | 温度（°C）/ 相对湿度（%）；AHT20 读取失败时为 `null` |
| `adc` / `base` | MQ-2 的 12 位 ADC 原始值（0~4095）/ 气体基线 |
| `ready` | 1 表示预热并建立基线完成 |
| `gas` / `alert` | 气体超过基线 / 报警 |
| `demo` | 1 表示当前为演示模式模拟数据 |

### 手机 App（app/）

uni-app（Vue 3）工程，页面在 `pages/index/index.vue`：

- 每 5 秒调用巴法云接口读取主题 `water` 的最新一条消息，显示温度、相对湿度、MQ-2 气体 ADC、基线与差值。
- 超过 20 秒没有新数据时显示“历史数据”；固件 `alert=1` 时整页变红，App 端震动提醒。
- 本地阈值提醒（仅在数据新鲜时生效）：温度 > 30°C、湿度 > 80% RH、ADC > 2000。
- 运行：用 HBuilderX 导入 `11-final-project/app`，先创建 `bemfa.local.js`，运行到浏览器或手机（`manifest.json` 已声明震动权限）。

### 外壳模型（enclosure/）

| 文件 | 内容 |
|---|---|
| `esp32_getSenor.STL` / `esp32_getSenor.SLDPRT` | 盒体，STL 可直接切片打印，SLDPRT 为 SolidWorks 源文件 |
| `geSenor_gaizi.STL` / `geSenor_gaizi.SLDPRT` | 盖子 |

### 编译与烧录

依赖核心自带的 WiFi / Wire 库，无需额外安装库：

```powershell
$CLI = "D:\d\x1\esp32\tools\arduino-cli\arduino-cli.exe"

# 第一次编译前准备 secrets.h 并填入自己的 WiFi 和巴法云 UID
Copy-Item "D:\d\x1\11-final-project\firmware\getSenor\secrets.h.example" "D:\d\x1\11-final-project\firmware\getSenor\secrets.h"

# 编译
& $CLI compile --fqbn esp32:esp32:esp32doit-devkit-v1 --build-path "D:\d\x1\esp32\build\getSenor" "D:\d\x1\11-final-project\firmware\getSenor"

# 烧录（端口按 board list 实际结果，一般为 COM4）
& $CLI upload -p COM4 --fqbn esp32:esp32:esp32doit-devkit-v1 --input-dir "D:\d\x1\esp32\build\getSenor"
```

- 已通过 arduino-cli 编译；实际烧录、AHT20 读数和巴法云联调需接上硬件与手机热点后验证。
- ESP32 只支持 2.4GHz WiFi（见 `photos/phone-hotspot.jpg`）；串口 115200 可查看上报的 JSON 和巴法云应答信息。

---

## 备注

- MQ-2 上电后需要预热（约 20 秒以上）读数才趋于稳定，刚上电时数值偏高属正常现象；云端版会在预热 20 秒后再用 8 个样本建立基线。
- 屏幕版的 `cn_font.h` 中只包含界面用到的汉字；修改界面文字后需重新生成（见 `esp32/tools/gen_cn_font.ps1`，脚本参数 `-Chars12` / `-Chars16` / `-OutFile`）。
- 两个固件均已通过 arduino-cli 编译；实际烧录和传感器读数需接上模块后验证。
