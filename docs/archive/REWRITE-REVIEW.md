# qmk-vim-fn 层化重写 — 评审与问题总报告

> 日期：2026-12-01
> 仓库：`~/fnos/home/project/myqmk/qmk-vim-fn`
> 提交：`b065f9a rewrite: 按用户架构规范从零重写（7 层 + 单键走层 + 非阻塞 emit）`
> 子代理审核：4 个（2 组 × 2），均只读、独立完成
> 结论：**审核不接受；固件不建议直接刷入**

---

## 1. 项目背景

NuPhy Air75 V2 键盘的 vim 模式固件（`qmk-vim-fn`）。
用户定稿的架构要求：

1. **7 层**：BASE / NORMAL / VISUAL / MOUSE / NORMAL_SHIFT / VISUAL_SHIFT / NORMAL_CTRL / FN
   （Air75 实际映射到 0..11）
2. **单键走 QMK 层**：`h/j/k/l` 等由层映射完成，`TO()`/`MO()` 切换
3. **状态机只管** operator / count / prefix / timing
4. **`vim_emit` 非阻塞**（press now, release 由 task 驱动）
5. **准入只看层**（`get_highest_layer(layer_state|default_layer_state)` == normal_layer）
6. **能 QMK 原生就 QMK**

---

## 2. 当前实现

| 文件 | 行数 | 说明 |
|---|---|---|
| `qmk/vim_glue.c` | 351 | 修饰影子 / 配对表 / 非阻塞 emit / 右 Shift / VIM_* 翻译 |
| `qmk/vim_keymap_common.c` | 420 | Esc 4 路径 / Fn+Caps / 层同步 / RGB / flash / myfn |
| `engine/` | 2120 | 纯状态机（未改动，984 单测全绿） |
| Air75 keymap | 12 层 | 层 5/6/7/8/10/11 为 vim 层 |

**移交 QMK 的部分**：
- `h/j/k/l` → 层 5/6 映射成方向键
- 鼠标 → 层 7 `KC_MS_*`
- Caps → `LT(11, KC_LCTL)`
- Caps 长按 → 层 11 F1-F12

**保留在代码里的部分**：
- Esc 4 路径（含 3s 宽限）
- Fn+Caps 开关
- Shift+Esc 组合键
- VIM_* → KV_* 翻译
- 层同步（enabled-aware）

---

## 3. 评审结论（4 份独立审核汇总）

| 审核员 | 对象 | 结论 |
|---|---|---|
| `435cce40` | glue A | **不通过**（P0：VIM_* 与 QK_KB 重叠、shift/ctrl 层不可见） |
| `4bc5dcfb` | glue B | **不通过**（P0：RShift 死代码、VIM_CTRL 死、Visual 失效） |
| `9df0246b` | keymap A | **不通过**（P0：Fn NULL 吞层、Fn+Caps 不可达、层表错位） |
| `2582c7ef` | keymap B | **不通过**（P0：三处卡键、Caps 架构矛盾、mouse 假实现） |

**共同结论**：
- ✅ 值得肯定：Esc 四路径、Shift+Esc、RGB 七色、Insert 3s、`make test 984/0`、`test_host_frames 13/0`
- ❌ 不可接受：**三处卡键 P0**、**Caps 架构矛盾**、**Mouse 假实现**、**层表错位**、**测试不可复现**

---

## 4. P0 问题清单

### P0-1 右 Shift 的 lazy LShift 永不撤下（**已修**）

- **位置**：`vim_glue.c:239`（审核时行号）
- **原因**：通用 `pair_take` 在 RShift 分支之前；RShift press 已 `pair_add`，release 被 `pair_take` 抢走 → `rshift_withdraw()` 成为死代码
- **后果**：`右Shift+a` 后宿主 LShift 永久保持，后续输入全大写
- **证据**：探针 `[rshift] LShift=1`；`test_glue` 1206/1221；`mode_a` T9
- **修复**：RShift 分支移到通用配对之前，release 自己 `pair_take` + `withdraw`

