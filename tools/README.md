# tools/ —— 项目里的"自动化小工具"

## 这是什么

`tools/` 里放的是**在你自己电脑上跑的脚本**，不是单片机里的代码。

- 不会被打包进固件，不占 flash，不影响程序运行；
- 作用是：把每次都要手动重复、又容易出错的事，交给程序自动做。

三个脚本分别解决三个痛点。**现在只需要用 `map_analyze.py`**，另外两个等到对应阶段再写。

| 脚本 | 什么时候用 | 输入 | 输出 | 解决什么痛点 |
|---|---|---|---|---|
| `map_analyze.py` | **每次编译**（现在就要） | `.map` | flash/RAM 占用报告 | "我还剩多少空间？谁占的？" |
| `crash_decode.py` | 第 2 周（崩溃诊断） | 崩溃记录 + `.map` | 崩溃的源码行号 | "0x08004F2A 是什么意思？" |
| `ota_pack.py` | 第 6 周（OTA） | `app.bin` + 版本号 | 带包头/签名的升级包 | "手动拼包头容易错一个字节" |

---

## 一、安装 Python（只需一次）

1. 打开 <https://www.python.org/downloads/> 下载 Windows 版
2. 安装时**务必勾选 `Add python.exe to PATH`**
3. 装完打开 PowerShell（Win+X → 终端），输入：

```powershell
python --version
```

看到 `Python 3.x.x` 就成功了。**不需要 `pip install` 任何东西**，脚本只用标准库。

---

## 二、map_analyze.py 怎么用

### 第 1 步：确认 Keil 会生成 .map 文件

Keil 菜单：`Options for Target` → `Listing` 标签 → 勾选 `Linker Listing` 下的 `Memory Map`。

编译成功后，map 文件在：

```
MDK-ARM\<工程名>\<工程名>.map
```

### 第 2 步：运行

先拿自带的假数据试一下（`sample_project.map` 是我造的样例，不用你编译）：

```powershell
python tools\map_analyze.py tools\sample_project.map --flash 64K --ram 20K
```

再跑你自己的：

```powershell
python tools\map_analyze.py MDK-ARM\Project\Project.map --flash 64K --ram 20K
```

参数说明：

| 参数 | 含义 | 可写形式 |
|---|---|---|
| 第一个参数 | map 文件路径 | 必填 |
| `--flash` | 芯片 flash 容量 | `64K` / `64KB` / `65536` |
| `--ram` | 芯片 RAM 容量 | `20K` / `20480` |
| `--top` | 只显示前 N 个模块（0=全部） | 默认 15 |

### 第 3 步：看懂输出

```
【总量】
  FLASH    29.8 KB / 64.0 KB   ( 46.6%)   剩余 34.2 KB
  RAM       1.3 KB / 20.0 KB   (  6.4%)   剩余 18.7 KB

【FLASH 占用 Top 10】
  stm32f1xx_hal_rcc.o                    8.2 KB        0 B   27.6%
  stm32f1xx_hal.o                        4.1 KB        0 B   13.7%
  mqtt_packet.o                          2.5 KB        0 B    8.5%
```

- **FLASH**：占了多少、百分比、还剩多少。超过 85% 会自动标 `<-- 接近上限!`
- **Top 表**：哪个模块吃掉最多空间。`stm32f1xx_hal_rcc.o` 排第一是正常的（HAL 时钟驱动很大）
- **RAM 占用 Top**：谁占静态内存

### 第 4 步：挂到 Keil 上，编译完自动跑

`Options for Target` → `User` 标签 → `After Build/Rebuild` 区域：

1. 勾选 `Run #1`
2. 填：

```
C:\Users\你的用户名\AppData\Local\Programs\Python\Python313\python.exe ..\tools\map_analyze.py .\Project\Project.map --flash 64K --ram 20K
```

> 用 `where python` 查到你的真实 python.exe 路径。
> `.\Project\Project.map` 是相对 `MDK-ARM\` 目录的路径，按你的工程名改。
> 脚本出错时会返回非 0，Keil 会把编译标记为失败——这是故意的，避免你忽略报错。

---

## 三、报告里的数字是怎么来的

Keil 的 `.map` 文件末尾有这几行：

```
    Total RO  Size (Code + RO Data)                30542 (  29.83kB)
    Total RW  Size (RW Data + ZI Data)              1304 (   1.27kB)
    Total ROM Size (Code + RO Data + RW Data)      30558 (  29.84kB)
```

对应关系：

| 指标 | 公式 | 本例 |
|---|---|---|
| **flash 占用** | Code + RO-data + RW-data | 30558 B |
| **RAM 占用** | RW-data + ZI-data | 1304 B |

**为什么 RW-data 被算了两次？**
RW-data 是"有初值的全局变量"（比如 `int mode = 3;`）。

- 初值 `3` 必须存在 flash 里（掉电不丢），上电时由启动代码搬到 RAM；
- 运行时变量本身住在 RAM 里。

所以它在 flash 和 RAM 里各占一份。**ZI-data** 是"初值为 0 的全局变量"（`int buf[128];`），初值不用存，只占 RAM。

分模块的数据来自 map 中间那张 `Image component sizes` 表，每行格式是：

```
   Code(含data)   RO Data   RW Data   ZI Data   Debug   模块名
```

脚本就是读这张表，把每个模块的 `Code+RO+RW` 加起来当 flash、`RW+ZI` 加起来当 RAM。

---

## 四、常见问题

**Q：`[错误] 没解析到任何数据`**
A：说明这不是 Keil 的 map。确认 `Options for Target → Listing → Linker Listing → Memory Map` 已勾选，重新编译。

**Q：`python` 不是内部或外部命令**
A：安装时没勾 PATH。重新安装并勾选，或直接用完整路径调用。

**Q：数字和 Keil 编译窗口的 `Program Size` 对不上**
A：以 map 为准。Keil 窗口那行有时不含某些段，map 是链接器最终结果。

**Q：中文显示成乱码**
A：Windows 终端编码问题。执行 `chcp 65001` 切到 UTF-8，或用 Windows Terminal。
