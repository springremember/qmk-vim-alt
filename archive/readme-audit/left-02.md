# 遗留第 2 条：VIM_S_UPPER 无 count 展开 vs §2.2「Ncc」

结论：**方案一 —— 给 §4.5b 的 `VIM_S_UPPER` 补 N 行展开**（未改代码，未 commit）。

## 选择依据（不是拍脑袋，按现役实现定）

- 现役实现 `~/qmk-build/.../keymaps/vim/qmk-vim-fn/engine/src/normal.c:122`：
  `case T_S_BIG: kv_emit_line_op(KV_C, n); s_mode = KV_MODE_INSERT;`
  —— S 走的就是带 count 的行级操作，与 `cc` 同一个执行函数。
- `engine/src/command.c:245 kv_emit_line_op()`：`Home,Home, Shift+Down×(n−1), Shift+End,
  Shift+→, Ctrl+X`，`cc`/`S` 再补 `Shift+Enter,←` 造空行。
- 归档旧实现 `archive/legacy-16-layer-impl/src/vim_impl.c:809 do_s_upper()` 同样有
  `for (i=0; i+1<n; i++) hold_emit(KC_DOWN)`。

即「S 支持 count 改 N 行」是代码既有行为，文档反而落后 → 不能选方案二（删能力），
只能把 §4.5b 补全，让 §2.2 的说法有据可依。

## 改了哪些地方（行号按改后文件，文件正被其他子代理并发编辑，行号会漂）

1. `README.md` §4.5b 执行表，`VIM_S_UPPER` 条目（约 **2294–2296** 行）
   - 原：`VIM_S_UPPER Home,Home,Shift+End,Shift+→,Ctrl+X ↓↑,Shift+Enter,← → 进 Insert（S ≡ cc）`（单行）
   - 新：前缀补 `Shift+Down ↓↑×(N−1)`，并注明「带 count N 时改 N 行 ≡ Ncc，
     与 C_UPPER『NORMAL 下带 count N>1』同式」
   - 保留原有 `Home,Home` 双 Home、`Shift+End,Shift+→`（含换行）、`Shift+Enter,←`（留空行）不变。

2. `README.md` §3.3.7「计数」的「范围」段（约 **1516–1518** 行）
   - 原：`s/c/cc/C` + 「S 的计数有冲突……**以 §4.5b 为准，3S 当前按 1 行**」（这条自相矛盾的
     说明正是本遗留项的实质，必须一并删掉，否则两处仍打架）
   - 新：`s/c/cc/C/S`，并写明「S 与 cc 同等：N 是行数（3S ≡ 3cc）……展开见 §4.5b 的
     `VIM_S_UPPER`」。

3. 未改：§2.2 第 **786** 行 `s → VIM_S_UPPER …… 带 count N 时改 N 行 ≡ Ncc，N>1 的展开见 §4.5b`
   ——它原本就是说「见 §4.5b」，现在 §4.5b 真有展开，无需改动即自洽。

## 校验

- `grep "S 的计数有冲突"` → 0（矛盾表述已清零）
- `grep "s → VIM_S_UPPER"`（§2.2）、§3.3.7 范围段、§4.5b `VIM_S_UPPER` 三处口径一致：S 计数 = 行数。
- 写文件全程 `flock /tmp/readme.lock`（脚本：`readme-audit/fix-left-02.py`）。
- 未 commit、未改任何代码。README 现为并发编辑状态（其他子代理同时在改），
  本次两处替换按完整字符串匹配 + 断言比对，未与其他改动冲突。

## 备注（给主代理）

- 现役实现在 `~/qmk-build`，README 现在描述的 S 计数行为与代码一致。
- 若之后有人把 `kv_emit_line_op(KV_C, n)` 改成固定 1 行，则 §4.5b 需回退本改动——
  本次只统一文档，不改行为。
