import io

p = "README.md"
s = io.open(p, encoding="utf-8").read()

old1 = "  VIM_S_UPPER Home,Home,Shift+End,Shift+→,Ctrl+X ↓↑,Shift+Enter,← → 进 Insert（S ≡ cc）\n"
new1 = ("  VIM_S_UPPER Home,Home,Shift+Down ↓↑×(N−1),Shift+End ↓↑,Shift+→ ↓↑,Ctrl+X ↓↑,\n"
        "              Shift+Enter ↓↑,← ↓↑ → 进 Insert（S ≡ cc；带 count N 时改 N 行 ≡ Ncc，\n"
        "              与 C_UPPER「NORMAL 下带 count N>1」同式：先下移 (N−1) 再 Shift+End/Shift+→）\n")
assert s.count(old1) == 1, ("old1 count", s.count(old1))
s = s.replace(old1, new1, 1)

old2 = ("  范围   ──→ s/c/cc/C 的计数是范围（删几个字符/几行），文本只插一次\n"
        "             S 的计数有冲突：§2.2 写「Ncc」，但 §4.5b 的 `VIM_S_UPPER` 只有单行序列——\n"
        "             **以 §4.5b 为准，3S 当前按 1 行**；若要 Ncc，先补 §4.5b 的 count 展开\n")
new2 = ("  范围   ──→ s/c/cc/C/S 的计数是范围（删几个字符/几行），文本只插一次\n"
        "             S 与 cc 同等：N 是行数（3S ≡ 3cc），改完 N 行后只留一个空行再进 Insert\n"
        "             （展开见 §4.5b 的 `VIM_S_UPPER`：先 Shift+Down ×(N−1)，再 Shift+End/Shift+→）\n")
assert s.count(old2) == 1, ("old2 count", s.count(old2))
s = s.replace(old2, new2, 1)

io.open(p, "w", encoding="utf-8").write(s)
print("OK")
