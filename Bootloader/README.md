# Bootloader —— 独立工程

## 重要：这不是本 Keil 工程的一部分

Bootloader 必须是**独立编译的固件**，有自己的：

- `.uvprojx` 工程文件
- `main()` 函数
- 链接脚本（起始地址 `0x08000000`）
- `.map` 文件
- `.bin` / `.hex` 输出

**不要**把 bootloader 的 .c 加进 `MDK-ARM/template.uvprojx`，
否则两个程序会链接到同一块 flash，链接器直接报错。

## 目录规划

```
Bootloader/                  ← 自己的 CubeMX 工程，独立生成
├── Core/
├── Drivers/
├── MDK-ARM/
│   └── Bootloader.uvprojx
└── Bootloader.ioc

App 工程（本工程）
└── 链接地址从 0x08003000 开始（见 docs/分区表.md）
```

## Bootloader 要做的五件事

1. 上电检查"升级标志"（存在参数区或保留 flash 页）
2. 校验 app 区固件（CRC + 魔数 + 版本号）
3. 校验失败或收到升级请求 → 进入升级流程（从外部 flash 搬运 / 串口或 WiFi 接收）
4. 校验通过 → 跳转到 app（重设 MSP、设向量表、`__set_MSP` → 跳 `Reset_Handler`）
5. 搬运前后都要能**断电恢复**（这是关键，不是可选项）

## 分区表

见 `docs/分区表.md`。**先定死地址再写代码**，否则后面全部返工。

## 与 app 工程的约定

| 约定项 | 值 | 定义在哪 |
|---|---|---|
| app 起始地址 | 见分区表 | App 工程的 scatter file |
| 升级标志位置 | 见分区表 | 两边共用的头文件 |
| 固件包头格式 | 魔数 + 版本 + 长度 + CRC + 签名 | `tools/ota_pack.py` 生成 |
| 向量表偏移 | `SCB->VTOR = APP_BASE` | app 的 `main()` 开头 |

**两边共用的定义放一个头文件**（如 `boot_shared.h`），各存一份副本，
用注释标明"修改时必须两边同步"。
