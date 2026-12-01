> **文件说明**：以下第一段（到下一个分隔线前）是 `/tmp/impl-a/notes.md` 原文，
> 保留作历史对照。本次交付对应 `/tmp/impl-final/impl.c`；原文中与本次改动冲突
> 的条目（§7 第 1/3/8 条、验证段里的 352 等）以末尾「2026-12-02 优化改动」为准。

# qmk-vim-fn 实现要点（/tmp/impl-a/impl.c）

实现只依赖 `testsuite-b/stub/qmk.h` 的最小 QMK 接口；提供 `vim_cfg`、`keymaps[16][1][96]`、
`process_record_user`、`matrix_scan_user`、`keyboard_post_init_user` 的强定义。
`keymaps` 在构造函数里建表（过滤单测时也能直接查表），`keyboard_post_init_user` 会重建并复位全部状态。

验证命令与结果：

```
cd /tmp/testsuite-b && make clean && make test SUT=/tmp/impl-a/impl.c
behavior cases: 360  pass: 360  fail: 0  skip: 0
make self-test（6 条夹具自检）: 6 / 6

（2026-12-02 第 2 轮：套件修正 L40/E80 并新增 X01–X08 后，按修正后的 360 条重新验证。）
```

## 1. 16 层表

层号使用 testsuite-b 默认值（`vim_cfg` 同值），模式层 TO 严格互斥，修饰层 LM 叠加：

| 层 | 字段 | 用途 | 内容要点 |
|---|---|---|---|
| 0 | base_layer | BASE / Insert | 全键盘直通；Shift = KC_LSFT；Fn 位 = MO(5) |
| 1 | normal_layer | NORMAL | h/j/k/l→方向、0→Home、i/a/o/p/u/s/w/b/e/x→VIM_*；1-9→VIM_1..9；d/c/y/g→TO(操作符/G)；Esc→KC_ESC；Shift→LM(6)、Ctrl→LM(8)；Alt/GUI→KC_LALT/LGUI；Bspc/Space→←/→；Enter/Tab 透传；其余字母/符号 KC_NO |
| 2 | visual_layer | VISUAL | h/j/k/l/w/b/e/0→VIM_VIS_*；d/x/y/c/s/p→VIM_VIS_*；1-9→VIM_1..9；g→TO(10)；Shift→LM(7)；Esc→KC_ESC；其余 KC_NO |
| 3 | visual_line_layer | VISUAL_LINE | j/k/w/b/e→VIM_VIS_*；d/x/y/c/s/p；1-9 计数；g→TO(10)；v→TO(2)；h/l/0 KC_NO；Shift→LM(7) |
| 4 | mouse_layer | MOUSE | h/j/k/l→MS_LEFT/DOWN/UP/RGHT；↑/↓→MS_WHLU/WHLD；Space→MS_BTN1；Enter→MS_BTN2；其余 KC_NO |
| 5 | fn_layer | FN | 1..0→F1..F10、-=F11、==F12；←/→→音量、↑/↓→亮度；Space→电量；Q/W/E/R→BLE1/2/3/2.4G；L→Sleep、T→USB；Caps→VIM_TOGGLE；其余（含修饰键）KC_NO |
| 6 | normal_shift_layer | NORMAL_SHIFT | d/c/y/s/w/b/e/j/g/p/i/a/o/x→VIM_*_UPPER；4→$、6→^、=→Down+Home；v→VIM_VLINE；z→TO(15)；./,→TO(14)；Esc→KC_TRNS；其余字母/数字/符号/Enter/Tab/Bspc/Space/方向键 KC_NO；F 区透传 |
| 7 | visual_shift_layer | VISUAL_SHIFT | d/c/y/g→VIM_D_UPPER/C_UPPER/VIS_VIS_Y/VIS_VIS_G（X-0114）；4→VIM_VIS_DOL；6→VIM_VIS_CARET；v→VIM_VLINE；Esc→KC_TRNS；其余 KC_NO |
| 8 | normal_ctrl_layer | NORMAL_CTRL | f→VIM_CTRL_F、b→VIM_CTRL_B；其余 94 格显式复制 BASE 值（不能 KC_TRNS） |
| 9 | caps_hold_layer | CAPS_HOLD | 全部显式复制 BASE 值（字母/数字留下，供 Caps+键 = Ctrl+键） |
| 10 | g_layer | G | g→VIM_GG；非修饰键格→VIM_PASSTHRU；Shift/Ctrl/Alt/GUI 八个修饰位置→KC_NO |
| 11 | delete_op_layer | D_OP | d/w/b/e/j/k/l/0→VIM_OP_D*；4→VIM_OP_DDOL（无 Shift 运行时吞）；g→VIM_OP_DG_OR_GG；方向键→对应 D 目标；1-9（除 4）→KC_NO；其余非目标→VIM_PASSTHRU；修饰键 KC_NO |
| 12 | change_op_layer | C_OP | 同构 C 系列；4→VIM_OP_CDOL；g→VIM_OP_CG_OR_GG |
| 13 | yank_op_layer | Y_OP | 同构 Y 系列；4→VIM_OP_YDOL；g→VIM_OP_YG_OR_GG |
| 14 | indent_layer | INDENT | .→VIM_OP_GT、,→VIM_OP_LT、w/b/e/j/k→VIM_OP_GT_*；0-9→KC_NO；其余非目标→VIM_PASSTHRU；修饰键 KC_NO |
| 15 | z_layer | Z_OP | z→VIM_OP_ZZ；0-9→KC_NO；其余非目标→VIM_PASSTHRU；修饰键 KC_NO |

