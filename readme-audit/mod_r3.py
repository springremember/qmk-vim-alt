#!/usr/bin/env python3
# 层定义后半区域（§2.1 尾 - §2.9，原 701-1191）落地 2026-12-03 裁决 2/4
import re

P = '/home/springremember/fnos/home/project/myqmk/qmk-vim-fn/README.md'
s = open(P, encoding='utf-8').read()
log = []


def rep(old, new, label):
    global s
    n = s.count(old)
    if n == 1:
        s = s.replace(old, new)
        log.append("OK   " + label)
    elif n == 0:
        log.append("MISS " + label)
    else:
        log.append("DUP(%d) %s" % (n, label))


# A. §2.1 开头括注：不再说「没有 Z/ZZ」
rep("（`z` 与其它白名单外字母一样在本层吞掉：本项目没有 Z/ZZ 命令。）",
    "（`z` / `Z` 不再按白名单外字母吞掉：引擎提供 Z/ZZ，`ZZ` = 保存当前文件（发 `Ctrl+S`）；"
    "`.` 提供点重复。两者见下。）",
    "A §2.1 顶部 z/ZZ 说明")

# B. §2.1 「3a 单键命令」表追加 `.` 行（把原最后一行 └── 改为 ├──，新增 └──）
lines = s.split("\n")
idx = [i for i, ln in enumerate(lines) if "└── w/b/e → VIM_W/B/E" in ln]
if len(idx) == 1:
    i = idx[0]
    line = lines[i]
    k = line.index("└──")
    prefix = line[:k]
    rest = line[k + 3:]
    lines[i] = prefix + "├──" + rest
    lines.insert(i + 1, prefix + "└── . → VIM_DOT（点重复：重放上次修改；`3.` 重复 3 次；"
                               "前缀未决时 `.` 取消命令并丢弃该键）")
    s = "\n".join(lines)
    log.append("OK   B §2.1 单键命令表新增 . 行")
else:
    log.append("MISS B §2.1 单键命令表（命中 %d 处）" % len(idx))

# C. §2.2 白名单尾行：Z 提供 ZZ
rep("│    └── 白名单外一律吞掉（不发宿主；含 z → Z，本项目不提供）",
    "│    └── 白名单外一律吞掉（不发宿主）；`Z` 不再吞掉：提供 ZZ（保存当前文件 = `Ctrl+S`）",
    "C §2.2 白名单尾行")

# D. §2.3 Caps 段：Win 档待修 → 已修（keymap.c:63 / :72）
rep("Win 档写 `KC_CAPS` 会让 19 层打不开（`get_mods()` 看不到 Ctrl），2026-12-03 真机即此现象。",
    "2026-12-03 真机曾出现 Win 档该位为 `KC_CAPS` 的 bug，**已修**：`keymap.c:63`（Win BASE [3,0]）"
    "= `KC_LCTL`、`keymap.c:72`（Win Fn [3,0]）= `VIM_TOGGLE`；若误写 `KC_CAPS` 会让 19 层打不开"
    "（`get_mods()` 看不到 Ctrl）。",
    "D §2.3 Caps 已修")

# E. §2.1 H/K/L 段落之后补一条裁决注（承认提供 + 说明键位尚未接）
anchor = "> **H/K/L 不提供**（H 需读视口、K/L 无对应命令）；`J`、`S` 提供，映射见上。"
note = ("\n> **Z/ZZ 与 `.`：提供（2026-12-03 用户裁决）**：引擎已实现——`ZZ` = 保存（`Ctrl+S`），"
        "`.` = 点重复（重放上次修改），`3.` 重复 3 次；本文档按「提供」描述。"
        "当前 Air75 层里 16 层的 `.` 位、16/17 层的 `z`/`Z` 位仍是 `KC_NO`（键位未接），接上即可用。")
if s.count(anchor) == 1:
    s = s.replace(anchor, anchor + note)
    log.append("OK   E §2.1 裁决注")
else:
    log.append("MISS E §2.1 裁决注（命中 %d）" % s.count(anchor))

open(P, 'w', encoding='utf-8').write(s)
for l in log:
    print(l)
