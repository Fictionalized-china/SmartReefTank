# SmartReefTank — 智能海缸控制器

基于 STM32F103ZET6 的高性价比 DIY 智能海水缸控制系统, 支持自动温控、灯光定时、水位补水、pH 监测、WiFi 远程监控。

---

## 特性

| 功能 | 说明 |
|------|------|
| 温度控制 | DS18B20 采集 · Bang-bang 迟滞算法 · 精度 0.06°C |
| pH 监测 | ADC 采样 · 8 次均值滤波 · 支持校准 |
| 自动补水 | 浮球开关检测 · 运行限时保护 |
| 灯光定时 | DS3231 RTC 时钟 · 每分钟检查 · 时/分可设 |
| 报警系统 | 高低温 / 低水位 · 蜂鸣器提示 |
| LCD 显示 | ST7789 240x320 · 低饱和度护眼色调 · 9 页面系统 |
| WiFi 通信 | ESP8266-01S · MQTT 3.1.1 自研协议栈 |
| 远程控制 | 微信小程序 · MQTT over WSS · 设备注册码绑定 |
| 配置持久化 | AT24C32 EEPROM · 全参数 + 30 天温度历史 |
| 看门狗 | IWDG 1s 超时 · 卡死自动复位 |
| 异常诊断 | HardFault 捕获 · LCD + UART 寄存器转储 |

---

## 硬件

| 组件 | 型号 | 接口 |
|------|------|------|
| 主控 | STM32F103ZET6 (正点原子核心板) | — |
| 屏幕 | ST7789 2.4" LCD | SPI1 (PA5/PA7) |
| 温度 | DS18B20 | OneWire (PG11) |
| RTC | DS3231 | I2C2 (PB10/PB11) |
| EEPROM | AT24C32 | I2C2 (合路) |
| WiFi | ESP8266-01S | USART2 (PA2/PA3) |
| pH 探头 | 模拟输出 | ADC1_IN1 (PA1) |
| 水位 | 浮球开关 | PB8 |
| 继电器 | 3 路 (灯/热/泵) | PC0/PC1/PC2 |
| 按键 | 4 键 (SET/UP/DOWN/BACK) | PE0-PE3 |
| 蜂鸣器 | 有源 | PD0 |

完整引脚映射见 [Hardware/硬件配置手册.txt](Hardware/硬件配置手册.txt)

---

## 软件架构

```
MiniProgram/         微信小程序 (MQTT over WSS, 零 npm 依赖)
    ↓ MQTT
broker-cn.emqx.io   EMQX 公共 Broker
    ↓ MQTT (TCP:1883)
STM32 固件          裸机 + STM32Cube HAL
├── App/            应用层 (UI 9页面 · 传感器 · 控制 · 配置)
├── BSP/            硬件抽象层 (LCD · ESP8266 · DS18B20 · ...)
├── Src/            系统初始化 (main · IWDG · HardFault诊断)
└── Drivers/        STM32 HAL 标准库 (CMSIS + F1 HAL)
```

---

## 开发环境

| 工具 | 版本 |
|------|------|
| IDE | Keil MDK-ARM V5 |
| HAL 库 | STM32Cube FW_F1 V1.8.7 |
| 编译器 | ARMCC V5.05 |
| CubeMX | V6.17.0 |
| 微信开发者工具 | 最新稳定版 |
| 版本管理 | Git |

---

## 编译与烧录

```bash
# 1. 打开 Keil MDK
MDK-ARM/SmartReefTank.uvprojx

# 2. Rebuild All (F7)

# 3. 烧录 (ST-Link / J-Link)
Flash → Download (F8)
```

> ~~受 MDK-Lite 32KB 限制~~ **已解除，无代码大小限制**

---

## 快速开始

1. 按 [硬件配置手册](Hardware/硬件配置手册.txt) 连接各模块
2. 打开 Keil 工程 → 编译 → 烧录
3. 上电 → LCD 显示主页仪表盘
4. 系统管理 → WiFi 设置 → 输入 SSID/密码 → 连接
5. 微信小程序 → 配对页 → 输入设备注册码 → 开始监控

---

## 目录结构

```
SmartReefTank/
├── App/               应用层
│   ├── config/        EEPROM 配置 + 温度历史
│   ├── sensor/        传感器采集 + 自动控制 + 报警 + MQTT 命令
│   └── ui/            页面系统 (home · 5管理页 · menu 通用组件)
├── BSP/               硬件抽象层
│   ├── lcd/           ST7789 + UI 控件 + 中文字库
│   ├── esp8266/       WiFi + MQTT 协议栈
│   ├── ds18b20/       温度传感器 (OneWire)
│   ├── ds3231/        RTC 时钟
│   ├── at24c32/       EEPROM
│   ├── key/           4 键消抖 + 事件队列
│   └── buzzer/        蜂鸣器
├── Src/               系统初始化
│   ├── main.c         主程序
│   ├── fault_handler  IWDG 看门狗 + HardFault 诊断
│   └── stm32f1xx_it   中断服务
├── Inc/               外设头文件
├── Drivers/           STM32 HAL 库 (CMSIS + F1 HAL)
├── MDK-ARM/           Keil 工程文件 + 编译配置
├── MiniProgram/       微信小程序源码
├── Hardware/          PCB 设计文件 (Altium + 嘉立创 EDA)
├── Tools/             工具脚本 (中文字库生成 · PCB 导出)
├── demo/              ESP32-S3 测试固件 + Node.js 后端骨架
└── Doc/               文档
```

---

## 微信小程序

- 页面: home(设备列表) → monitor(监控详情) · bind(配对) · setting(设置)
- 通信: MQTT 3.1.1 over WSS, 纯原生实现, 零 npm 依赖
- 配网: CRC16-ARC 注册码绑定, 一机一码, 不可伪造

---

## 控制算法

### 温控 (Bang-bang 迟滞)
```
T < (目标 - 回差) → 加热 ON
T >= 目标        → 加热 OFF
默认: 25.5°C ± 0.5°C
```

### 灯光定时
```
当前分钟 ∈ [开灯时间, 关灯时间) → ON
默认: 08:00 - 20:00
```

### 自动补水
```
水位 LOW  → 开泵 (含最大运行时间保护)
水位 正常 → 关泵
默认限时: 10 秒
```

---

## 许可证

MIT License — 自由使用、修改、分发。

---

## 致谢

- STM32Cube HAL Library
- EMQX Cloud 提供免费 MQTT Broker
- 正点原子开发板生态
- 嘉立创 EDA / Altium Designer
