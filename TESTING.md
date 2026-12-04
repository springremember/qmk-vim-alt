# qmk-vim-alt 测试要点

> 本文件是**测试要点**，不是完整用例清单。用例由实现方按要点展开。
> 规格权威是 `README.md`；两者冲突时以 README 为准。

## 0. 总则

### 0.1 测试类型

| 类型 | 测什么 | 判定 |
|---|---|---|
| 静态 | 层表、键位、层写法、构建配置 | 逐项与 README 一致 |
| 主机 | 按键序列、修饰、帧、count、回层 | 逐帧断言，0 FAIL |
| 编译 | 层数、层状态宽度、符号、产物 | 编译通过、断言通过 |
| 真机 | 无线、原厂 Fn、灯光、宿主兼容性 | 清单全过；未测项标「未验证」 |

### 0.2 判定规则

- 功能套件：**0 FAIL**。
- 矩阵测试：对基线**无 NEW-FAIL**（唯一例外）。
- 测试必须能失败：关键断言要做变异验证（故意破坏实现 → 测试变红）。
- 红灯必须真实：红灯来自「功能不存在」，不能靠写错测试制造。
- 禁止把 `/tmp` 当测试工作目录；产物与日志放持久目录。

### 0.3 记号

- `↓↑` = 按下再抬起；`×N` = 重复 N 次。
- 帧 = 一次 HID 报告；断言同时检查键码、修饰、帧数。
- 「零帧」= 不产生任何报告。

## 1. 层与构建

### 1.1 层表（README 1.2）

- [ ] 0-7：原厂 / VIA；8：NORMAL；9/10/11：D/C/Y 操作符；12：VISUAL；13：VLINE；14：MOUSE；15：FUNCTION。
- [ ] 模式层之间用 `TO()`，切层后只有目标层位。
- [ ] 层序：15 > 14 > 8-13 > 原厂 Fn > BASE。
- [ ] 层 15 是按住叠加，不是 `TO()`；松开即退出。

### 1.2 构建配置（README 1.2.3）

- [ ] `VIA_ENABLE = yes`、`LAYER_STATE_32BIT = yes`、`DYNAMIC_KEYMAP_LAYER_COUNT = 8`。
- [ ] VIA 只寻址 0-7；8-15 静态。
- [ ] 层状态宽度 ≥ 16 位（8 层方案实际用 0-15）。

### 1.3 层写法（README 1.4.4）

- [ ] 模式层（8/12/13/14）Fn 位 = `VIM_FN`，不是 `KC_NO`/`KC_TRNS`。
- [ ] Esc 位：8-13 = `VIM_ESC`；14 按鼠标退出规则；15 = `KC_NO`。
- [ ] 模式层修饰键位（Shift/Ctrl/Alt/GUI/Caps）= `KC_TRNS`，透传到 BASE。
- [ ] 操作符层（9/10/11）非目标格 = 透传标记码，不是 `KC_NO`。
- [ ] 层 15 除功能键外全部显式 `KC_NO`，不能有 `KC_TRNS`。

### 1.4 QMK 行为前提

- [ ] 按下时查层并缓存，抬起用按下时的缓存解析（切层后松开不重复执行命令）。
- [ ] 不能开启 `STRICT_LAYER_RELEASE`，不能用 `process_record_nocache`。
- [ ] 返回「已消费」时短路 `process_action`，按键不发给宿主。
- [ ] `TO()` 重写层位图，切层后只有目标层位；层状态宽度 32 位。

### 1.5 不提供的功能（负向测试）

- [ ] 文本对象、搜索键、宏/寄存器、命令行 `:`、替换模式 `R`、段落/句子移动、屏幕行、大小写切换 `~`、`H/M/L`、`zz/zt/zb`：不产生 Vim 动作。
- [ ] 点重复 `.`、`ZZ` 保存：无 Shift 吞掉；Shift 时只走 `>>`/`<<`，不做点重复/保存。
- [ ] 操作符后计数（`d3w`/`c2w`/`y2w`）：不生效，数字变成新 count。
- [ ] 多位计数（`12dd`）：只按单数字处理，不累积。
- [ ] `>motion`（`>j`/`>$`/`>G`）：不执行缩进。

