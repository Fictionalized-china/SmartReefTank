# SmartReefTank 智能海缸控制器 — 项目总报告

> 生成日期: 2026-05-28  |  版本: V2.0  
> 上一编译: 2026-05-28 16:07 | 修复后状态: 31 Error → 预期 0 Error

---

## 一、项目概述

SmartReefTank 是一款基于 STM32F103ZET6 的智能海水水族箱（海缸）控制器，集成多传感器采集、自动控制、LCD 触控交互、WiFi 云连接和微信小程序远程监控功能。

### 1.1 硬件平台

| 项目 | 规格 |
|------|------|
| **主控** | STM32F103ZET6 (正点原子核心板, LQFP-144, 72MHz) |
| **编译器** | Keil MDK-ARM V5.14 (ARMCC V5.05), MDK-Lite (32KB 限制) |
| **HAL 库** | STM32Cube FW_F1 V1.8.7 |
| **LCD** | ST7789 240×320 SPI 全彩 TFT |
| **时钟** | DS3231 + AT24C32 (I2C2: PB10/PB11) |
| **温度** | DS18B20 数字温度传感器 (OneWire: PG11) |
| **pH** | 模拟 pH 传感器 (ADC1_IN1: PA1) |
| **水位** | 浮球开关 (GPIO: PB8) |
| **WiFi** | ESP8266-01S (USART2: PA2/PA3) |
| **继电器** | 灯光(PC0) / 加热棒(PC1) / 补水泵(PC2) |
| **按键** | SET(PE0) / UP(PE1) / DOWN(PE2) / BACK(PE3) |
| **蜂鸣器** | PD0 |

### 1.2 代码规模

