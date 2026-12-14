# App/Middleware —— 中间件层

本目录里有**两种性质完全不同**的代码，靠前缀区分：

| 目录 | 谁写的 | 能不能改 | 换芯片要改吗 | 换产品要改吗 |
|---|---|---|---|---|
| `Mid_FreeRTOS/` | 第三方（FreeRTOS 原版） | **不能改** | 换 `PORT/port.c` | 不用 |
| `Mid_Modbus/` | 第三方（FreeModbus 原版） | **不能改** | 不用 | 不用 |
| `Port_Modbus/` | **你写的移植层** | 改这里 | **要改** | 不用 |

> 判断标准：**换了产品也不用改的，才配住在这层。**

## Mid_* 为什么不能改

- 升级库版本时可以直接整个目录覆盖，不会丢你的改动
- `git status` 里看不到它们被修改，说明"第三方代码确实没动过"——面试时这点很有说服力

**确实需要打补丁时**：复制到 `Port_` 层改，不要动 `Mid_`。

## Port_Modbus 的三个文件

| 文件 | 干什么 | 换芯片 |
|---|---|---|
| `portserial.c` | RS-485 DE 时序、11-bit 帧格式、UART 中断分发 | 改 DR 适配段 |
| `porttimer.c` | T3.5 字符超时 | 改定时器封装 |
| `portevent.c` | 事件队列（FreeRTOS 队列） | 一般不用改 |
| `port.h` | 类型定义、临界区宏、ISR 入口声明 | 一般不用改 |

## 依赖规则

`Port_Modbus` 允许：
- 向下：调 HAL、include `App/Bsp/` 的头文件
- 向上：被 `App/Services/` 调用

`Port_Modbus` **不允许**：
- include 任何 `Services/` 的头文件
- 出现业务变量（`usRegHoldingBuf` 之类）

## 中断接法

`Core/Src/stm32f1xx_it.c` 里只做转发并立刻返回，避免 CubeMX 重新生成时冲突：

```c
void USART1_IRQHandler(void)
{
  /* USER CODE BEGIN USART1_IRQn 0 */
  vMBPortUART_IRQHandler();
  return;                    /* 由移植层独占，不走 HAL */
  /* USER CODE END USART1_IRQn 0 */
  HAL_UART_IRQHandler(&huart1);
}
```