## 2. 模式与 Esc（README 2.1）

### 2.1 模式与开关

- [ ] 默认 Insert；开机不按任何键即可打字。
- [ ] `右 Alt+V` 开启 → NORMAL；关闭 → BASE；Vim 关闭后键盘行为回到原厂。
- [ ] Caps：Mac BASE(0) 与 Win BASE(2) 都映射左 Ctrl；原厂 Fn 层 Caps 保持原厂。
- [ ] Caps 与字母组合 = Ctrl+字母；Caps+f/b 走 Vim 翻页。
- [ ] Visual / VLINE 下模式层优先：Caps+C 是「修改选区」，不是 Ctrl+C。

### 2.2 Esc 判定（逐行验证）

- [ ] Insert（宽限外）：任意时长 → Normal，宿主零帧。
- [ ] Insert（宽限内，<200ms）→ 真 Esc，留 Insert，重置窗口。
- [ ] Insert（宽限内，≥200ms）→ Normal，零帧，清窗口。
- [ ] Normal 空闲：→ 真 Esc，进 Insert，开 3s 窗口。
- [ ] Visual / VLINE：→ 退选区回 Normal，恰好 1 个 Esc。
- [ ] Insert/Normal + Ctrl/Alt/GUI：保留修饰发 1 个 Esc，模式不变。
- [ ] 操作符层：退出命令回 NORMAL，只发 1 个 Esc，不进 Insert。
- [ ] Ctrl/Alt/GUI 下 Esc：宿主收到带修饰的 Esc。
- [ ] Shift+Esc（Insert）：左 Shift → `~`；右 Shift → `` ` ``（右 Shift 不残留）。
- [ ] Fn 按住时 Esc：零帧，不进入 Esc 判定。
- [ ] press/release 成对吞，无孤儿 release；中间 Vim 被关闭则丢弃判定。

### 2.3 灯光（README 2.1.5）

- [ ] 8 色：Insert 绿、宽限橙、Normal 蓝、count 黄、Visual 紫、VLINE 洋红、鼠标青、关闭红。
- [ ] 橙只由「Normal 空闲 Esc 回 Insert」触发；其它路径不亮橙。
- [ ] count 黄不覆盖 Visual / VLINE。
- [ ] 计时用 32 位，65.5s 后不复活过期窗口。

## 3. Normal（README 2.2）

### 3.1 键位

- [ ] `h/j/k/l` → 方向键；按住连发。
- [ ] `w/b/e` → `Ctrl+→` / `Ctrl+←` / `Ctrl+→`。
- [ ] `0` → `Home,Home`（列 0）。
- [ ] `i/a/o` 进 Insert；`p` 粘贴；`u` 撤销（`Ctrl+Z` ×N）；`s` 改字符；`x` 删字符（×N）。
- [ ] `d/c/y` → 层 9/10/11；`1-9` 记 count（零帧）；`g` 置前缀。
- [ ] `Backspace` → `←`；`Space` → `→`；`-` → `↑,Home`；`Shift+=` → `↓,Home`。
- [ ] `/` → 清修饰后 `Ctrl+F`（宿主查找，不是 PageDown）。
- [ ] `Enter/Tab` 透传；F 区/媒体键/功能键透传。
- [ ] 其它字母/符号吞掉，宿主零帧。
- [ ] 修饰键位透传：Shift/Ctrl/Alt/GUI/Caps 不吞。

### 3.2 Shift 组合（get_mods 判）

- [ ] `d/c/y` → `D/C/Y`（`D=d$`、`C=c$`、`Y=yy`）。
- [ ] `w/b/e` → `W/B/E`；`j` → `J`；`s` → `S`（≡cc）；`v` → `V`；`g` → `G`；`p` → `P`；`i/a/o` → `I/A/O`；`x` → `X`。
- [ ] `Shift+4` → `$`；`Shift+6` → `^`；`Shift+=` → 下一行行首。
- [ ] `Shift+.` → `>>`；`Shift+,` → `<<`。
- [ ] `>>`/`<<` 固定缩进当前 1 行，忽略 count（`3>>` 只 1 次）；执行后仍在 NORMAL；不支持 `>motion`。
- [ ] Shift 白名单外字母/符号吞掉，不漏 `!@#`。
- [ ] 发键前清 Shift：`D` 不能发成 `Ctrl+Shift+X`。
- [ ] 左右 Shift 行为完全一致，都没有 F 区拦截。