| 类别 | 文件数 | 说明 |
|------|--------|------|
| **App/ui/** | 16 文件 | 9页面 UI (v2.0 小米风格) |
| **App/sensor/** | 2 文件 | 传感器采集 + MQTT 命令 |
| **App/config/** | 2 文件 | AT24C32 配置存储 |
| **BSP/** | 22 文件 | HAL 层: LCD/DS18B20/DS3231/ESP8266/按键/蜂鸣器 |
| **Drivers/** | 600+ 文件 | STM32Cube HAL 库 |
| **Src/** | 10 文件 | 系统初始化/ISR/ADC/SPI/I2C/UART 等 |
| **MiniProgram/** | 31 文件 | 微信小程序 v2.0 |
| **demo/** | 6 文件 | ESP32-S3 测试 + 后端骨架 |

---

## 二、UI 系统 (v2.0 小米风格)

### 2.1 页面架构

```
┌─────────────┐
│   HOME 主页  │ ← 5张数据卡片(温度/pH/水位/灯光/系统)
└──────┬──────┘       ↑↓选择 → SET进入管理页
       │
  ┌────┼────┬──────┬──────┐
  ▼    ▼    ▼      ▼      ▼
温度  pH值  水位   灯光   系统
管理  管理  管理   管理   管理
```

### 2.2 页面注册表 (page.c, 9项)

| 索引 | PageID | 页面 | 状态 |
|------|--------|------|------|
| 0 | PAGE_ID_HOME | 主页仪表盘 | ✅ 完成 |
| 1 | PAGE_ID_TEMP | 温度管理 (3子页) | ✅ 完成 |
| 2 | PAGE_ID_PH | pH管理 (3子页) | ✅ 完成 |
| 3 | PAGE_ID_WATER | 水位管理 (2子页) | ✅ 完成 |
| 4 | PAGE_ID_LIGHT | 灯光管理 (2子页) | ✅ 完成 |
| 5 | PAGE_ID_SYSTEM | 系统管理 (4子页) | ✅ 完成 |
| 6 | PAGE_ID_SENSOR | (占位) | 🔒 保留兼容 |
| 7 | PAGE_ID_SETTING | (占位) | 🔒 保留兼容 |
| 8 | PAGE_ID_ABOUT | (占位) | 🔒 保留兼容 |

### 2.3 通用绘图组件 (lcd_ui.c/h, 11函数)

| 函数 | 功能 |
|------|------|
| UI_DrawStatusBar | 蓝色顶栏 (标题 + 时间) |
| UI_DrawHBar | 三色进度条 |
| UI_DrawHBarWithScale | 带刻度进度条 |
| UI_DrawLeftBar | 左侧选中竖条 |
| UI_DrawLabelValue | 标签+数值对 |
| UI_DrawHints | 底部操作提示 |
| UI_DrawMgrPage | 管理页统一框架 |
| UI_TempColor | 温度→颜色映射 |
| UI_PHColor | pH→颜色映射 |
| UI_TempPercent | 温度→百分比 |
| UI_PHPercent | pH→百分比 |

### 2.4 按键常量规范

```c
// 按键 ID
KEY_ID_SET, KEY_ID_UP, KEY_ID_DOWN, KEY_ID_BACK
// 事件类型
KEY_EVENT_SHORT, KEY_EVENT_LONG, KEY_EVENT_REPEAT
```

---

## 三、MQTT 通信协议

### 3.1 Broker 配置

| 参数 | 值 |
|------|-----|
| Broker | broker-cn.emqx.io |
| TCP | 1883 (ESP8266 用) |
| WSS | 8084 (微信小程序用) |

### 3.2 主题定义

| 主题 | 方向 | 用途 |
|------|------|------|
| `smartreef/{id}/data` | STM32 → 云 | 传感器+控制状态 (15+字段) |
| `smartreef/{id}/status` | STM32 → 云 | 设备在线+注册码 |
| `smartreef/{id}/config` | STM32 → 云 | 配置同步上报 |
| `smartreef/{id}/command` | 云 → STM32 | 远程控制命令 |

### 3.3 Data 上报字段 (15+)

```json
{
  "t": 26.6, "ph": 8.2, "w": 1, "l": 1, "h": 0, "p": 0,
  "mode": 1, "tt": 25.5, "th": 30.0, "tl": 18.0,
  "alarm": 1, "lon": "08:00", "loff": "20:00", "refill": 10
}
```

### 3.4 远程命令

| 命令 | 参数 | 功能 |
|------|------|------|
| light_on | 无 | 开灯 |
| light_off | 无 | 关灯 |
| heater_on | 无 | 开加热棒 |
| heater_off | 无 | 关加热棒 |
| pump_on | 无 | 开补水泵 |
| pump_off | 无 | 关补水泵 |
| set_light_on | "HH:MM" | 设置开灯时间 |
| set_light_off | "HH:MM" | 设置关灯时间 |
| pump_toggle | 无 | 切换补水 |

---

## 四、微信小程序 (v2.0)

### 4.1 页面结构

```
home (设备列表)  →  monitor (监控详情 + 控制)
bind (扫码配对)      setting (连接信息 + 关于)
```

### 4.2 技术特点

- **零 npm 依赖**: MQTT 3.1.1 协议手写 (纯原生 WebSocket)
- **设备管理**: bound_devices 数组, 多设备一键连接/删除
- **调试模式**: 首页底部橙色虚线入口, 直连 `smartreef/test/*`
- **注册码**: CRC-16/ARC 算法, 6 位十进制数字

---

## 五、自动控制逻辑

| 功能 | 条件 | 动作 |
|------|------|------|
| 温度控制 | 温度 < target - hyst | 开加热棒 |
| 温度控制 | 温度 > target + hyst | 关加热棒 |
| 灯光定时 | 当前时间 in [on, off] | 开灯 |
| 自动补水 | water_ok == 0 | 开水泵 (最长 refill_seconds 秒) |
| 高温报警 | 温度 > temp_high | 蜂鸣器 + UI红色闪烁 |
| 低温报警 | 温度 < temp_low | 蜂鸣器 + UI蓝色闪烁 |

---

## 六、硬件设计

### 6.1 PCB 状态

- **版本**: v4.0 (已生成, Hardware/PCB/)
- **工具**: 嘉立创 EDA 专业版
- **方案**: 通孔焊盘 + 母座, 取消 SMT 贴片元件
- **Gerber**: Python generate.py 生成

### 6.2 关键约束

| 约束 | 说明 |
|------|------|
| PB6/PB7 | 板载 24C02 占用, 不可用 |
| PB12 | 板载 W25Q128 占用, 不可用 |
| I2C2 | 必须用于 DS3231+AT24C32 (PB10/PB11) |
| ESP8266 | 使用 USART2 (PA2/PA3), 非默认 USART1 |

---

## 七、编译修复摘要 (2026-05-28)

### 7.1 原始状态
- 31 Error(s), 29 Warning(s)
- Target not created

### 7.2 修复明细

| 组别 | 根因 | 修复方案 | 影响文件数 |
|------|------|---------|-----------|
| A | LCD_Fill 被误用为5参数矩形填充 | 改为 LCD_FillRect(x,y,w,h,color) | 8 |
| B | UI_TempColor/UI_PHColor 只接受1参数, bg_color 误传为第2参数 | 分离为独立参数 | 3 |
| C | const char[] 传入 char* 形参 | 添加 (char*) 强制转换 | 1 |
| D | g_Sensor.relight 字段不存在 | 改为 relay_light | 1 |
| E | g_TimeStr 未声明 | 添加 #include "ds3231.h" | 1 |
| F | UTF-8 字节 \xe53 损坏 | 修正为 \xe5\x8f (取消) | 1 |
| G | CFG_SaveSettings 隐式声明 | 添加 #include "config_store.h" | 1 |
| H | LCD_ShowChar 未声明 | 在 lcd_font.h 添加声明 | 1 |

### 7.3 修改文件汇总
`BSP/lcd/lcd_font.h`, `App/ui/home.c`, `App/ui/about.c`, `App/ui/sensor.c`, `App/ui/setting.c`, `App/ui/temp_mgr.c`, `App/ui/ph_mgr.c`, `App/ui/water_mgr.c`, `App/ui/light_mgr.c`, `App/ui/system_mgr.c`, `App/sensor/sensor_data.c`

---

## 八、待办事项

| 优先 | 事项 | 说明 |
|------|------|------|
| 🔴 | Keil 重新编译验证 | 确认 31 Error→0 Error |
| 🟡 | 小程序 monitor 适配新字段 | 消费 mode/tt/th/tl/alarm/lon/loff/refill |
| 🟡 | 真机烧录端到端测试 | STM32 + ESP8266 + 小程序全链路 |
| 🟢 | ESP8266 AT 固件稳定性 | 长时间运行丢包/断线重连测试 |
| 🟢 | 24h 温度曲线完善 | temp_mgr 和 ph_mgr 的 graph 子页 |
| 🟢 | Phase B 后端部署 | Render.com + PlanetScale (备案后) |

---

## 九、技术债务

1. **MDK-Lite 32KB 限制**: 当前代码量接近限制, 后续需关注
2. **ESP8266 无 TLS**: 公共 Broker 用 TCP 明文传输, 正式环境需升级 ESP32
3. **LCD_ShowString 非 const 参数**: 需要 (char*) 强转, 不够优雅
4. **管理页 LCD_FillRect 重复模式**: 可抽取为宏 `CLEAR_CONTENT()` 
5. **pH 24h 曲线未实现**: ph_mgr 的 graph 子页标注"待实现"

---

*报告结束 — SmartReefTank V2.0, 2026-05-28*
