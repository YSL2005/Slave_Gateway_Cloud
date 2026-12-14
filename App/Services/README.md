# App/Services —— 业务层

## 放什么

**"换一个产品，这些代码就要重写"** 的东西。

| 子目录 | 作用 |
|---|---|
| `App_Config/` | 集中配置：任务优先级、栈深度、周期、Modbus 参数 |
| `App_Core/` | 应用入口：`App_Init()` / `App_Start()`，main.c 只调这两个 |
| `App_Tasks/` | 任务实现，一个任务一个文件 |
| `App_System/` | 系统钩子：断言、致命错误、栈溢出、堆耗尽 |
| `App_Modbus/` | 保持寄存器映射、`eMBRegXxxCB` 回调 |

## 为什么 Modbus 回调放在这层，而不是 Middleware

```c
eMBRegHoldingCB(...)
{
    /* 0x0001 = 电机目标转速 ×100   ← 这是产品语义 */
    usRegHoldingBuf[0] = g_motor_rpm_set;
}
```

这段代码里有 `g_motor_rpm_set`、有"转速"概念。
**Middleware 不该知道这些名字**——它今天是 Modbus，明天加 CAN，也不该知道什么是"转速"。

**判断标准：这一行代码换个产品还成立吗？**
- 成立 → 放 Middleware
- 不成立 → 放 Services

## 依赖规则

可以向下依赖 `Middleware` / `Drivers` / `Bsp`，但**不允许出现 HAL 调用和 GPIO 引脚号**：

| ❌ | ✅ |
|---|---|
| `HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, ...)` | `Bsp_Led_Toggle()` |
| `HAL_ADC_Start_DMA(&hadc1, ...)` | `Bsp_Adc_StartDma(buf, 1)` |
| `HAL_UART_Transmit(&huart1, ...)` | `Bsp_Uart_WriteByte(b)` |

由 `tools/check_layers.py` 自动检查。

## 任务清单

见 `docs/软件架构.md`。新增任务时：

1. 在 `app_config.h` 加优先级和栈深度宏
2. 新建 `Task_xxx.c`，实现 `void Task_xxx(void *pvParameters)`
3. 在 `app_tasks.c` 的 `App_Tasks_CreateAll()` 里注册
4. 更新 `docs/软件架构.md` 的任务表
