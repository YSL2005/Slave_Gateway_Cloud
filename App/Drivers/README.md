# App/Drivers —— 器件驱动层

## 放什么

**具体器件**的驱动代码，一个器件一个子目录：

```
Drivers/
├── OLED/           现有：SSD1306 OLED 屏
│   ├── OLED.c/h
│   └── OLED_Data.c/h
├── W25Q64/         外部 flash（OTA 用）
├── ESP8266/        WiFi AT 模组（MQTT 用）
└── SHT30/          温湿度传感器
```

## 不放什么

- 业务逻辑（"温度超过 30 度就报警"）→ `App/Services/`
- 引脚宏定义 → `App/Bsp/board_config.h`

## 依赖规则

`Drivers` 只依赖 `Bsp`（调 `Bsp_i2c_write()` 之类），
**不允许**直接调 HAL，也**不允许** include `Services/` 的头文件。

## 一个器件目录的标准结构

```
Drv_xxx.h     —— 对外接口 + 配置结构体
Drv_xxx.c     —— 实现（内部状态全部 static）
README.md     —— 接口说明、接线方式、踩过的坑
```

**驱动要能"脱离业务单独测试"**：给一个 `drv_xxx_init()` 就能跑，
不依赖任何业务变量，这样换项目可以整目录拷走。