## 2. 执行表（glue）

`N` = 当前 count（默认 1）。所有发键先 `clear_mods()`，用 `add_mods/add_key + send_keyboard_report`
构造精确帧；连续扩选用「set_mods(Shift) → 逐键 add_key/send + del_key/send」保持 Shift，
结束时清 mods，再发 Ctrl+X/C 和弦。

| 键码 | 发出的序列 |
|---|---|
| VIM_I / A / O | I：零帧进 Insert；A：→；O：End, Shift+Enter（后进 Insert） |
| VIM_I/A/O_UPPER | Home / End / Home,Shift+Enter,Up（后进 Insert） |
| VIM_P | 字符级：→, Ctrl+V；行级：End,→,Shift+Enter,Ctrl+V（无末尾 Esc） |
| VIM_P_UPPER | Ctrl+V |
| VIM_U | Ctrl+Z ×N |
| VIM_S | Shift+→ ×N, Ctrl+X → Insert（字符级寄存器） |
| VIM_X / X_UPPER | Delete ×N / Backspace ×N |
| VIM_W / B / E | Ctrl+→ / Ctrl+← / Ctrl+→ ×N |
| VIM_DOLLAR / CARET | End / Home（各一次，不吃 count） |
| VIM_DOWN_HOME | Down, Home |
| VIM_D_UPPER | 字符选：Shift+End,Ctrl+X；行选：Home,Shift+End,Shift+→,Ctrl+X；Normal+count>1：Home,Shift+Down×(N−1),Shift+End,Shift+→,Ctrl+X |
| VIM_C_UPPER | 字符选：Shift+End,Ctrl+X→Insert；行选：Home,Shift+End,Shift+→,Ctrl+X,Shift+Enter,←→Insert；Normal+count>1：Home,Shift+Down×(N−1),Shift+End,Ctrl+X→Insert（无 Shift+→） |
| VIM_Y_UPPER | Home,Home,Shift+Down×N,Ctrl+C,Esc,Up |
| VIM_S_UPPER | Home,Home,Shift+End,Shift+→,Ctrl+X,Shift+Enter,←→Insert |
| VIM_J_UPPER | End,Space,Delete,← |
| VIM_G_UPPER | 只服务 NORMAL_SHIFT：Ctrl+End |
| VIM_VIS_G | Ctrl+Shift+End，然后回当前可视模式（VISUAL / VISUAL_LINE） |
| VIM_GG / GG_VIS / GG_VLINE | Ctrl+Home / Ctrl+Shift+Home / Ctrl+Shift+Home |
| VIM_OP_ZZ | Ctrl+S |
| VIM_OP_DD / CC / YY | DD：Home,Home,Shift+Down×(N−1),Shift+End,Shift+→,Ctrl+X；CC：DD 序列 + Shift+Enter,←→Insert；YY：Home,Home,Shift+Down×N,Ctrl+C,Esc,Up |
| VIM_OP_D* | DW/DB/DE：Ctrl+Shift+方向×N,Ctrl+X；DJ/DK：Home,Shift+↓/↑×N,Ctrl+X；DL：Shift+→×N,Ctrl+X；D0：Shift+Home,Ctrl+X；D$：Shift+End,Ctrl+X；DG：Ctrl+Shift+End,Ctrl+X；DGG：Ctrl+Shift+Home,Ctrl+X |
| VIM_OP_C* | 同上选范围，Ctrl+X 后进 Insert（CC 另加 Shift+Enter,←） |
| VIM_OP_Y* | 同上选范围，Ctrl+C,Esc；YY 另加末尾 Up |
| VIM_OP_GT / LT | Tab ×N / Shift+Tab ×N |
| VIM_OP_GT_W/B/E/J/K | 先按 motion 选范围，再逐行 Tab（未被行为用例覆盖的近似） |
| VIM_V | Shift+→ 预选，再 TO(VISUAL) |
| VIM_VLINE | Home,Shift+End，再 TO(VISUAL_LINE)；在 VISUAL_LINE 内则零帧切回 VISUAL |
| VIM_VIS_H/J/K/L | Shift+←/↓/↑/→ ×N |
| VIM_VIS_W/B/E | Ctrl+Shift+→/←/→ ×N（行选为 Shift+↓/↑ ×N） |
| VIM_VIS_0 / CARET / DOL | Shift+Home / Shift+Home / Shift+End（各一次；行选下 ^/$ 零帧） |
| VIM_VIS_G / GG | Ctrl+Shift+End / Ctrl+Shift+Home |
| VIM_VIS_D / X | 字符选 Ctrl+X；行选（DOWN 态）先 Shift+→ 再 Ctrl+X；回 NORMAL |
| VIM_VIS_Y | 字符选 Ctrl+C,Esc；行选先 Shift+→（纳入换行）再 Ctrl+C,Esc（X-0099）；回 NORMAL，置行级寄存器 |
| VIM_VIS_C / S | 字符选 Ctrl+X→Insert；行选 Shift+→?,Ctrl+X,Shift+Enter,←→Insert |
| VIM_VIS_P | Ctrl+V,Esc，回 NORMAL |
| VIM_CTRL_F / B | 清修饰后 PageDown / PageUp（发完按 §4.1 恢复状态，不新增帧） |
| VIM_1..9 | 只记 count，零帧 |

