#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
stack_report.py —— 从 Keil 的 --callgraph 报告（.htm）里提取静态最坏栈深

背景：
    Keil 链接时会带 --callgraph，生成 <工程>.htm，里面记录了每个函数的
    自身栈帧大小、以及从它出发的最坏调用链深度（Max Depth）。
    这个文件是 HTML，几百 KB，靠浏览器里手搜很痛苦，所以用脚本把它变成一张表。

用法：
    python tools/stack_report.py MDK-ARM\\template\\template.htm
    python tools/stack_report.py <htm> --prefix Task_        # 只看任务入口
    python tools/stack_report.py <htm> --all --top 20        # 看全局最深的 20 个

约定：
    - 任务栈总需求 = 64 字节初始上下文 + Max Depth
      （FreeRTOS 创建任务时会先铺 16 Word 的假上下文：R0-R3、R12、LR、PC、
        xPSR、R4-R11，这 64 字节永远算已用）
    - 安全系数取 1.3，最终按 8 Word 向上取整
"""

import argparse
import html
import math
import os
import re
import sys

# 函数条目行：  Task_Modbus (Thumb, 40 bytes, Stack size 0 bytes, task_modbus.o(i.Task_Modbus))
FUNC_RE = re.compile(
    r"^(?P<name>[A-Za-z_]\w*)\s+\(Thumb,\s*\d+\s+bytes,\s*Stack size\s+(?P<frame>\d+)\s+bytes"
)
DEPTH_RE = re.compile(r"Max Depth\s*=\s*(?P<depth>\d+)")
CHAIN_RE = re.compile(r"Call Chain\s*=\s*(?P<chain>.+)$")
GLOBAL_RE = re.compile(r"Maximum Stack Usage\s*=\s*(?P<size>\d+)\s*bytes")
# 函数指针表条目： eMBFuncReadHoldingRegister from xxx.o(i.xxx) referenced 2 times from mb.o(.data)
FPTR_RE = re.compile(
    r"^(?P<name>\w+)\s+from\s+\S+\(.*?\)\s+referenced\s+.*?\s+from\s+\S+?\((?P<sec>\.[a-z]+)\)"
)

TASK_CONTEXT_BYTES = 64        # FreeRTOS 任务初始上下文（16 Word）
SAFETY_FACTOR = 1.3


def load_lines(path):
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        raw = f.read()
    txt = re.sub(r"<[^>]+>", "", raw)      # 去掉所有 HTML 标签
    txt = html.unescape(txt)               # &rArr; &nbsp; &#060; 等还原
    return txt.splitlines()


def parse(lines):
    """返回 [(name, frame, max_depth, chain), ...]"""
    entries = []
    n = len(lines)
    for i in range(n):
        m = FUNC_RE.match(lines[i].strip())
        if not m:
            continue
        depth = None
        chain = ""
        for k in range(i + 1, min(i + 5, n)):        # 往后再看几行
            dm = DEPTH_RE.search(lines[k])
            if dm:
                depth = int(dm.group("depth"))
                cm = CHAIN_RE.search(lines[k])
                if cm:
                    chain = cm.group("chain").strip()
                break
        entries.append((m.group("name"), int(m.group("frame")), depth, chain))
    return entries


def need_words(max_depth):
    """字节需求（含初始上下文）换算成 Word，并按 8 的倍数向上取整"""
    total = max_depth + TASK_CONTEXT_BYTES
    raw_words = total / 4.0
    with_margin = raw_words * SAFETY_FACTOR
    return math.ceil(with_margin / 8.0) * 8


def main():
    ap = argparse.ArgumentParser(
        description="从 Keil --callgraph 报告里提取静态最坏栈深",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="示例: python tools/stack_report.py MDK-ARM\\template\\template.htm",
    )
    ap.add_argument("htm", help="Keil 生成的 .htm 调用图报告")
    ap.add_argument("--prefix", default="Task_",
                    help="只显示名字以此开头的函数（默认 Task_）")
    ap.add_argument("--no-filter", action="store_true",
                    help="不按前缀过滤，列出所有函数")
    ap.add_argument("--all", action="store_true", help="额外列出全局最深的 N 个函数")
    ap.add_argument("--top", type=int, default=12, help="配合 --all 使用，默认 12")
    args = ap.parse_args()

    if not os.path.isfile(args.htm):
        print("[错误] 找不到文件: %s" % args.htm, file=sys.stderr)
        return 2

    lines = load_lines(args.htm)

    global_size = None
    for line in lines:
        gm = GLOBAL_RE.search(line)
        if gm:
            global_size = int(gm.group("size"))
            break

    entries = [e for e in parse(lines) if e[2] is not None]

    if not entries:
        print("[错误] 没解析到任何 Max Depth，可能不是 --callgraph 生成的报告。", file=sys.stderr)
        return 3

    bar = "=" * 74
    print(bar)
    print(" 静态栈深报告  " + os.path.basename(args.htm))
    print(bar)

    if global_size is not None:
        print("\n全局最大栈深（复位→main 路径，走主栈 MSP）: %d 字节" % global_size)
        print("  └─ 这是启动文件里 Stack_Size 对应的账，不是任务栈")

    # ---- 任务入口 ----
    targets = entries if args.no_filter else \
        [e for e in entries if e[0].startswith(args.prefix)]
    targets.sort(key=lambda e: e[2], reverse=True)

    if targets:
        print("\n【任务入口的最坏栈深】")
        print("  %-20s %8s %10s %10s %10s" % ("任务", "自身帧", "MaxDepth", "总需求", "建议栈"))
        print("  " + "-" * 66)
        for name, frame, depth, _chain in targets:
            total = depth + TASK_CONTEXT_BYTES
            words = need_words(depth)
            print("  %-20s %7d B %9d B %9d B %7d 格" %
                  (name, frame, depth, total, words))
        print("\n  总需求 = MaxDepth + 64 B 初始上下文；建议栈 = 总需求 × 1.3，按 8 格取整")

        print("\n【最深调用链】")
        for name, _frame, depth, chain in targets:
            print("\n  %s  (%d B)" % (name, depth))
            if chain:
                # 报告里的箭头可能是 "->" 或 Unicode 的 "⇒"（来自 &rArr;）
                parts = [p.strip() for p in re.split(r"->|⇒", chain) if p.strip()]
                for idx, part in enumerate(parts):
                    print("      " + "  " * idx + ("-> " if idx else "") + part)
            else:
                print("      (没有更深调用)")

    # ---- 函数指针盲区 ----
    depth_of = {e[0]: e[2] for e in entries}
    blind = []
    for line in lines:
        fm = FPTR_RE.match(line.strip())
        if not fm:
            continue
        name, sec = fm.group("name"), fm.group("sec")
        if sec not in (".data", ".constdata", ".bss"):
            continue                       # 只关心"指针表"，不是中断向量表
        if name.startswith("Task_"):
            continue                       # 任务入口本身就靠指针表注册，不用警告
        d = depth_of.get(name)
        if d is None or d < 64:
            continue                       # 太浅的不用管
        blind.append((name, d))

    if blind:
        blind.sort(key=lambda x: x[1], reverse=True)
        print("\n【函数指针盲区 —— 这些深度没有被上面的任务统计自动计入】")
        print("  原因：通过函数指针调用，链接器看不到调用关系（Untraceable）")
        for name, d in blind[:8]:
            print("    %-36s 最深 %4d B" % (name, d))
        print("  提示：若某任务会经由指针调用它们，任务真实上界 = 该任务链深度 + 这里的深度")
    if args.all:
        print("\n【全局最深 Top %d】" % args.top)
        for name, frame, depth, _ in sorted(entries, key=lambda e: e[2], reverse=True)[:args.top]:
            print("  %-34s 自身 %4d B   最深 %5d B" % (name, frame, depth))

    print("\n" + bar)
    return 0


if __name__ == "__main__":
    sys.exit(main())
