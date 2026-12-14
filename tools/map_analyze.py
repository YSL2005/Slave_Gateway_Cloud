#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
map_analyze.py —— 解析 Keil MDK (armlink) 生成的 .map 文件，输出 flash / RAM 占用报告。

用法:
    python map_analyze.py <map文件> [--flash 64K] [--ram 20K] [--top 15]

示例:
    python map_analyze.py MDK-ARM/Project/Project.map --flash 64K --ram 20K
    python map_analyze.py Project.map --flash 131072 --ram 20480

说明:
    - flash 占用 = Code + RO Data + RW Data（RW 的初值要存在 flash 里）
    - RAM   占用 = RW Data + ZI Data
    - 只依赖 Python 标准库，无需 pip install
"""

import argparse
import os
import re
import sys


# ---------------------------------------------------------------- 显示宽度处理
def dwidth(text):
    """计算字符串在等宽终端里的显示宽度（中文算 2 格）。"""
    w = 0
    for ch in text:
        w += 2 if ord(ch) > 0x2E7F else 1
    return w


def pad(text, width, align="left"):
    """按显示宽度补齐空格。"""
    gap = max(0, width - dwidth(text))
    if align == "right":
        return " " * gap + text
    return text + " " * gap


def fmt_kb(nbytes):
    """字节数 -> 人类可读。"""
    if nbytes >= 1024 * 1024:
        return "%.1f MB" % (nbytes / 1024.0 / 1024.0)
    if nbytes >= 1024:
        return "%.1f KB" % (nbytes / 1024.0)
    return "%d B" % nbytes


def parse_capacity(text):
    """把 '64K' / '64KB' / '65536' / '20K' 解析成字节数。"""
    if text is None:
        return None
    s = str(text).strip().upper().replace(" ", "")
    m = re.match(r"^([0-9.]+)\s*(K|KB|M|MB|B)?$", s)
    if not m:
        raise argparse.ArgumentTypeError("无法识别容量: %r（示例: 64K / 65536 / 1M）" % text)
    value = float(m.group(1))
    unit = m.group(2) or "B"
    if unit in ("K", "KB"):
        value *= 1024
    elif unit in ("M", "MB"):
        value *= 1024 * 1024
    return int(value)


# ---------------------------------------------------------------- map 文件解析
# Keil 的 "Image component sizes" 表里，每行是 6 个数字 + 对象名:
#   Code(其中 inc. data)  RO Data  RW Data  ZI Data  Debug  Object Name
ROW_RE = re.compile(
    r"^\s*(\d+)\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)\s+(\S.*?)\s*$"
)
# 汇总行: Total RO Size (Code + RO Data)   5300 (   5.18kB)
TOTAL_RE = re.compile(
    r"^\s*Total\s+(RO|RW|ROM)\s+Size.*?\)\s+(\d+)\s+\(", re.IGNORECASE
)


def read_text(path):
    """Keil 的 map 通常是 ASCII，但对象名里可能有本地编码字符，做多编码兜底。"""
    for enc in ("utf-8", "gbk", "latin-1"):
        try:
            with open(path, "r", encoding=enc) as f:
                return f.read()
        except UnicodeDecodeError:
            continue
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        return f.read()


def parse_map(path):
    """返回 (汇总字典, 模块列表)。"""
    text = read_text(path)
    lines = text.splitlines()

    totals = {}
    for line in lines:
        m = TOTAL_RE.match(line)
        if m:
            key = m.group(1).upper()
            if key not in totals:          # 取第一次出现（最终汇总）
                totals[key] = int(m.group(2))

    modules = []
    # 只在包含 "Object Name" 表头的块里收集数据行
    in_table = False
    for line in lines:
        head = line.upper()
        if ("OBJECT NAME" in head or "LIBRARY MEMBER NAME" in head) and "CODE" in head:
            in_table = True
            continue
        if not in_table:
            continue
        stripped = line.strip()
        if not stripped:
            continue                       # 空行不算表格结束（表头后常有空行）
        if set(stripped) <= set("=-"):
            in_table = False               # 分隔线，表格结束
            continue
        m = ROW_RE.match(line)
        if not m:
            continue
        name = m.group(7).strip()
        if "TOTALS" in name.upper():       # Grand Totals / ELF Image Totals 跳过
            continue
        code = int(m.group(1))
        ro = int(m.group(3))
        rw = int(m.group(4))
        zi = int(m.group(5))
        modules.append(
            {"name": name, "code": code, "ro": ro, "rw": rw, "zi": zi,
             "flash": code + ro + rw, "ram": rw + zi}
        )
    return totals, modules


# ---------------------------------------------------------------- 报告输出
def print_report(totals, modules, flash_cap, ram_cap, top_n, path):
    flash_used = totals.get("ROM")
    if flash_used is None:
        flash_used = totals.get("RO", 0) + sum(m["rw"] for m in modules)
    ram_used = totals.get("RW")
    if ram_used is None:
        ram_used = sum(m["ram"] for m in modules)
    code = sum(m["code"] for m in modules)
    ro = sum(m["ro"] for m in modules)
    rw = sum(m["rw"] for m in modules)
    zi = sum(m["zi"] for m in modules)

    line = "=" * 66
    print(line)
    print(" 资源占用报告  " + os.path.basename(path))
    print(line)

    # ---- 总量
    print("\n【总量】")
    if flash_cap:
        pct = flash_used * 100.0 / flash_cap
        free = flash_cap - flash_used
        flag = "  <-- 接近上限!" if pct >= 85 else ""
        print("  FLASH  {0:>9} / {1:<9} ({2:5.1f}%)   剩余 {3}{4}".format(
            fmt_kb(flash_used), fmt_kb(flash_cap), pct, fmt_kb(free), flag))
    else:
        print("  FLASH  {0:>9}   (未提供 --flash，无法算占比)".format(fmt_kb(flash_used)))
    if ram_cap:
        pct = ram_used * 100.0 / ram_cap
        free = ram_cap - ram_used
        flag = "  <-- 接近上限!" if pct >= 85 else ""
        print("  RAM    {0:>9} / {1:<9} ({2:5.1f}%)   剩余 {3}{4}".format(
            fmt_kb(ram_used), fmt_kb(ram_cap), pct, fmt_kb(free), flag))
    else:
        print("  RAM    {0:>9}   (未提供 --ram，无法算占比)".format(fmt_kb(ram_used)))

    # ---- 分项
    print("\n【分项】")
    print("  Code {0}   RO-data {1}   RW-data {2}   ZI-data {3}".format(
        fmt_kb(code), fmt_kb(ro), fmt_kb(rw), fmt_kb(zi)))

    # ---- 按 flash 排序
    shown = modules
    if top_n and top_n > 0 and len(modules) > top_n:
        shown = sorted(modules, key=lambda m: m["flash"], reverse=True)[:top_n]
        print("\n【FLASH 占用 Top %d】(共 %d 个模块，其余省略)" % (top_n, len(modules)))
    else:
        shown = sorted(modules, key=lambda m: m["flash"], reverse=True)
        print("\n【FLASH 占用】(共 %d 个模块)" % len(modules))

    print("  " + pad("模块", 34) + pad("FLASH", 11, "right")
          + pad("RAM", 11, "right") + pad("占比", 8, "right"))
    print("  " + "-" * 62)
    for m in shown:
        pct = (m["flash"] * 100.0 / flash_used) if flash_used else 0.0
        name = m["name"] if dwidth(m["name"]) <= 32 else m["name"][:30] + ".."
        print("  " + pad(name, 34) + pad(fmt_kb(m["flash"]), 11, "right")
              + pad(fmt_kb(m["ram"]), 11, "right") + pad("%.1f%%" % pct, 8, "right"))

    # ---- 按 RAM 排序（只列前 10）
    ram_sorted = sorted(modules, key=lambda m: m["ram"], reverse=True)
    ram_sorted = [m for m in ram_sorted if m["ram"] > 0][:10]
    if ram_sorted:
        print("\n【RAM 占用 Top %d】" % len(ram_sorted))
        for m in ram_sorted:
            print("  " + pad(m["name"][:32], 34) + pad(fmt_kb(m["ram"]), 11, "right"))

    print("\n" + line)


def main():
    ap = argparse.ArgumentParser(
        description="解析 Keil MDK 的 .map 文件，报告 flash/RAM 占用。",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="示例: python map_analyze.py Project.map --flash 64K --ram 20K",
    )
    ap.add_argument("mapfile", help=".map 文件路径（Keil 默认在 MDK-ARM/<工程名>/ 下）")
    ap.add_argument("--flash", type=parse_capacity, default=None, help="芯片 flash 容量，如 64K")
    ap.add_argument("--ram", type=parse_capacity, default=None, help="芯片 RAM 容量，如 20K")
    ap.add_argument("--top", type=int, default=15, help="只显示 flash 占用前 N 个模块（0=全部）")
    args = ap.parse_args()

    if not os.path.isfile(args.mapfile):
        print("[错误] 找不到文件: %s" % args.mapfile, file=sys.stderr)
        print("       提示: Keil 编译成功后 .map 在 MDK-ARM/<工程名>/<工程名>.map", file=sys.stderr)
        return 2

    totals, modules = parse_map(args.mapfile)
    if not modules and not totals:
        print("[错误] 没解析到任何数据，可能这不是 Keil 的 map 文件。", file=sys.stderr)
        print("       请确认 Options for Target -> Listing -> Linker Listing 里勾选了 Memory Map。",
              file=sys.stderr)
        return 3

    print_report(totals, modules, args.flash, args.ram, args.top, args.mapfile)
    return 0


if __name__ == "__main__":
    sys.exit(main())
