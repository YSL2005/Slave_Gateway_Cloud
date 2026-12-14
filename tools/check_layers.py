#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
check_layers.py —— 分层依赖检查

编译前跑一遍。违规直接返回非 0，可以挂到 Keil 的 After Build，
让"跨层调用"根本编译不过。

用法:
    python tools/check_layers.py
    python tools/check_layers.py --root "E:\\HAL Code\\template"

返回码:
    0  通过
    1  有违规
    2  路径错误
"""

import argparse
import os
import re
import sys

# ---------------------------------------------------------------- 规则
# (适用目录前缀(相对 App/), 违规说明, 正则)
RULES = [
    # ---- Services：业务层不许碰硬件 ----
    ("Services", "业务层禁止调用 HAL 函数",
     r"\bHAL_[A-Za-z0-9_]+\s*\("),
    ("Services", "业务层禁止调用 HAL 宏",
     r"\b__HAL_[A-Za-z0-9_]+\s*\("),
    ("Services", "业务层禁止直接使用 GPIO 引脚号",
     r"\bGPIO[A-K]\b|\bGPIO_PIN_\d+\b"),
    ("Services", "业务层禁止引用外设句柄",
     r"\b(huart\d|htim\d|hadc\d|hspi\d|hi2c\d)\b"),
    ("Services", "业务层禁止 include CubeMX 外设头文件",
     r'#include\s+"(adc|tim|usart|dma|gpio)\.h"'),

    # ---- Drivers：器件驱动只依赖 Bsp ----
    ("Drivers", "驱动层禁止调用 HAL 函数",
     r"\bHAL_[A-Za-z0-9_]+\s*\("),
    ("Drivers", "驱动层禁止调用 HAL 宏",
     r"\b__HAL_[A-Za-z0-9_]+\s*\("),
    ("Drivers", "驱动层禁止直接使用 GPIO 引脚号（应走 Bsp_gpio）",
     r"\bGPIO[A-K]\b|\bGPIO_PIN_\d+\b"),
    ("Drivers", "驱动层禁止依赖业务层",
     r'#include\s+"(RegHolding|app_)'),

    # ---- Bsp：最底层，不认识任何上层 ----
    ("Bsp", "Bsp 禁止依赖业务层",
     r'#include\s+"(RegHolding|app_)'),
    ("Bsp", "Bsp 禁止依赖中间件（含 FreeRTOS）",
     r'#include\s+"(mb\.h|mbport\.h|port\.h|FreeRTOS\.h|task\.h|queue\.h|semphr\.h)"'),

    # ---- Middleware/Port_*：移植层只许向下 ----
    ("Middleware/Port_", "移植层禁止依赖业务层",
     r'#include\s+"(RegHolding|app_)'),
    ("Middleware/Port_", "移植层禁止直接操作外设实例（应走 Bsp）",
     r"\b(huart\d|htim\d|hadc\d)\s*\.\s*Instance|\b(huart\d|htim\d|hadc\d)\s*->"),
    ("Middleware/Port_", "移植层禁止 include HAL 头文件",
     r'#include\s+"stm32f1xx_hal\.h"'),
]

# 例外：文件名 -> 允许豁免的违规说明集合
EXCEPTIONS = {
    # FreeRTOS 断言回调需要关中断，用 CMSIS 内联（非外设操作），允许
    "app_system.c": {"业务层禁止调用 HAL 函数", "业务层禁止调用 HAL 宏"},
}

SOURCE_EXT = (".c", ".h")

# 这些目录故意不套分层规则（第三方库原版，允许它自己依赖自己）
IGNORED_PREFIXES = (
    "Middleware/Mid_",
)


# ---------------------------------------------------------------- 去注释
def strip_comments(text):
    """把 /* */ 和 // 注释替换成空格，保留换行，行号不变。"""
    out = []
    i = 0
    n = len(text)
    in_block = False

    while i < n:
        ch = text[i]

        if in_block:
            if ch == "*" and i + 1 < n and text[i + 1] == "/":
                out.append("  ")
                i += 2
                in_block = False
            else:
                out.append("\n" if ch == "\n" else " ")
                i += 1
            continue

        if ch == "/" and i + 1 < n and text[i + 1] == "*":
            in_block = True
            out.append("  ")
            i += 2
            continue

        if ch == "/" and i + 1 < n and text[i + 1] == "/":
            while i < n and text[i] != "\n":
                out.append(" ")
                i += 1
            continue

        if ch == '"':
            out.append(ch)
            i += 1
            while i < n and text[i] != '"':
                if text[i] == "\\" and i + 1 < n:
                    out.append(text[i])
                    i += 1
                out.append(text[i])
                i += 1
            if i < n:
                out.append(text[i])
                i += 1
            continue

        out.append(ch)
        i += 1

    return "".join(out)