### 3.3 Ctrl 组合

- [ ] `Ctrl+f/b` → 清 Ctrl 后 `PageDown/PageUp`。
- [ ] `Ctrl+数字` → 宿主 chord（如 `Ctrl+1`），不记 count。
- [ ] `Ctrl+其它` → 按 BASE 值透传。
- [ ] `Ctrl+Esc` → 保留 Ctrl 的 Esc。
- [ ] 有方向键键盘：`Ctrl+h/j/k/l` 透传 BASE；无方向键键盘：作 `Ctrl+方向`。

### 3.4 Alt / GUI

- [ ] 普通键按 BASE 值透传（影子判定）。
- [ ] 右 Alt 例外：拦截进层 15，不产生 RAlt/RGui。

### 3.5 g 前缀

- [ ] NORMAL `g` 后 `g`：`Ctrl+Home`（文档首）。
- [ ] Visual / VLINE `g` 后 `g`：`Ctrl+Shift+Home`（扩选到文档首）。
- [ ] `g` 后按非 `g` 键：回原模式并把该键当新命令重新识别；非 vim 键透传。
- [ ] 无超时；Esc 清前缀，只发 1 个 Esc，不进 Insert。
- [ ] `g` 前缀等待中切模式：前缀丢弃。

## 4. Visual / Visual-Line（README 2.3 / 2.4）

### 4.1 进入

- [ ] `v`：先 `Shift+→` 预选 1 字符，再切 VISUAL。
- [ ] `V`：Home（必要时两次）+ `Shift+End` 选中整行，再切 VLINE。
- [ ] Visual 内按 `V` 切行选；VLINE 内按 `v` 切字符选（宿主选区仍为整行，记录为近似）。

### 4.2 键位与动作

- [ ] Visual：`h/j/k/l` → `Shift+方向`（×count）；`w/e/b` → `Ctrl+Shift+→/←`；`0` → `Shift+Home`×2；`$` → `Shift+End`；`^` → `Shift+Home`；`G/gg` → 文档末/首扩选。
- [ ] Visual：`d/x` → `Ctrl+X` 回 Normal；`y` → `Ctrl+C`+Esc；`c/s` → `Ctrl+X` 进 Insert；`p` → `Ctrl+V`+Esc。
- [ ] Visual：`Shift+D/C` 只作用当前选区，不退化成行尾删除/修改。
- [ ] Visual：非法键吞掉，留在 Visual；数字是 count。
- [ ] VLINE：`h/l/0/^/$` 不发键；`w/e` → `Shift+↓`；`b` → `Shift+↑`；`j/k` → `Shift+↓/↑`。
- [ ] VLINE：`d/x` 删整行；`y` 复制整行+Esc；`c/s` 删整行、留空行、进 Insert；`p` 覆盖粘贴。
- [ ] 行选 `y` 得到 linewise 寄存器（含换行），`V y` 后 `p` 按行级粘贴。
- [ ] 可视 `p` 不更新宿主剪贴板。
- [ ] `y` 后补 Esc 取消宿主残留选区（否则下一个键会替换剪贴板内容）。
- [ ] 行选 DOWN 态先补 `Shift+→` 纳入换行；UP 态不补。
- [ ] 动作后回层正确：`d/x/y/p` → Normal；`c/s` → Insert（行选留空行）。
- [ ] 字符选 `y` 回位只在偏移模型可信且活动端在右端时补 `Left×(hi−lo)`。
- [ ] 文档末行无换行：`V d` 留空行、`V y` 少一个换行（记录为宿主边界）。

### 4.3 同 scan

- [ ] `Shift+v`、`Shift+方向`、`Shift+D/C` 与修饰同 scan 时，读 raw matrix 补判。

## 5. 操作符（README 2.5）