### P0-2 Fn 层 + `myfn_declared=NULL` 吞掉整个 Fn 层（**已修**）

- **位置**：`vim_keymap_common.c:367-376`
- **原因**：「未声明键吞」没有以 `myfn_declared != NULL` 为前提
- **后果**：Air75 的 `myfn_declared=NULL` + `fn_layer=1` → Mac 模式 Fn 层上**所有非层键 press/release 被吞**，F1-F12、媒体键、Fn+Esc 全部失效
- **证据**：探针 `[fn-release] host LShift=1 / host A=1`；`Fn+F1`、`Fn+Volume` 均 `press=0 release=0`
- **修复**：`fn_active && cfg->myfn_declared && ...` —— 没有 myfn_declared 时 Fn 层归 QMK

### P0-3 Fn+Caps 在固件不可达 → vim 无法关闭（**未修**）

- **位置**：`vim_keymap_common.c:165`
- **原因**：`caps_toggle_process` 只匹配裸 `KC_CAPS`；但 keymap 里 Caps 是 `LT(11, KC_LCTL)`，QMK 在 `process_record_user` 里给的是 **LT 组合码**，不是 `KC_CAPS`
- **后果**：**Fn+Caps 永不触发**；全工程无第二处 `kv_disable()` → **vim 开机即开、关不掉**；红色关闭态不可达
- **证据**：探针 `[C1] Fn+LT: pass=1/1, vim_enabled=1`；`[C2] bare LT: pass=1/1`（QMK 发出 Ctrl tap 而不是吞）
- **修复方案（二选一）**：
  - **C-1**：vim 开关改 QMK combo（`Fn+Caps` → 自定义键码），代码只处理该键码；`LT(11)` 保留
  - **C-2**：Caps 用裸 `KC_CAPS`，Caps 长按由代码实现（回到状态机）
  - **C-3**：放弃 Caps 长按，Caps 只做 Ctrl

### P0-4 层级模式下 Visual 选区扩展被 direct-mapped 透传破坏（**已修**）

- **位置**：`vim_keymap_common.c:395-398`
- **原因**：删掉了旧的 `layer_state_cmp(layer_state|default_layer_state, normal_layer)`，只看 `normal_layer != 0xFF`
- **后果**：VISUAL 模式（层 6 激活）下，层映射的 `KC_LEFT` 被直接放行给 QMK → 宿主收到**裸 Left**（取消选区），不是 `Shift+Left`
- **证据**：探针 `mode=VISUAL, layer6=1; pipeline(KC_LEFT) → 报告 mods=0x00 keys=50`
- **修复**：加 `kv_get_mode() == KV_MODE_NORMAL` 条件

### P0-5 Air75 层表数据错位 + 修饰键层化（**部分修**）

- **位置**：`keymap.c:73/81/94-96/111-112`
- **原因**：手工填层时按错列（`VIM_C` 在 F 键、`VIM_Y` 在 G 键）
- **后果**：
  - 层 5/6：`f`=c、`g`=y，`gg` 退化成 `yy`，`G` 退化成 yank
  - 层 8：`Shift+E`（E 词尾）发 `D`（删到行尾）；`Shift+D` 变 `C`
  - 层 10：`VIM_CTRL_F/B` 在 `$4`/`T` 位置
  - 左 Ctrl 被 `MO(10)` 吃掉 → Normal 下宿主 `Ctrl+C` 失效
- **证据**：解码固件 `layer 5: (3,4)=0x7E11(VIM_C) at F`
- **修复进展**：层 5/6/8 已修正（D→R4C4、C→R5C4、Y→R3C7）；层 8/10 还有重复残留待清

### P0-6 `VIM_CTRL_F/B` 被 CAG 分支拦截（**部分修**）

