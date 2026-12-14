# 嵌入式工程模板（STM32F103 + FreeRTOS + FreeModbus）

分层清晰、可直接复用的工程骨架。新项目从这里复制，删掉不需要的模块即可。

## 快速信息

| 项 | 值 |
|---|---|
| MCU | STM32F103C8T6（64 KB flash / 20 KB RAM） |
| RTOS | FreeRTOS V11.1.0（ARM_CM3 port，heap_4） |
| 协议 | FreeModbus RTU 从站（地址 0x67，9600 8N1） |
| 显示 | SSD1306 OLED（软件 I2C） |
| 工具链 | Keil MDK-ARM V5.06（ARMCC 5） |
| 当前占用 | **flash 28.3 KB / 64 KB（44.2%）**　**RAM 14.4 KB / 20 KB（72.1%）** |
| 编译状态 | **0 Error / 0 Warning** |

## 目录结构

```
template/
├── Core/                 CubeMX 生成：main.c、中断、外设初始化 —— 不手改
├── Drivers/              CubeMX 生成：CMSIS + HAL —— 不手改
├── MDK-ARM/              Keil 工程 template.uvprojx + 构建产物
│
├── App/                  ★ 自研代码，全部在这里
│   ├── Bsp/              板级：board_config.h、串口、定时器、GPIO、ADC
│   ├── Drivers/          器件驱动：OLED
│   ├── Middleware/
│   │   ├── Mid_FreeRTOS/ 第三方原版，不改
│   │   ├── Mid_Modbus/   第三方原版，不改
│   │   └── Port_Modbus/  移植层（自研），换芯片才改
│   └── Services/
│       ├── App_Config/   集中配置
│       ├── App_Core/     应用入口 App_Init / App_Start
│       ├── App_Tasks/    任务实现（modbus / display / key）
│       ├── App_System/   断言、致命错误、FreeRTOS 钩子
│       └── App_Modbus/   寄存器映射与协议回调
│
├── Bootloader/           ★ 独立工程，不并入本 Keil 工程
├── docs/                 工程规范、软件架构、分区表
└── tools/                电脑上跑的脚本（不进固件）
```

## 分层依赖（唯一硬规则）

```
Services  →  Middleware  →  Bsp  →  HAL / CMSIS
```

箭头只能向下。业务层里出现 `HAL_xxx()` 或 `GPIOA` 就算违规，
由 `tools/check_layers.py` 自动拦住。

详见 [docs/工程规范.md](docs/工程规范.md)。

## 三条最重要的约定

1. **`Core/Src/main.c` 只做**：HAL 初始化 → 外设初始化 → `App_Init()` → `App_Start()`。
2. **`Mid_*` 不开刀**：第三方库一行不改，要改就复制到 `Port_*` 层。
3. **中断只做转发**：`stm32f1xx_it.c` 里两行 `Bsp_xxx_IrqHandler(); return;`，
   写在 `USER CODE` 块内，CubeMX 重新生成不会覆盖。

**另外注意硬件配置的权威归属**：CubeMX 决定引脚/时钟/外设，`app_config.h` 决定串口参数，
`board_config.h` 决定 T3.5 基准。**在 CubeMX 里改波特率或 TIM2 预分频不会生效**——
它们会被 Bsp 覆盖。详见 [docs/工程规范.md](docs/工程规范.md) 第 6 节。

## 构建

**GUI**：Keil 打开 `MDK-ARM/template.uvprojx` 直接编译。

**命令行**（用于 CI 或快速验证）：

```powershell
& 'D:\keil\Keil5 MDK\UV4\UV4.exe' -b 'MDK-ARM\template.uvprojx' -j0 -o 'MDK-ARM\build.log'
```

退出码：`0` 成功，`1` 有警告，`2` 有错误。

## 工具

```powershell
# 1. 分层依赖检查（违规返回非 0）
python tools\check_layers.py

# 2. 资源占用报告
python tools\map_analyze.py MDK-ARM\template\template.map --flash 64K --ram 20K
```

> 挂到 Keil 自动执行：`Options for Target → User → After Build` 填入上面的命令。

`check_layers.py` 成功时几乎无输出，适合挂自动构建；
`map_analyze.py` 会打印较长的占用排行，建议手动跑。

## 已知资源瓶颈

RAM 已用 **72%**，其中 `heap_4.o` 的 `configTOTAL_HEAP_SIZE = 10 KB` 占了约一半。
三个任务栈合计 2 KB，空闲 + 定时器任务约 1.6 KB，都从这 10 KB 里分。

**后续要加 MQTT（收发缓冲 1~2 KB）、环形日志、崩溃记录时**，
先削减 `configTOTAL_HEAP_SIZE` 或减少任务数量，否则会撞上 20 KB 天花板。

**当前可用工具**：`app_config.h` 的 `APP_DBG_STACK_PROBE = 1` 会在 OLED 第 4 行
轮换显示三个任务的剩余栈（Word），用来决定每个任务栈能砍多少。量完改回 `0`。

## 文档

| 文档 | 内容 |
|---|---|
| [docs/工程规范.md](docs/工程规范.md) | 分层规则、命名、硬规则、提交检查清单 |
| [docs/软件架构.md](docs/软件架构.md) | 启动流程、任务表、中断表、数据流、内存预算 |
| [docs/分区表.md](docs/分区表.md) | Flash 分区规划（bootloader / 参数 / 日志 / app） |
| [App/Bsp/README.md](App/Bsp/README.md) | 板级层职责与换板子要改什么 |
| [App/Middleware/README.md](App/Middleware/README.md) | 中间件层：哪些不改、哪些是自研 |
| [App/Services/README.md](App/Services/README.md) | 业务层边界与任务新增步骤 |
| [Bootloader/README.md](Bootloader/README.md) | 为什么必须是独立工程 |

## 待补

- [ ] HardFault 现场捕获（存 flash + 远程上报 + `tools/crash_decode.py`）
- [ ] `Bootloader/` 独立工程 + 分区表落地
- [ ] OTA 打包工具（`tools/ota_pack.py`）
- [ ] `configTOTAL_HEAP_SIZE` 削减与栈水位实测
