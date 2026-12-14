# App/Bsp —— 板级支持层

## 职责

**整个 `App/` 目录下，只有这一层允许出现具体硬件。**

| 允许 | 禁止 |
|---|---|
| `huart1`、`htim2`、`hadc1` 等外设实例 | 出现在其它目录 |
| `GPIOA`、`GPIO_PIN_0` 等引脚号 | 出现在其它目录 |
| `HAL_xxx()`、`__HAL_xxx()` 调用 | 出现在 `Drivers/`、`Services/` |

由 `tools/check_layers.py` 自动检查，违规构建失败。

## 文件

| 文件 | 作用 |
|---|---|
| `board_config.h` | **所有**硬件绑定：串口/定时器实例、引脚、中断优先级、RS-485 开关。只放定义，不放行为。 |
| `Bsp_uart.c/h` | 串口：初始化、收发字节、中断分发、RS-485 DE 时序 |
| `Bsp_timer.c/h` | 定时器：50us 计数基准的单次超时（Modbus T3.5） |
| `Bsp_gpio.c/h` | GPIO：逻辑引脚枚举 + 映射表，`Bsp_Gpio_Write/BSP_PIN_OLED_SCL` 这种用法 |
| `Bsp_adc.c/h` | ADC：DMA 采样启动/停止 |

## 三个设计要点

**1. 回调注册，而不是反向 include**

`Bsp_uart` 不知道 FreeModbus 的存在，只持有函数指针：

```c
Bsp_Uart_SetCallbacks( on_txe, on_rxne, on_tc );   /* 由 Port_Modbus 注册 */
```

依赖方向因此保持单向：`Port_Modbus → Bsp`，永远没有 `Bsp → Port_Modbus`。

**2. 逻辑引脚代替物理引脚**

上层写 `Bsp_Gpio_Write( BSP_PIN_OLED_SCL, 1 )`，看不到 `GPIOB`。
新增引脚：在 `Bsp_gpio.h` 枚举里加一项，在 `Bsp_gpio.c` 的映射表里加一行
（**两张表的顺序必须一致**）。

**3. 中断入口统一**

```c
void USART1_IRQHandler(void)
{
  /* USER CODE BEGIN USART1_IRQn 0 */
  Bsp_Uart_IrqHandler();
  return;                    /* 不走 HAL_UART_IRQHandler */
  /* USER CODE END USART1_IRQn 0 */
  HAL_UART_IRQHandler(&huart1);
}
```

`return` 放在 USER CODE 块内，CubeMX 重新生成代码时不会被覆盖。

## 换板子要改什么

只改 `board_config.h` + 本目录实现。如果发现要改到 `Services/` 才能跑，
说明封装漏了，**补在 Bsp 里，不要在业务层打补丁**。
