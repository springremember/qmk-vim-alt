# qmk-vim-fn 架构与现状

> 更新：2026-12-02 00:08
> 状态：**重构中**（引擎可用，接线层有 3 个 P0）

---

## 1. 这是什么

在 QMK（NuPhy Air75 V2）上实现 Vim 编辑模式的固件项目。

**四条设计原则**：

1. 模式 = QMK 层（NORMAL/VISUAL/MOUSE 都是层）
2. 单键映射交给层（h/j/k/l → 箭头）
3. 状态机只管 operator / count / prefix / timing
4. 发射不阻塞 matrix_scan

---

## 2. 当前状态（一眼看清）

| 项 | 状态 | 备注 |
|---|---|---|
| 引擎 `make test` | ✅ 756/0 | 9 个 .c 拆分 |
| 胶水门禁 | ✅ 337+24+469+13 | 只 4 个套件 |
| 功能套件 | ⚠️ 18 个不在门禁 | 部分红 |
| 固件编译 | ✅ 76370 B | 上次成功 |
| **Visual** | ⚠️ 引擎有，**层没接** | 层 6 是裸箭头 |
| **鼠标** | ❌ **层 7 全空** | 未接线 |
| **Caps** | ⚠️ 只有 F1-F12 | 其余键无 Ctrl |

**一句话**：引擎核心是好的，**QMK 层表没接完**（层 6/7/11）。

---

## 3. 架构

```
按键
  │
  ▼
QMK 层（keymap.c）
  │  层 5/6/7/8/10/11 的单键映射
  ▼
共享层（vim_keymap_common.c）
  │  Esc 4 路径、VIM_TOGGLE、层同步、RGB
  ▼
引擎（engine/src）
  │  operator / count / prefix / `.` 重复
  ▼
适配层（vim_glue.c）
  │  非阻塞 emit、配对表、修饰影子
  ▼
宿主
```

---

## 4. 代码结构

### 4.1 引擎（`engine/`，2200 行含头）

| 文件 | 行 | 职责 |
|---|---|---|
| `engine.c` | 105 | 公开 API |
| `common.c` | 85 | 共享状态 + 工具 |
| `normal.c` | 251 | NORMAL 状态机（operator/count/prefix/命令表） |
| `visual.c` | 396 | VISUAL 状态机（vchar/vline 选区跟踪） |
| `rec.c` | 254 | `.` 重复录制 |
| `command.c` | 667 | 命令序列生成 |
| `classify.c` | 68 | 键分类 |
| `emit.c` | 68 | 非阻塞队列（256 格） |
| `ctx.c` | 14 | 上下文 |

### 4.2 适配层（`qmk/`，1037 行）

| 文件 | 行 | 职责 |
|---|---|---|
| `vim_glue.c` | 371 | 非阻塞 emit、配对表、修饰影子、右 Shift、VIM_* 翻译 |
| `vim_keymap_common.c` | 422 | Esc 4 路径、VIM_TOGGLE、层同步、RGB |
| `vim_keymap_common.h` | 176 | cfg 结构 + VIM_* 键码 |
| `vim_glue.h` | 68 | 公开接口 |

### 4.3 keymap（`nuphy-qmk/.../keymaps/vim/`）

`keymap.c`：12 层；`rules.mk`：9 个 engine 源文件。

---

## 5. 层表（实际）

| 层 | 名称 | 内容 | 切换 |
|---|---|---|---|
| 0 | BASE | 标准 ANSI，Caps 位 `LT(11, KC_LCTL)` | — |
| 1/3 | Fn | F1-F12、媒体，Caps 位 `VIM_TOGGLE` | `MO(1)`/`MO(3)` |
| 5 | NORMAL | h/j/k/l → 箭头；d/c/y → `VIM_D/C/Y`；Shift/Ctrl → `LM(8)`/`LM(10)` | `TO(5)` |
| 6 | VISUAL | h/j/k/l → **裸箭头**；d/c/y → `VIM_*` | `TO(6)` |
| 7 | MOUSE | **全空** | `TO(7)` |
| 8 | NORMAL_SHIFT | `VIM_D/C/Y_UPPER` | `LM(8, MOD_LSFT)` |
| 9 | VISUAL_SHIFT | 全空 | — |
| 10 | NORMAL_CTRL | `VIM_CTRL_F/B` | `LM(10, MOD_LCTL)` |
| 11 | CAPS_HOLD | `KC_ESC` + `KC_F1`–`KC_F12` | `LT(11, KC_LCTL)` |

---

## 6. 数据流（一个键的旅程）

```
按 h（层 5）
  → QMK 层解析成 KC_LEFT
  → vim_pipeline_process：direct-mapped，无 pending → return true
  → QMK 发 KC_LEFT
  → 宿主收到 ←

按 d（层 5）
  → VIM_D
  → vim_pipeline → glue 翻译成 KV_D → 引擎 ST_OP
  → 等待目标（w/b/e/0/$/G）

按 Esc（层 5）
  → esc_process：吞掉，kv_set_mode(NORMAL)（非宽限时）
```

---

## 7. 问题清单

### 7.1 已修复（7 项）

| # | 问题 | 修复 |
|---|---|---|
| 1 | VISUAL 移动被吞 | `engine.c` 返回 `feed_visual` 结果 |
| 2 | 进入 VISUAL 无选区 | `normal.c`：v→`Shift+Right`、V→`Home+Shift+End` |
| 3 | LM 修饰键不可见 | `vim_glue_mod_update` 识别 `QK_LAYER_MOD` |
| 4 | 层键清 pending | LM 不算模式层 |
| 5 | 鼠标层被 sync 关 | 不再管理层 7 |
| 6 | 层 8/10 错位 | 清掉重复 |
| 7 | Visual 实现被删 | 恢复 vchar/vline（396 行） |

### 7.2 未修复（8 项）

| # | 问题 | 级别 | 说明 |
|---|---|---|---|
| 1 | **层 6 裸箭头** | P0 | Visual 移动不扩选区 |
| 2 | **层 7 全空** | P0 | 鼠标不可用 |
| 3 | **Caps 其余键无 Ctrl** | P0 | `LT(11)` 只满足 F1-F12 |
| 4 | CAG 拦截 Ctrl+C/D/Y | P1 | translate 在 CAG 之后 |
| 5 | CAG 拦截 Ctrl+F/B | P1 | 同上 |
| 6 | 门禁只 4 套件 | P1 | 18 个功能套件不在 make |
| 7 | tap gap 5ms vs BLE 15ms | P2 | 无线丢键风险 |
| 8 | RGB 橙/青未接线 | P2 | `insert_flash_color=0` |

---

## 8. 待办（按优先级）

1. **层 6 改 `S(KC_*)`**（Visual 扩选区）
2. **层 7 填 `KC_MS_*`**（鼠标）
3. **Caps 方案**：状态机（唯一能兼顾 F1-F12 和 Ctrl+键）
4. **CAG 顺序**：translate 移到 CAG 之前
5. **门禁恢复**：18 个功能套件进 `make`
6. **测试用真实配置**（`LM(8)`、`normal_layer=5/6`）

---

## 9. 构建

```bash
# 引擎测试
cd engine && make test

# 胶水测试
make glue-test

# Air75 固件
cd ~/nuphy-qmk
export PATH=~/fnos/home/project/myqmk/toolchain/usr/bin:$PATH
make nuphy/air75_v2/ansi:vim
```