- [ ] `d/c/y` 进入 9/10/11；层里再按 `d/c/y` = 自叠。
- [ ] 目标键：`w/b/e/j/k/l/0/$/G/gg` 各自发键序列正确。
- [ ] `dd`：`Home,Home,Shift+Down×(N−1),Shift+End,Shift+→,Ctrl+X`，只一次删除；一次 `u` 可完整恢复。
- [ ] `dj`：含本行共 N+1 行；`dk`：`Up×N` 后再 `Shift+Down×(N+1)`（不能先 `Shift+↑`）。
- [ ] `yy`/`Nyy`：复制后补 Esc，按 count 复制 N 行；`D` 是 `d$` 不是整行。
- [ ] 物理 `4` 位：有 Shift → `$`；无 Shift → 吞掉。
- [ ] 物理 `g` 位：有 Shift → `G`；无 Shift → 等第二个 `g`。
- [ ] 计数在操作符之前生效（`3dd`、`3dw`）；`d3w` 不支持（数字变成新 count）。
- [ ] `cc/S` 留一个空行；`cw/C/s` 不留空行。
- [ ] `c` 系列执行后进 BASE（Insert）；`d/y` 回 NORMAL。
- [ ] 操作符层 Esc：只发 1 个 Esc，不进 Insert、不走 Normal 空闲判定。
- [ ] 非目标键：回 NORMAL 并重新识别，不丢键。

## 6. 计数与插入（README 2.6 / 2.7）

### 6.1 计数

- [ ] 单数字 1-9；后按覆盖，不累积、不乘积。
- [ ] `3j`/`3w`/`3dd`/`3yy`/`3cc`/`3x`/`3u`/`3C`/`3D`/`3Y` 正确展开。
- [ ] `G/gg/v/V` 丢 count。
- [ ] `Ctrl+数字`、`右 Alt+数字` 不记 count。

### 6.2 插入

- [ ] `i` 原地进 Insert；`a` 先 `→`；`I` 先 `Home`；`A` 先 `End`；`o` 先 `End,Shift+Enter`；`O` 先 `Home,Shift+Enter,Up`。
- [ ] `p/P` 字符级：`p` = `→,Ctrl+V`，`P` = `Ctrl+V`；行级：`p` = `End,→,Shift+Enter,Ctrl+V`，`P` = `Home,Ctrl+V`。
- [ ] 光标补偿：非空插入补 1 个 `Left`；`i/o/O` 空插入不补；`a/A` 空插入补 1 个。
- [ ] `3i/3a/3I/3A` 重复文本、不重发入口；`3o/3O` 每遍重发入口。
- [ ] 录制超 64 个字符键：只插一遍，但仍补左移。
- [ ] `p/P`：字符级粘光标后/前；行级粘下一行/当前行上方。
- [ ] `x/X` 不写剪贴板；行级/字符级寄存器类型判断正确。

## 7. 修饰与同 scan（README 2.10）

- [ ] 判定读物理影子，不读 `get_mods()` 做判定；`get_mods()` 只用于清/恢复。
- [ ] 影子在按键回调入口按解析后键码更新；Caps 按物理位置识别。
- [ ] 同 scan 四类：NORMAL Shift 重解析（dd、Shift+J/K）、鼠标 Shift+J/K、Ctrl/Alt/GUI 和弦、VISUAL/VLINE Shift。
- [ ] raw matrix 只补判；无矩阵几何的夹具退回顺序语义。
- [ ] 归一化：`KC_LEFT/KC_DOWN/KC_UP/KC_RGHT` 与 `h/j/k/l` 都归一化。
- [ ] 方向键保留 Ctrl/Alt/GUI、只清 Shift；`Ctrl+←` 不能被抹成 `←`。
- [ ] `x/X`、数字不参与归一化。

## 8. Alt 层（README 第三章）

### 8.1 入口与独占

- [ ] 按住右 Alt 位 → `layer_on(15)`，不产生 RAlt/RGui。
- [ ] 底排逻辑位置：Space 右侧非方向键按 Alt / Fn / (Menu) / Ctrl 顺序；右 Alt 位 = Win 档 RALT、Mac 档 RCMD。
- [ ] 双档键盘两档各一套 BASE/FN，不做 Win→Mac 映射；BASE/FN 按 `default_layer` 动态取。
- [ ] Caps 位两档 BASE 都是左 Ctrl；无 Win 档时哨兵不参与层比较。
- [ ] 松开 → `layer_off(15)`，回当前模式层。
- [ ] 层 15 最高，压住 MOUSE 与所有模式层。
- [ ] 层 15 其余键全部吞掉（零帧），不能落回模式层。
- [ ] 左 Alt 保持宿主原生行为。