- **位置**：`vim_glue.c:266-282`
- **原因**：CAG（Ctrl/Alt/GUI 透传）在 VIM_* 翻译**之前**；NORMAL_CTRL 层就是「Ctrl 按住 + f/b」→ 被 CAG 拦截
- **后果**：Ctrl+f / Ctrl+b **无任何输出**
- **证据**：探针 `[vim-ctrl-f/ctrl-held] PgDn=0`；`[vim-ctrl-f/no-ctrl] trace keys: 0x13`
- **修复**：translate 分支移到 CAG 之前；`VIM_CTRL_F/B` 直接 `kv_emit_tap(KV_PGDN/PGUP)`

### P0-8 `VIM_*` 键码与 Air75 的 `QK_KB_*` **完全重叠**（**未修，数据损坏级**）

- **位置**：`vim_keymap_common.h:34-46`（VIM_D=0x7E10 … VIM_V=0x7E1C）vs Air75 `ansi.h` 的自定义键
- **重叠证据**：Air75 的 `MAC_DND = 0x7E15` = `VIM_D_UPPER`；`BAT_SHOW`/`BAT_NUM`/`RGB_TEST` 等同区间
- **后果**：在 NORMAL 模式按 `MAC_DND` 会被翻译成 `D` → **删到行尾**；其他自定义键同样误触发 vim 命令 → **数据损坏**
- **证据**：探针 `[probe7] Air75 MAC_DND(0x7E15) in NORMAL → consumed as VIM_D_UPPER(D), delete-to-EOL`
- **修复**：把 VIM_* 换到不与 `QK_KB_*` 重叠的区间（如 `QK_KB` 尾部或独立用户区）

### P0-9 `shift_layer` / `ctrl_layer` 对 glue **不可见**（**未修，数据损坏级**）

- **位置**：`vim_glue_mod_update`（`g:39-47`）只认 `KC_LCTL..KC_RGUI`；Air75 的左 Shift 是 `MO(8)`、左 Ctrl 是 `MO(10)`（层键）
- **后果**：
  - **Shift 折叠失效**：`Shift+W/B/E/G/^/$` 全部不正；`Shift+4/6` 变成计数 `4`/`6`
  - **CAG 失效**：左 Ctrl 组合在 NORMAL 被引擎当命令 —— **`Ctrl+V` 变 visual、`Ctrl+D` 变 delete**
  - `cfg->shift_layer`/`ctrl_layer` 从未被读取（全仓库 grep 仅初始化）
- **证据**：探针 `[probe] LShift+W mods=0`；`Ctrl+V → mode=VISUAL`；`Ctrl+D → delete`
- **修复**：`shift_layer`/`ctrl_layer` 要么用 `LM()` 发真实修饰键，要么在 glue 里真正读取 cfg 字段

### P0-7 Mouse 模式整体删除，字段成死代码（**未处理**）

- **位置**：`vim_keymap_common.c`（无 mouse_process）
- **原因**：按「鼠标=层」删了状态机，但没有交接「进入层的触发」（右 Alt 短按/长按）
- **后果**：`trigger_kc`/`mod_win`/`mod_mac`/`is_mac`/`link_ok`/`hold_ms` **在 .c 中 0 引用**；readme §8 承诺的鼠标功能全部不可达；鼠标层 7 无触发源
- **证据**：mouse 套件 1/9、2/17；探针 `[mouse] mode=0`
- **修复方案**：keymap 加 `TO(7)`（已做）+ 层 7 的退出键（已做）；readme 同步改

---

## 5. P1 问题清单

