# 08 PCB 设计

对应课程日志：[`HTMLLog/8.html`](../HTMLLog/8.html)

## 工具与工程文件

使用 **嘉立创 EDA（LCEDA）** 离线模式，工程文件保存在本目录的 `eda/lceda-data/projects/` 中：

| 工程 | 创建 / 更新时间 | 说明 |
|---|---|---|
| `New Project` | 2026-11-11 | 空白原理图图页 Sheet_1 |
| `123` | 2026-11-13 | 空白原理图图页 Sheet_1 |

```text
08-pcb-design/
├─ README.md
└─ eda/
   └─ lceda-data/
      └─ projects/
         ├─ New Project/New Project.json + info
         ├─ 123/123.json + info
         └─ uuidMap.json
```

## PCB 设计流程

1. **原理图**：画出电路连接关系；
2. **封装与布局**：给元件指定封装，按功能分区摆放；
3. **布线**：用铜箔走线连接各引脚，电源和地线适当加宽；
4. **检查**：用设计规则检查（DRC）排查间距、短路等问题；
5. **输出打样**：导出 Gerber 文件交给厂家生产。

## 设计要点

- 走线尽量短、直，避免直角和交叉；
- 电源线和地线比信号线宽一些；
- 放元件前先确认封装和引脚顺序是否正确；
- 原理图、PCB 和 BOM 要保持一致。