## 3. Esc 状态机

按下（`pos == POS_ESC` 且 vim 开、Fn 未激活）时吞键，记录：

- `esc_t`：32 位按下时间
- `esc_mode`：按下瞬间的模式快照（Insert/Normal/Visual/Visual-Line/G/操作符/鼠标）
- `esc_shift`：按下瞬间的左/右 Shift 影子快照（release 只读快照，S30/S31）

松开时按快照决定（全部在 release 完成，无周期钩子）：

```
Insert：Shift+Esc → 左 Shift 发 Shift+~（LSFT+GRV 和弦），右 Shift 发 `；
       否则若 3s 宽限窗口内且按下→松开 <200ms → 发真 Esc、重置窗口；
       否则 → Normal、零帧、关窗（含宽限内 ≥200ms：C-01）
Normal：发真 Esc、进 Insert、开 3s 窗口（按住 3s 也一样，S04）
Visual / Visual-Line：退选区回 Normal、恰好 1 个 Esc
G：先回来源层，再按来源模式的 Esc 规则（Normal→Insert 开窗；Visual→退选区）
操作符 D/C/Y、Z、INDENT：回 Normal、Esc 原样发出（不套用 Normal 空闲规则）
鼠标：回进入前模式，再按该模式 Esc 规则
press 与 release 之间 vim 被关闭：丢弃判定、release 仍吞（S33）
```

Fn 激活时 Esc 完全交给键盘（本实现 Fn 层 Esc = KC_NO，零帧），不进上述判定。

## 4. 修饰影子

`shadow_mods`（MOD_BIT_*）在 `process_record_user` 入口按 `record->event.key.col` 识别
物理修饰位置后立刻置位/清位，与 QMK 是否真的注册了 mod 无关（被吞的修饰也记）。

用途：

- Insert 下 Shift+Esc 的左右 Shift 快照（右 Shift 已被吞）
- NORMAL 下 Alt/GUI 透传：按住 Alt/GUI 时普通键发 BASE 值并保留 Alt/GUI；
  h/j/k/l 例外仍作方向键（R01-R08/R21）
- 操作符层 4 位 / g 位：有 Shift → d$/dG，无 Shift → 吞 / 等第二个 g
- 鼠标模式 Shift+J/K → 滚轮（Shift press 被吞但记影子，R11-R13）
- 右 Shift 懒发送：vim 开时右 Shift 永不发宿主；Insert+字母临时 `add_mods(LSFT)`，
  该字母 release 时先 `del_mods(LSFT)` 再交给 QMK，从而末帧是 {0,0}（RS02/RS15）

## 5. 计数

- 单数字 1-9：后按覆盖（不累积、不乘积），`count=0` 表示无。
- 数字来源：NORMAL/VISUAL/VISUAL_LINE 层的 VIM_1..9；Insert 里数字是普通文字。
- 保留：进入 D/C/Y_OP、INDENT、Z_OP 时不清（3dd/3dw/3>>/3ZZ 依赖）。
- 丢弃：G/gg、v/V、ZZ，以及所有普通命令执行后清零。
- `0/^/$`、G/gg 不按 count 展开（K16）；普通移动/词移动/x/X/u/s/D/C/Y/操作符/缩进按 count 展开。
- Visual 内数字只记 count，不产生 pending；Esc 丢弃未消费计数。
- 计数插入：i/a/I/A/o/O 带 count 时先录制入口后的字符键（上限 64 个，第 65 个放弃重放），
  Esc 退出时先按原顺序重放 N−1 遍（o/O 每遍重发入口），再补 D26 的 Left。

## 6. 消费栈与「重新识别」

- 消费栈 `consume_pos[8]` 只存物理位置（不存解析后键码），LIFO；按下被吞则压入，
  松开到来按位置查找、命中即出栈并消费；深度 8，满时不压入（宁可多放行一个松开，B06）。
- 专用状态不占栈：Esc、Caps、右 Alt、右 Shift 由各自状态机在 release 分支消费。
- 回退重识别（VIM_PASSTHRU、G 层非 g、操作符非目标、鼠标退出）：
  先切回原层，再用 `record->event.key.col` 在该层重新解析键码，并「手动 dispatch」按下动作；
  同时把解析结果存进 `replay_kc[pos]`，release 时用同一键码做逆动作
  （base 键 register/unregister、LM 键 layer_on/off + 修饰、TO 只切层、VIM 只执行按下）。
  因此鼠标里按 q（Insert 来源）会真的打出 q，按 Ctrl 会回到 NORMAL 并重新按下 Ctrl。

## 7. README/裁决层未写清、实现时做了选择的地方（清单）

1. **VISUAL_SHIFT 的 g 键码**（第 2 轮已按修正后的测试对齐）：该格改为 `VIM_VIS_G`，
   行为为 Ctrl+Shift+End 后回当前可视模式；`VIM_G_UPPER` 只保留给 NORMAL_SHIFT（Ctrl+End）。
2. **VISUAL_LINE 里按 V**：键表测试要求该格 `TO(visual_layer)`，而 VISUAL_SHIFT 的 v 格是 `VIM_VLINE`；
   实现 `VIM_VLINE` 运行时看模式：在 VISUAL_LINE 内零帧切回 VISUAL，否则发 Home,Shift+End 进 VISUAL_LINE。
3. **行选动作的 Shift+→ 何时补**：README 只说「DOWN 态补一次」，没定义状态怎么维护。
   实现：D/X 仍按 DOWN 态（V 进入/向下移动 j/w/e/l 置位，k/b/h 清位；直接 layer_move 初始为 UP，X-0120）；
   但行选 y 按 X-0099/修正后的 E80 **总是**先补 Shift+→ 再 Ctrl+C,Esc（y 要含换行，与方向无关）。
4. **3D 与 3C 的序列差异**：X-0074/X-0095 只写了一个 Home，但 3D 还带 Shift+→、3C 不带。
   实现按测试：3D = Home,Shift+Down×(N−1),Shift+End,Shift+→,Ctrl+X；3C 同上但去掉 Shift+→ 再进 Insert。
5. **VIM_D_UPPER/VIM_C_UPPER 的第三种分支**：§4.5b 只列「字符选/行选」，但 C31/C32 出现「Normal + count」分支。
   实现：Normal 且 count>1 按行选展开（一个 Home）；否则按字符选。
6. **操作符 4 位键表与影子规则冲突**：键表测试要求 D/C/Y_OP 的 POS_4 = `*_DDOL/CDOL/YDOL`，
   而 7.2 要求「无 Shift 吞掉、有 Shift 才执行」。实现：键表固定给键码，运行时查影子决定吞/执行。
7. **操作符层 g 后非 g**：§2.0.1 说「回原模式重新识别」，未说目标是哪层。实现统一回 NORMAL 重识别（E75/O34），d g d 会重新进 D_OP（E76）。
8. **命令后恢复物理修饰**：§4.1 要求「发完恢复」。实现：emit_tap / emit_chord / hold 组在入口保存
   `get_mods()`，发完用 `set_mods(saved)` 恢复（只改状态、不发报告）。这样不新增帧，
   后续物理松开产生的 {0,0} 与命令末帧去重，因此 C14/E39/S16 等帧序保持不变。
9. **右 Shift 懒补左 Shift 的撤销时机**：README 只说「松开右 Shift 撤下」，RS02 要求字母 release 后末帧即 {0,0}。
   实现：被懒补的那个字母 release 时先撤 LSFT 再交给 QMK。
10. **行级 p 的序列**：C-04 写了末尾无 Esc，但早期条目/表述里出现过 Esc；按 D-10/E-01 实现为 End,→,Shift+Enter,Ctrl+V。
11. **dd 与 V d 的 Home 次数**：X-0054/10.4 修正后 dd 发两个 Home，V d 只补 Shift+→（V 进入时已发 Home）。
12. **3Y 的 Shift+Down 次数**：§4.5b 写 ×1，X-0075 修正为 ×N；按 ×N（C33）。
13. **G 层 Esc**：§1.1 说前缀层 Esc「回原模式、原样发」，D-07（改）要求回原模式后再按该模式 Esc 规则。
    按 D-07：Normal→真 Esc+进 Insert+开窗（S21），Visual→退选区+1 Esc。
14. **Insert 退出的 D26 对 c/s/cc/S/可视 c 的空插入**：README 只规定了 i/a/o/O 与 cc/S 特例。
    实现：kind=c 的空插入不补 Left（cc/S 自带 Shift+Enter,←），非空插入仍补 1 个 Left。
15. **64 键口径**：按「字符键」计数（含退格/回车/Tab，不含入口与数字）；第 65 个起只插一遍但仍补 Left（I02/I03）。
16. **INDENT 的方向**：README 说进入时「记住方向」，但 D-04 要求层内按 `<` 也反缩进。
    实现：每次目标键码自己决定方向（VIM_OP_GT / LT），不依赖进入方向。
17. **`-` 与 `/`（Normal）**：README 要求 `-`→Up+Home、`/`→Ctrl+F，但头文件没有对应 VIM 键码。
    实现用内部键码 `0x7F00/0x7F01`（不发给宿主）。
18. **鼠标退出后「重新识别该键码」**：R20 要求从 Insert 进鼠标后按 q 能打出 q，说明必须按物理位置在来源层重解析，
    而不是重新处理鼠标层解析出的键码（那会是 KC_NO）。实现按位置重解析。
19. **Fn 的硬件动作**：Fn+Esc 3s EEPROM reset、bootloader 组合、Fn+T 有线、Fn+Q/W/E/R 厂商动作在夹具里没有观察接口。
    实现只保留键码与「Fn 层未定义键吞掉」，不产生任何宿主帧；X-0049 只要求无副作用。
20. **INDENT 的 GT_W/B/E/J/K**：README 只说「先选到 motion 范围，再每行发一次 Tab」，没有给出可断言的固定键序。
    实现为选范围后发 count 次 Tab；这组键没有被 352 条行为用例覆盖。
21. **开机状态**：C-02 要求「vim 关闭、层 BASE」，但 `test_init` 先设层再调 `keyboard_post_init_user`。
    实现：构造函数先建静态键表（过滤单测可用），`keyboard_post_init_user` 再重建并复位全部 vim 状态、`layer_move(BASE)`。

---

# 2026-12-02 优化改动（对应 /tmp/impl-final/impl.c）

> 本节是当前交付的权威说明。原 notes 中的行为描述仍有效；与本节冲突的条目以本节为准。

## A. keymaps：编译期常量 + 层号单一来源

### A.1 存储方式

- 原实现：`uint16_t keymaps[16][1][96];` 零初始化（`.bss`），
  `keymaps_build()` 在 `__attribute__((constructor))` 和
  `keyboard_post_init_user()` 里各建一次表。
- 现实现：`const uint16_t keymaps[16][MATRIX_ROWS][MATRIX_COLS] = {...};`
  编译期常量，链接后位于 `.rodata`；删除 `base_map[]`、`keymaps_build()`、
  构造函数和 `keyboard_post_init_user()` 里的重建调用。
- 必须是**外部链接 const**（不能 `static`）：`stub/qmk.h` 通过外部符号
  `keymaps` 解析按键，`static` 会让 `stub/qmk.c` 的 weak 空表生效
  （实测 0/360）。见 `impl.c` 表头注释。

### A.2 表的生成

- `tools/dump_keymaps.c` 链接原 impl.c，调用原 `keymaps_build()`，按层 dump。
- 普通键输出数值；层键输出 `TO/MO/LM(VIM_LAYER_*)` 表达式。
- 生成结果在 `tools/keymaps.inc`；当前 `impl.c` 的表体与生成工具输出逐字节一致。
- 生成工具内部用**原 impl-a** 的层号（fn=5、z=15）读表，输出的是符号名；
  最终 `impl.c` 的枚举值可以不同（当前 fn=15、z=5），见 A.3。

### A.3 层号不再写死（review 第 3 项）

- 新增配置枚举 `VIM_LAYER_*`，为 16 层编号的唯一来源；`vim_cfg` 所有字段都从它初始化。
- 表的每行用 designator：`[VIM_LAYER_BASE] = {...}`、`[VIM_LAYER_NORMAL] = {...}` …
  改枚举值时行自动落到新下标，不再依赖“第 N 行 = 第 N 层”。
- **当前配置把 FN 放在 15、Z 放在 5**：QMK 从高到低解析层，Fn 必须高于
  `NORMAL_SHIFT(6)` / `VISUAL_SHIFT(7)`，否则 Shift 修饰层会把 Fn 层挡住。
  这是修 Fn 可用性的关键，不是随意改号。
- C 限制：静态初始化器不能引用 `const struct vim_cfg` 的成员（不是 ICE），
  所以用同一组枚举给 `vim_cfg` 和 `keymaps` 供数；运行时逻辑仍一律走 `vim_cfg.*`。
- 验证：只把枚举改成 `FN=15 / Z=5`（表行不动），`make -B test` 仍 **360/360**；
  当前交付就是这个配置。

### A.4 本次键表内容变化

- 新增 5 个 Fn 格：`[VISUAL][POS_FN]`、`[VISUAL_LINE][POS_FN]`、
  `[FN][POS_FN]`、`[NORMAL_SHIFT][POS_FN]`、`[VISUAL_SHIFT][POS_FN]`
  → `MO(VIM_LAYER_FN)`。
- 因为 FN/Z 重新编号，表中所有 TO/MO/LM 的数值随枚举变化（语义内容不变）。
- 表 1536 项、3072 字节；md5 `87ae6f2e1b6684c98c1cfbd97d9913a1`，
  sha256 `05528a82e72338b72d5454c4b4809155b15a1a9617d86bc70d543e14fea3a7cc`。

## B. Fn 层可用性（review 第 1 项）

- 根因：QMK 按层号从高到低解析。NORMAL_SHIFT=6 / VISUAL_SHIFT=7 高于原 fn=5，
  且这些修饰层的未定义格是 `KC_NO`，会直接挡住 Fn 层的 F1–F12 等键；
  `mode == M_FN` 时原实现直接 `return true`，QMK 拿到的仍是高层的 `KC_NO`。
- 修法（纯表/配置，不改 Fn 执行逻辑）：
  1. `fn_layer` 放到最高层 15（`z_layer` 用 5）；
  2. VISUAL / VISUAL_LINE（TO 独占层）、NORMAL_SHIFT / VISUAL_SHIFT（修饰层）
     的 Fn 位显式写 `MO(VIM_LAYER_FN)`；
  3. FN 层自己的 Fn 位也写 `MO(VIM_LAYER_FN)`——真机释放事件仍在 Fn 层解析，
     不放行会“层永不关闭”。
- `process_record_user` 恢复 `if (mode == M_FN) return true;`：
  Fn 层按键全部由键盘原生处理（厂商 BLE/电量/休眠等 keycode 不会被 vim 吞掉）。
- 验证（`tools/probe_fn_layers.c`）：
  - VISUAL：Fn+1 → `KC_F1`，layer_state = 0x8004（bit15 + bit2）；
  - VISUAL_LINE：Fn+1 → `KC_F1`（0x8008）；
  - NORMAL_SHIFT：Fn+1 → `LSFT:KC_F1`（0x8042；物理 Shift 仍在，属原生修饰行为）；
  - VISUAL_SHIFT：Fn+1 → `LSFT:KC_F1`（0x8084）；
  - 释放 Fn 后正确回落到原模式，无粘层。

## C. count 生命周期（review 第 2 项）

按 README §2.0.1 审计并修正：

**保留（不清零）**

- 进 D_OP / C_OP / Y_OP / INDENT / Z_OP：`IS_LAYER_KEY` 分支只对“模式层 TO”清 count，
  对操作符/缩进/Z 的 TO 保留；3dd / 3dw / 3>> / 3ZZ 仍由 `take_count()` 消费。
- G 层：进入时保留；`gg` / `G` 执行时才清（K16）。
- Fn、物理修饰、透传键按 §2.0.1 不清。

**清零（补上的缺口）**

- 切到鼠标层：`mouse_enter_from()` 清 count（直接 `TO(mouse_layer)` 也由
  对模式层 TO 的检查覆盖）。
- `Ctrl+F` / `Ctrl+B` 是命令：执行后清 count（原实现漏清）。
- G 层“非 g 键”回退原模式、操作符层 g 后非 g 回退、操作符/缩进/Z 的非目标键
  回退 Normal：回退前清 count（原实现漏清）。
- NORMAL 兜底不再对 F5/Enter/Tab/Alt 等透传键清 count
  （原实现 `count = 0`，与 §2.0.1 的“只有命令执行/Esc/切层/vim 关闭清”冲突）。

**探针（`tools/probe_count.c`）**

- `3` + F5 + `j`：F5 透传，随后 j 发 `KC_DOWN ×3`（透传键保留 count）。
- `3` + Ctrl+F + `j`：PageDown 后 j 只发 1 次（命令清 count）。
- `3` + RAlt 短按进鼠标 + RAlt 短按回 Normal + `j`：j 只发 1 次（进鼠标清 count）。
- `3` + g + q（G 层回退）+ `j`：j 只发 1 次（回退切层清 count）。
- 3dd / 3>> / 3ZZ 等“进操作符/缩进/Z 保留 count”由现有 360 用例覆盖。

## D. is_char_key 口径（review 第 4 项）

- 现口径：`KC_NO/KC_TRNS`、修饰键、层键、以及 **≥ 0x7C00** 的鼠标/媒体/厂商自定义码
  都不算字符键；其余键盘 HID 键算（含 F 区、方向键、退格/回车/Tab）。
- 修正点：原实现上界是 `0x7D00`，会把 `0x7Cxx` 的鼠标/媒体自定义码也当成字符键；
  现收紧到 `0x7C00`。
- 探针（`tools/probe_char_key.c`）：
  - Insert 中按 `KC_VOLD`（0x7C10）再 Esc：不算字符键，空插入**不补 Left**；
  - Insert 中按 F5 再 Esc：F5 是键盘 HID 键，算字符键，**补 Left**。
- 与 review-pick 的差异见 §F.2。

## E. 验证与数据

```
cd /tmp/testsuite-b && make -B test SUT=/tmp/impl-final/impl.c
behavior cases: 360  pass: 360  fail: 0  skip: 0
./test_host --harness
harness cases: 6  pass: 6  fail: 0  skip: 0
```

- 编译 `-std=c11 -O2 -Wall -Wextra`：0 warning / 0 error。
- `-O0` 与 ASan/UBSan：各 360/360。
- 测试套件本身未改；所有探针都在 `tools/`，不参与 `make test`。

### E.1 段归属与体积（`readelf -SW` / `size`，-O2）

| 项 | 原 impl-a | 当前 |
|---|---:|---:|
| `.text` | 17903 B | 12994 B |
| `.data` | 0 B | 0 B |
| `.init_array` | 8 B | 0 B（无 constructor） |
| `.bss` | 3833 B | **761 B** |
| `.rodata` | 880 B | 3760 B |
| `size` 汇总 text/data/bss | 19584 / 8 / 3833 | 17546 / 0 / 761 |

- **bss 减少 3833 − 761 = 3072**，正好等于 `16×1×96×2`（keymaps）。
- `.rodata` +2880 = +3072（keymaps）− 192（删掉 base_map）。
- `nm -S`：`keymaps` 为 `R`、大小 `0xc00`、位于 `.rodata` 偏移 0x2a0；不在 `.bss`。
- `.bss` 仍可写：`vim_on`、`count`、`shadow_mods`、`esc_*`、`rec_buf`、
  `lazy_shift_pos`、`replay_active`、`consume_pos`、`emit_saved_mods`、`emit_depth` 等。
- 无 `.init_array`；源码 `constructor` 0 次。

### E.2 键表一致性

- 表 1536 项、3072 字节；与 `tools/dump_keymaps.c` 重新生成的结果逐字节一致
  （表体相等，md5 `87ae6f2e1b6684c98c1cfbd97d9913a1`）。
- 分类内容：普通键数值 + 层键符号表达式；数组下标为 `[VIM_LAYER_*]`。

## F. final-pick 裁决与冲突状态

`/tmp/final-pick.md` 已对之前的两个口径给出结论，两者都不是实现与 README 的冲突：

### F.1 count

- final-pick S2 明确：透明键保留 count 正确；G/操作符回退必须清 count。
- 这与 §3.1 的旧流程文字（“非命令键清 count”）冲突，但裁决取 §2.0.1 的口径；
  本次实现（透明键保留、回退切层清）与 final-pick 一致，无需改用例。

### F.2 is_char_key

- final-pick S4 明确：README §3.3.6 的字符键 = 非修饰/非层键、键码 < 0x7C00，
  含 F 区/方向键；review-pick 的“只含字母/数字/符号/空格/退格/回车/Tab”被裁决否定。
- 本次实现（上界 0x7C00）与 final-pick 一致，无需改用例。

### F.3 结论

- 没有用例因与 README 冲突而需要修改；360/360 全绿。
- 唯一保留的文字冲突是 README §3.1 与 §2.0.1 对“透明键是否清 count”的表述，
  以 final-pick/§2.0.1 为准。

## G. final-pick 的 3 blocker + 2 非阻塞修复

验证探针：`/tmp/final-probe/probe.c`，复跑日志 `probe-final3-after.log`：
**46 PASS / 0 FAIL / fails=0**。下面只列本次改动。

### G.1 [Blocker] mouse 从 D_OP/G 退出后 VIM_PASSTHRU 未回退 NORMAL

- `redispatch_at()`：解析结果若是 `VIM_PASSTHRU`，改为 `vim_cfg.normal_layer` 再解析；
  若仍是 PASSTHRU 则落 `KC_NO` 兜底。解析完成后统一 `layer_move()`，
  并把 `replay_kc[pos]` 更新为**最终**键码，release 用同一个键码回放。
- `mouse_exit_redispatch()`：从操作符/G/缩进/Z 层退出鼠标时，Ctrl/Alt/GUI
  等修饰位置回 NORMAL 再重识别（这些表里修饰格是 KC_NO，不能只依赖 PASSTHRU 分支）；
  base/normal/visual 仍回进入前的层，避免破坏 Insert 里的 Ctrl。
- 探针：mouse 从 D_OP/G 按 Bspc → 按下 `{00:0050}`、松开 `{00:0050}+{00:00}`，
  Left 正确按住/释放；按 Fn → mode=15 layer=0x8002，松开回 mode=1/0x0002。
  原现象（Bspc 零帧、Fn 不进）消失。

### G.2 [Blocker] Normal 下 Alt/GUI + count + h/j/k/l 丢修饰

- 新增 `emit_tap_keep_mods_n()`：用当前物理修饰直接 `add_key/send/del_key/send`，
  不经过 `emit_begin/emit_end` 的清零路径。
- Normal 的箭头 count 分支从 `emit_tap_n()` 改为 `emit_tap_keep_mods_n()`。
- 探针 `3 Alt+h`：3 个 `{04:0050}` 按下帧 + `{04:}` 抬起 + 最终 `{00:}`，
  `count_chord(LALT, LEFT)=3`；无 Alt 的 3h/3j 帧序与原来一致（360 保持）。

### G.3 [Blocker] 操作符层 Ctrl/Alt/GUI 未回 NORMAL 重识别

- 在 `M_DOP/M_COP/M_YOP` 分支入口按 `phys_mod_bit(pos)` 检查：
  非 Shift 的 Ctrl/Alt/GUI 先 `count=0; op_g_wait=false`，再
  `redispatch_at(vim_cfg.normal_layer,pos)`；Shift 仍只记影子，不退出操作符。
- 探针：D_OP 按 Ctrl → mode=1、layer=0x0102、帧 `{01:}`，松开配对；
  D_OP 按 Alt → mode=1、mods=0x04、按下/松开配对。

### G.4 [非阻塞] 3i 只记录 SFT，Alt/GUI 重放丢失

- `record_char()` 的 `rec_buf[].mods` 从 `get_mods() & MOD_MASK_SFT`
  改为 `get_mods()` 全量。
- 探针 `3i + Alt+A + Esc`：重放 2 次 `{04:0004}`，再补 `{00:0050}`；
  `3i + Shift+A` 仍为 `{02:0004}×2`，原有 360 用例不回归。

### G.5 [非阻塞] dump_keymaps 依赖 /tmp/impl-a 绝对路径

- 新增 `tools/keymap_source.c`：只含原 impl-a 的 `vim_cfg`（原层号）、
  `base_map`、`keymaps`、`keymaps_build()` 的最小自包含快照。
- `tools/dump_keymaps.c` 改为 `#include "keymap_source.c"`，
  编译不再需要 `/tmp/impl-a`，也不再需要链接 `stub/qmk.c`：
  `cc -std=c11 -O2 -I/tmp/testsuite-b -o dump_keymaps dump_keymaps.c`。
- 重新生成 `keymaps.inc`，表体与 `impl.c` 当前表**逐字节一致**。
- `dump_table_ref.c` 也改为 include 快照；tools 里不再有 `/tmp/impl-a` 依赖。

### G.6 final-pick 后指标

- `.text` 12994 B、`.rodata` 3760 B、`.bss` **761 B**、`.data` 0 B；
  `size` = 17546 / 0 / 761；keymaps 仍为 `.rodata` 中 `R`、0xc00、偏移 0x2a0。
- 表 md5/sha256 未变：`87ae6f2e1b6684c98c1cfbd97d9913a1` /
  `05528a82e72338b72d5454c4b4809155b15a1a9617d86bc70d543e14fea3a7cc`。
- 编译 0 警告；ASan/UBSan 360/360；probe 46 PASS/0 FAIL。