| # | 问题 | 位置 | 状态 |
|---|---|---|---|
| P1-1 | hook/myfn 在 release 返回 true 时直接吞，不经过配对表 → 陈旧配对吞未来按键 | `c:343-347/354-360/378-381` | **已修**（release 不 swallow） |
| P1-2 | 可视计数作废缺口：层键透传、hook_post、declared myfn 吞键都没 cancel | `c:383/378-381` | **已修**（层键 + hook_post 加 cancel） |
| P1-3 | `vim_set_enabled` 契约未实现（头文件说 NULL→kv_enable/disable，非 NULL 应回调） | `header:96` | 未修 |
| P1-4 | `vim_sync_mode_layers` 边沿触发：外部 `TO(5/7)`、init 脏层、vim off 后外部 `layer_on` 都不纠正 | `c:145-149` | 未修 |
| P1-5 | `normal_layer` 等字段默认 **0** 而不是 0xFF → TH40/NUT65 的 cfg 会被当成层 0 | `header:61-70` | 未修 |
| P1-6 | 右 Shift 懒断言先发一条**孤立 Shift 报告**，单缓冲端点会丢后一个键 | `g:113-115` | 未修 |
| P1-7 | `vim_emit` 的 drop 只遮 Shift/Ctrl，不遮 Alt/GUI | `g:171-173` | 未修 |
| P1-8 | `vim_emit` 5~15ms 后用旧 `saved` 快照 `set_mods`，覆盖窗口内 Shift 变化 | `g:194` | 未修 |
| P1-9 | `release_all` 只恢复 `add` 不恢复 `drop`；`vim_glue_task` 是 `add\|\|drop`，两处不一致 | `g:314-318` | 未修 |
| P1-10 | `vim_emit` 会 `del_key` 掉 QMK 层按住的箭头（按住 j 后按 x，箭头被释放） | `g:160-204` | 未修 |
| P1-11 | Esc 短按 / Shift+Esc 仍走**阻塞** `tap_code16`（8ms），与「非阻塞」架构冲突 | `c:217/121-126` | 未修 |
| P1-12 | 宽限清理太晚（在 hook/myfn/layer-key 早退之后），被拦截的键不清窗口 | `c:389` | 未修 |
| P1-13 | `shortcuts` 空表 + `cfg->shortcuts` 从未读取 | `c:407-409` | 未修 |
| P1-14 | 配对表存的是**层解析后的 keycode**，不是矩阵物理键；按住 h 切模式后 release 对不上 | `g:55-58` | 未修 |
| P1-15 | 配对表满表策略与注释不符（swap-remove 打乱顺序，「覆盖最旧」不成立） | `g:64-83` | 未修 |
| P1-16 | `vim_keymap_common_init` 漏清 `s_pending.drop` | `g:326-342` | 未修 |
| P1-17 | Fn 滚动：键先按、Fn 后按、在 Fn 中松开 → release 被吞 → 宿主卡键 | `c:366-376` | 未修 |
| P1-18 | VISUAL 下非 vim 键（F 区/媒体）被 `feed_visual` 默认吞掉（父版有透传分支） | `g:240-247` | 未修 |
| P1-19 | `vim_emit` 的 `set_mods(saved)` 有 5ms 竞态：窗口内按/松修饰键会被覆盖 | `g:163/194` | 未修 |
| P1-20 | 懒断言闩锁不随物理 LShift 更新（LShift 按过之后不再补 Shift） | `g:109-116` | 未修 |

---

## 6. P2 问题清单

| # | 问题 |
|---|---|
| P2-1 | Caps 长按模式只完成一半：层 11 只有 F1-F12，「其余键=Ctrl+键」、Ctrl 引用计数、防卡键退出都没实现 |
| P2-2 | Insert 橙灯未接线：`insert_flash_color=0`，RGB 回调不调用 `vim_insert_flash_color()` |
| P2-3 | `vim_rgb_led_index()` 首次按键前返回 0（`s_cfg` 未赋值） |
| P2-4 | `s_esc_grace` 时间戳在 `tap_code16` 前记录，实际窗口约 2992ms |
| P2-5 | 文档漂移：readme §0 说 Caps 单击=Ctrl，§1/§9 说裸 Caps 无效果；两者矛盾 |
| P2-6 | `vim_glue.h` 仍写 held-motion 例外（代码已无） |
| P2-7 | `design.md` 仍写 10 步链、Caps/mouse/shortcuts、`vim_set_enabled` |
| P2-8 | 单槽 `s_pending` 无防重入：同 tick 两次 emit 会覆盖，前一个 key 永不 `del_key` |

---

## 7. 测试数据