### 8.2 键位

- [ ] `V` → VIM_TOGGLE：开 → NORMAL，关 → BASE。
- [ ] `V` 触发后层 15 被 `TO(8)` 清掉；右 Alt 仍按着时后续按键走目标模式，松开时 `layer_off(15)` 为空操作。
- [ ] `1-9/0` → F1..F10；`-` → F11；`=` → F12。
- [ ] `M` → 进鼠标：`layer_off(15)` + `TO(14)`，记录返回层。
- [ ] `←/→` → 音量 -/+；`↑/↓` → 亮度 +/-；`Space` → 电量；`Q/W/R/T` → 蓝牙 1/2/3 + 2.4G（按确认映射）。
- [ ] 右 Shift+数字仍是 Shift 符号，不发 F 区。

### 8.3 原厂 Fn

- [ ] 模式层 Fn 位 = `VIM_FN`：按下 `layer_move(BASE)+layer_on(原厂Fn)`，松开恢复。
- [ ] Fn 按住期间原厂 Fn 全部行为可用；不经过 Vim 执行层。
- [ ] Fn 临时切换不清 count / g 前缀；普通 `TO()` 才清。
- [ ] Fn 按住期间关闭 Vim：释放后回 BASE，不回模式层。
- [ ] 原厂 Fn 层 Caps 位、逐键行为不被改动。

## 9. 鼠标（README 第四章）

- [ ] 右 Alt+M 进出；松开右 Alt 回当前模式层。
- [ ] 可从 Insert/Normal/Visual/VLINE/`g`/操作符进入；进入时丢弃未完成命令，从 Visual/VLINE 进入时保存选区模型。
- [ ] `h/j/k/l` 与物理方向键 → 指针移动，不退出。
- [ ] 方向键按**物理位置**解析，press/release 用同一位置配对。
- [ ] `Shift+J/K` → 滚轮上/下（影子判定，同 scan 补判）。
- [ ] `Space` 按下即按住左键、松开释放；`Enter` 右键。
- [ ] Ctrl/Alt/GUI 按下 → 退出并重新识别该修饰键。
- [ ] 其它键 → 退出并重新识别该键码。
- [ ] 从 Visual/VLINE 进入时保存选区模型，退出恢复；Esc 退出不恢复。

## 10. 实现约束（README 第五章）

- [ ] 成对发键、无队列；命令只在 press 执行一次。
- [ ] 发键前清物理修饰；方向键保留 Ctrl/Alt/GUI。
- [ ] 单报告和弦：修饰 + 键是一份报告。
- [ ] 消费栈存物理位置；跨层松开仍能匹配；主表满不挤掉有效项。
- [ ] 透传重解析最多 2 层。
- [ ] 预算：单命令 ≤250 动作；录制 ≤64；选区跨度 ≤100。
- [ ] 多行选择：`6dd` = `Home×2 + Shift+Down×(n−1) + Shift+End + Shift+→ + Ctrl+X`，一次编辑。
- [ ] `dk` 不能用 `Shift+↑×N + Shift+↓×(N+1)`，必须 `Up×N` 后从行首向下选。
- [ ] 层 15 `KC_NO` 必须显式消费，不能走透传重解析。
- [ ] 零周期钩子：没有 `matrix_scan` 周期检查、没有 200ms 判定；鼠标 `Space` 按下即按住。
- [ ] 消费栈项可带释放动作（Fn 等特殊键出栈时执行 layer_off/恢复）。
- [ ] 切层状态：进操作符层保留 count；切模式/Esc/关闭 Vim 清 count 与 g 前缀。
- [ ] 配置项：层号两两不同；无 Win 档的哨兵（`0xFF`）不参与两两比较。
- [ ] 运行期状态：模式切换/关闭 Vim 时清 count、g 前缀、鼠标返回层等未完成状态。
- [ ] 可视选区模型：anchor/cursor/dir/off；动作前补齐选区；行选 DOWN 态补 `Shift+→`、UP 不补。