# ---------------------------------------------------------------- 扫描
def find_violations(root):
    """返回 (违规列表, 扫描到的全部文件, 被规则覆盖的文件)"""
    app_dir = os.path.join(root, "App")
    if not os.path.isdir(app_dir):
        return None

    violations = []
    all_files = []
    covered = set()

    for dirpath, _dirnames, filenames in os.walk(app_dir):
        for name in filenames:
            if not name.endswith(SOURCE_EXT):
                continue

            full = os.path.join(dirpath, name)
            rel = os.path.relpath(full, app_dir).replace("\\", "/")
            allowed = EXCEPTIONS.get(name, set())
            all_files.append(rel)

            try:
                with open(full, "r", encoding="utf-8", errors="replace") as f:
                    raw = f.read()
            except OSError:
                continue

            lines = strip_comments(raw).split("\n")

            for prefix, reason, pattern in RULES:
                if not rel.startswith(prefix):
                    continue

                covered.add(rel)          # 有规则关心它

                if reason in allowed:
                    continue

                regex = re.compile(pattern)
                for lineno, line in enumerate(lines, 1):
                    if regex.search(line):
                        violations.append((rel, lineno, reason,
                                           raw.split("\n")[lineno - 1].strip()))

    return violations, all_files, covered


# ---------------------------------------------------------------- 入口
def main():
    ap = argparse.ArgumentParser(
        description="检查 App/ 下的分层依赖是否被破坏。",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="示例: python tools/check_layers.py",
    )
    ap.add_argument("--root", default=None,
                    help="工程根目录（默认取本脚本所在目录的上一级）")
    args = ap.parse_args()

    root = os.path.abspath(args.root or
                           os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

    if not os.path.isdir(os.path.join(root, "App")):
        print("[错误] 在 %s 下找不到 App/ 目录" % root, file=sys.stderr)
        return 2

    violations, all_files, covered = find_violations(root)

    print("=" * 64)
    print(" 分层依赖检查")
    print(" " + root)
    print("=" * 64)

    # 哪些文件没有任何规则"认领"——新增目录时最容易漏掉
    uncovered = [f for f in all_files
                 if f not in covered
                 and not any(f.startswith(p) for p in IGNORED_PREFIXES)]

    if not violations:
        print("\n[通过] 没有发现跨层依赖。")

    if uncovered:
        print("\n【未纳入分层检查的文件】(共 %d 个)" % len(uncovered))
        for name in uncovered[:10]:
            print("  " + name)
        if len(uncovered) > 10:
            print("  ...")
        print("  提示：新增目录后到本脚本的 RULES 里补一条规则，否则这些文件不受约束。")

    if not violations:
        print()
        return 0

    print("\n发现 %d 处违规：\n" % len(violations))
    for rel, lineno, reason, text in violations:
        print("  %s:%d" % (rel, lineno))
        print("    %s" % reason)
        print("    > %s" % text)
        print()

    print("-" * 64)
    print("修复方向：硬件操作下沉到 App/Bsp，上层只调 Bsp_xxx()。")
    print("-" * 64)
    return 1


if __name__ == "__main__":
    sys.exit(main())