### 7.1 提交树（干净 `b065f9a`）

| 命令 | 结果 |
|---|---|
| `make test` | **984 pass / 0 fail** ✅ |
| `make glue-test` | **构建失败**（`undefined host_key_held`、`layer_on/off`、`KC_LCTRL`）❌ |
| `test_host_frames` | 没跑（make 在 test_glue 中止） |

**关键**：commit message 里的「400/8、13/0」**从提交本身不可复现**——这些数字来自 `/tmp/gluework` 的未提交 stub 修补。

**更严重**：第 4 份审核发现 **HEAD 的 `test_glue.c` 是 1989 行版本，而 `/tmp/gluework` 是 1373 行的另一个版本**。
在 HEAD 版本上补 stub 后实跑是 **587/174**（绝大多数是旧架构用例），不是 400/8。
也就是说：**提交的「400/8」用的是与仓库不同的测试文件**。

### 7.2 `/tmp/gluework`（含未提交修补）

| 套件 | 结果 |
|---|---|
| `test_glue` | 400/8（8 个：2 个 RShift 真 bug + 6 个已删功能） |
| `test_host_frames` | **13/0** ✅ |
| `test_pending_clear_probe` | 24/0 ✅ |
| `test_modifier_falsify` | 514/0 ✅ |
| `test_glue_falsify` | 219/29 |
| `test_visual_passthrough` | 58/10 |
| `test_strict_clear_falsify` | 141/12 |
| `test_modifiers` | 353/94 |
| `test_rgb` | 296/118 |
| `test_adapter_regress` | 36/12 |
| `test_adapter_regress2` | 14/53 |
| `test_d30_a` / `_b` | 14/12、11/10 |

**HEAD 的 1989 行 test_glue 实测**（补 stub 后）：**587 / 174**，与 `/tmp` 的 400/8 不是同一个套件。

### 7.3 功能套件（18 个）

| 套件 | 结果 |
|---|---|
| edit_a / edit_b | 45/0、88/0 ✅ |
| insert_a / insert_b | 67/0、33/0 ✅ |
| count_a / count_b | 137/0、26/0 ✅ |
| prefix_a / prefix_b | 110/0、73/0 ✅ |
| visual_b | 126/0（missing=2） |
| visual_a | 37/3（z 前缀、`o` 不支持） |
| unsupported_a / _b | 17/1、86/2（`.` 回放文档冲突） |
| mode_a | **14/17**（T7 Caps 长按、T9 RShift、T10 测试自身 bug） |
| mode_b | **14/17**（04 Visual Esc 规格、07 Caps 长按、09 RShift） |
| mouse_a / _b | **1/9、2/17**（鼠标模式整体缺失） |
| rgb_a / rgb_b | **49/4、50/4**（mouse 态 + 3.5d 边界） |

### 7.4 测试覆盖盲区（假绿根因）

- **18 个功能套件里 17 个用 `normal_layer=0xFF`**（legacy 引擎模式）
- 唯一走层模式的 `mode_a`，T10 还是测试自身 bug（`press()` 注册了未映射的原键）
- **18 个套件全部 `visual_layer=0xFF`**，所以「层模式下 Visual 选区失效」测不到
- **没有一个测试模拟 `LT(11,KC_LCTL)`**，所以「Fn+Caps 不可达」测不到

---

## 8. 根因分析

### 8.1 「重写」做成了「在旧代码上删改」

| 删的功能 | 留下的洞 | 爆发点 |
|---|---|---|
| 鼠标状态机 | 层 7 无触发源，7 个 cfg 字段成死字段 | mouse 1/9 |
| Caps 模式 | 代码检测 `KC_CAPS`，keymap 改 `LT(11)` | **vim 无法关闭** |
| 快捷键表 | `Space`→`→` 等全丢 | test_glue 337/338 |
| myfn 集成 | 补回时顺序错（Esc 前），ESC/字母 l 短路 | test_glue 282/126 |

### 8.2 「能 QMK 原生就 QMK」执行过头