## 11. 真机清单

- [ ] 无线 UART 满载：`9dd` 约 60 份报告不卡顿。
- [ ] bootloader 组合键不被拦截。
- [ ] EEPROM 容量够动态键图；不足时按文档降层数。
- [ ] VIA 与 `LAYER_STATE_32BIT` 兼容。
- [ ] 原厂 Fn 全量键位（无线/媒体/电量/复位/侧灯/RGB）可用。
- [ ] 灯光落点符合承接报告；8 色可区分。
- [ ] 鼠标模式物理方向键不退出、不被当滚轮。
- [ ] Caps 在 Mac / Win 两档都是 Ctrl。
- [ ] 承接报告存在、与 keymap 同一次提交，首部标注 README commit + 行数。
- [ ] 未验证项逐条列出，不能默认为通过。

## 12. 关键回归

| # | 场景 | 期望 |
|---|---|---|
| 1 | 鼠标模式按物理方向键 | 指针移动，不退出 |
| 2 | Win 档按 Caps | 发 Ctrl，不是 Caps Lock |
| 3 | `dd` 时 Shift 与 d 同 scan | 仍然删行，不变成 `D` |
| 4 | 鼠标 `Shift+J/K` 同 scan | 滚轮，不是字符移动 |
| 5 | Visual `Shift+D/C` 同 scan | 只作用选区 |
| 6 | `3>>` | 只缩进 1 次（忽略 count） |
| 7 | `d3w` | 不删词；数字成为新 count |
| 8 | `VIM_COMMA` 带 count | 忽略 count |
| 9 | Fn 按住时关闭 Vim，随后松开 | 回 BASE，不回模式层 |
| 10 | `g` 后按非 `g` 键 | 回原模式并重新识别该键 |
| 11 | 右 Shift+数字 | 发 Shift 符号，不是 F 区 |
| 12 | 层 15 非功能键 | 零帧，不落回模式层 |
| 13 | `3i` 超过 64 字符 | 只插一遍，仍补左移 |
| 14 | 文档末行无换行 `dd` | 留一个空行（宿主边界，记录） |

## 13. 测试环境建议

- 静态：解析 keymap 源文件，逐层比对键位与写法。
- 主机：QMK stub + 帧模型，断言「键码 / 修饰 / 帧数」。
- 编译：真实 ARM 工具链，断言层数、层状态宽度、符号、产物哈希。
- 真机：按第 11 节清单逐项勾选；未测项必须标「未验证」，不能默认通过。

## 附录 A 覆盖矩阵

| README 节 | 测试节 |
|---|---|
| 1.1 项目定位 | —（说明性） |
| 1.2 层表 / 构建 | 1.1 / 1.2 / 1.4 |
| 1.4 通用规则 | 1.3 / 1.4 / 1.5 / 10 |
| 1.5 默认状态 | 2.1 |
| 1.6 不提供 | 1.5 |
| 2.1 模式 / Esc / 灯光 | 2.1 / 2.2 / 2.3 |
| 2.2 Normal | 3.1–3.5 |
| 2.3 Visual | 4.1–4.3 |
| 2.4 Visual-Line | 4.1–4.3 |
| 2.5 操作符 | 5 |
| 2.6 计数 | 6.1 |
| 2.7 插入 | 6.2 |
| 2.8 动作参考 | 5 / 10 |
| 2.9 g 前缀 | 3.5 |
| 2.10 修饰 / 同 scan | 7 |
| 3.1–3.6 Alt 层 | 8.1–8.3 |
| 4.1–4.4 鼠标 | 9 |
| 5.2 / 5.3 / 5.7 | 0.2 |
| 5.5 键码预算 | 10 |
| 5.6 承接报告 | 11 |
| 5.8 实现约束 | 10 |
| 5.9 速查 | 12 |
| 5.1 / 5.4 流程 | 流程项，由 README 规定，不在测试文件 |

README 中每个可执行行为点至少映射到一个测试节；「说明性」与「流程项」不属于可执行测试。
