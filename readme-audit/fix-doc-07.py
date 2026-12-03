import io

p = "README.md"
s = io.open(p, encoding="utf-8").read()

old1 = ("  VIM_OP_GT_K    >k：Home,Home, ↑ ↓↑ × N, Home, Shift+Down ↓↑ × (N+1), Tab ↓↑（含本行共 N+1 行）\n"
        "  VIM_OP_LT_K    <k：同上，Shift+Tab ↓↑\n"
        "  （GT_*/LT_* 是 glue 内部执行码；层里只产出 IND_* 派发码，见 §4.6）\n")
new1 = ("  VIM_OP_GT_K    >k：Home,Home, ↑ ↓↑ × N, Home, Shift+Down ↓↑ × (N+1), Tab ↓↑（含本行共 N+1 行）\n"
        "  VIM_OP_LT_K    <k：同上，Shift+Tab ↓↑\n"
        "  >0 / >^ / >$ / >h / >l / >G / >gg\n"
        "               **已支持（2026-12-03 用户裁决）**：0/^/h/l 恒缩进当前 1 行（计数不扩行），\n"
        "               $ 按 count 缩进 N 行（2>$ = 2 行），G 缩进到文末、gg 缩进到文首；\n"
        "               反向 <0 / <$ / <G 同理（Shift+Tab）。这些目标**不设派发码**，\n"
        "               由 glue 的 kv_emit_indent_motion() 直接发键（见 §2.10d）\n"
        "  （GT_*/LT_* 是 glue 内部执行码；层里只产出 IND_* 派发码，见 §4.6）\n")
assert s.count(old1) == 1, ("old1 count", s.count(old1))
s = s.replace(old1, new1, 1)

old2 = ("  VIM_OP_LT_W / LT_B / LT_E / LT_J / LT_K\n"
        "                              glue 内部码：反缩进到 motion 范围（Shift+Tab）\n")
new2 = ("  VIM_OP_LT_W / LT_B / LT_E / LT_J / LT_K\n"
        "                              glue 内部码：反缩进到 motion 范围（Shift+Tab）\n"
        "  （>0 / >^ / >$ / >h / >l / >G / >gg 无专用码：缩进层收到这些键后由\n"
        "    kv_emit_indent_motion() 直接发键；0/^/h/l = 当前 1 行，$ 按 count N 行，\n"
        "    G/gg = 到文末/文首；反向 <0 / <$ / <G 同理）\n")
assert s.count(old2) == 1, ("old2 count", s.count(old2))
s = s.replace(old2, new2, 1)

io.open(p, "w", encoding="utf-8").write(s)
print("OK")