- Caps → `LT(11)` 是原生，但 **Fn+Caps 开关**不是原生能表达的
- 鼠标层是原生，但**进入层的触发**（右 Alt 短按/长按）不是

### 8.3 测试验证的是旧路径

- 17/18 个功能测试用 `0xFF` → 验证的是旧引擎状态机，不是层化架构
- 真机层模式的三个 P0（Visual、keymap 错位、Fn 吞层）**一个都测不到**

### 8.4 数据错误编译器不报

- keymap 层数据按错列 → 编译通过、测试不覆盖、只有解码固件才发现

### 8.5 每次修复引入新回归

| 修什么 | 引入什么 |
|---|---|
| 补 myfn | ESC/CAPS 被短路 |
| 修 RShift | 配对顺序破坏 |
| 修 Fn 吞键 | hook release 残留 |
| 补 VIM_* | `VIM_CTRL` 被 CAG 拦截 |

**根因**：在逆向工程自己没完整理解的旧代码，改一处破坏另一处不变量。

### 8.6 流程问题

- 测试在 `/tmp` 验证，提交后仓库 `make glue-test` 链接失败
- commit message 的测试数字不可复现

---

## 9. 当前可交付与不可交付

### ✅ 可信

- **引擎**（`engine/`，2120 行）：984/0，未改动
- **emit 帧模型**：`test_host_frames` 13/0，非阻塞单报告正确
- **编辑/插入/计数/前缀**：全绿（走 legacy 路径）
- **Esc 4 路径、Shift+Esc、RGB 七色、Insert 3s**：逻辑正确

### ❌ 不可交付

- **固件**（76232 B）：keymap 层数据错位 + Caps 不可达 + Visual 选区失效
- **`make glue-test`**：提交树构建失败
- **鼠标模式**：整体缺失
- **Caps 长按**：只完成 F1-F12 一半

---

## 10. 建议

### 10.1 如果继续修复（推荐）

按依赖顺序：

1. **P0-3 Caps 方案二选一**（C-1 combo / C-2 KC_CAPS+状态机 / C-3 放弃长按）
2. **P0-6 VIM_CTRL 移 CAG 之前**（代码 5 行）
3. **P0-5 层 8/10 数据清干净**（纯数据）
4. **P0-7 鼠标**：readme 改为「层 7 + TO(7)」，删死字段
5. **P1-3/5/9/10/11/14** 逐项
6. **测试用真实配置**（`myfn_declared=NULL` + `LT(11)` + `normal_layer=5/6`）

### 10.2 如果重来

1. **先定数据**：keymap 层表先写死并审核，再写代码
2. **测试用真实配置**：不是 `0xFF`
3. **一次只改一个维度**：先只做层化（保留旧状态机全绿），验证后再删
4. **不删功能**：删任何功能前先问「谁还在用它」

### 10.3 交付建议

- **不要刷当前固件**（76232 B，`85a4a70b…`）
- 或者：刷完只测基本功能（Esc/h/j/k/l/d/p），不要指望 `f`/`g`/大写命令/Ctrl+f/Ctrl+b

---

## 11. 证据文件

| 文件 | 内容 |
|---|---|
| `/tmp/audit/logs/probe_audit.log` | keymap_common B 审核探针 |
| `/tmp/audit_sub_km/probe*.c` | keymap_common A 审核探针（P1-P10、Caps、Visual、hold） |
| `/tmp/probe_review.c` | glue B 审核探针（P1-P10） |
| `/tmp/audit/logs/head_make_glue.log` | 提交树 glue-test 失败日志 |
| `/tmp/audit/logs/TT2_summary.log` | 测试树汇总 |
| `/home/springremember/.dsh/sessions` | 完整会话记录 |

---

**文档结束。结论：本次重写不通过审核（4/4 份独立审核均不接受），核心状态机正确，但接线层存在 9 个 P0（其中 2 个数据损坏级）、20 个 P1，且测试覆盖不足；建议按 §10.1 顺序修复，或按 §10.2 重来。**
