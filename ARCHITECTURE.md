# qmk-vim-fn 架构设计文档

> 版本：REFACTOR-4（2026-12-01）
> 状态：**重构中**（核心引擎可用，Visual 刚恢复，Caps 方案待定）
> 适用键盘：NuPhy Air75 V2

---

## 1. 项目概述

在 QMK 键盘上实现 Vim 编辑模式。核心思路：

- **模式 = QMK 层**（NORMAL/VISUAL/MOUSE 都是层）
- **单键 = 层映射**（h/j/k/l → 箭头，QMK 原生）
- **状态机 = 引擎**（只管 operator/count/prefix/timing）
- **非阻塞发射**（vim_emit 不阻塞 matrix_scan）

---

## 2. 分层架构

```
┌─────────────────────────────────────────────┐
│  QMK 层（keymap.c）                          │
│  层 5 NORMAL / 6 VISUAL / 7 MOUSE /          │
│  层 8 SHIFT / 10 CTRL / 11 CAPS_HOLD         │
│  单键映射：h/j/k/l → 箭头、VIM_* → 命令      │
└──────────────────┬──────────────────────────┘
                   │ process_record_user
┌──────────────────▼──────────────────────────┐
│  共享层（qmk/vim_keymap_common.c）           │
│  - Esc 4 路径（含 3s 宽限）                  │
│  - VIM_TOGGLE（Fn+Caps 开关）                │
│  - 层同步（电平式）                          │
│  - RGB 状态色 / Insert flash                 │
│  - Shift+Esc 组合                            │
└──────────────────┬──────────────────────────┘
                   │ kv_kbd
┌──────────────────▼──────────────────────────┐
│  引擎（engine/src/）                         │
│  - engine.c  API 入口                         │
│  - common.c  状态 + 工具                      │
│  - normal.c  NORMAL 状态机（operator/count/prefix）│
│  - visual.c  VISUAL 状态机（vchar/vline 选区）│
│  - rec.c     `.` 重复录制                     │
│  - command.c 命令序列生成                     │
│  - classify.c 键码分类                        │
│  - emit.c    非阻塞队列                       │
└──────────────────┬──────────────────────────┘
                   │ vim_emit
┌──────────────────▼──────────────────────────┐
│  适配层（qmk/vim_glue.c）                    │
│  - vim_emit 非阻塞（press now, release by task）│
│  - 配对表（吞 press → 吞 release）            │
│  - 修饰影子（物理 + LM 层修饰）               │
│  - 右 Shift 懒断言                            │
│  - VIM_* → KV_* 翻译                          │
└──────────────────┬──────────────────────────┘
                   │ send_keyboard_report
                   ▼
                  宿主
```

---

## 3. 代码结构

### 3.1 引擎（`engine/`，~2000 行）

| 文件 | 行数 | 职责 |
|---|---|---|
| `engine.c` | ~104 | 公开 API：`kv_init`/`kv_kbd`/`kv_task`/`kv_set_mode` |
| `common.c` | ~85 | 共享状态 + 工具（`reset_pending`/`digit_of`/`motion_of`） |
| `normal.c` | ~234 | NORMAL 状态机：operator/count/prefix/命令表 |
| `visual.c` | ~397 | VISUAL 状态机：`vchar_*`/`vline_*` 选区跟踪 + `feed_visual` |
| `rec.c` | ~254 | `.` 重复录制/回放 |
| `command.c` | ~667 | 命令序列生成（`kv_emit_*`） |
| `classify.c` | ~68 | 键码 → token 分类 |
| `emit.c` | ~68 | 非阻塞发射队列（256 格） |
| `ctx.c` | ~14 | 上下文重置 |

### 3.2 适配层（`qmk/`，~750 行）

| 文件 | 行数 | 职责 |
|---|---|---|
| `vim_glue.c` | ~370 | 非阻塞 emit、配对表、修饰影子、右 Shift、VIM_* 翻译 |
| `vim_keymap_common.c` | ~420 | Esc 4 路径、VIM_TOGGLE、层同步、RGB、flash |
| `vim_keymap_common.h` | ~180 | `vim_cfg_t` 结构 + VIM_* 键码定义 |

### 3.3 keymap（`nuphy-qmk/.../keymaps/vim/`）

| 文件 | 职责 |
|---|---|
| `keymap.c` | 12 层布局（0-11） |
| `config.h` | 层数 = 12 |
| `rules.mk` | 9 个 engine 源文件 |

---

## 4. 层表（Air75）

| 层 | 名称 | 内容 | 切换 |
|---|---|---|---|
| 0 | BASE | 标准 ANSI | — |
| 1 | Mac Fn | F1-F12、媒体 | `MO(1)` |
| 2 | Base | 标准 | — |
| 3 | Win Fn | 同层 1 | `MO(3)` |
| **5** | **NORMAL** | h/j/k/l→箭头、d/c/y→VIM_D/C/Y | `TO(5)`（Esc） |
| **6** | **VISUAL** | h/j/k/l→S(箭头)、d/c/y→VIM_* | `TO(6)`（v） |
| **7** | **MOUSE** | KC_MS_*、BTN1/2 | `TO(7)` |
| **8** | **NORMAL_SHIFT** | D/C/Y_UPPER | `LM(8, MOD_LSFT)` |
| 9 | VISUAL_SHIFT | （空） | — |
| **10** | **NORMAL_CTRL** | VIM_CTRL_F/B | `LM(10, MOD_LCTL)` |
| **11** | **CAPS_HOLD** | （待定） | — |

---

## 5. 数据流

```
按键 → QMK 层解析（h → KC_LEFT / VIM_D）
  ↓
vim_pipeline_process
  ├─ VIM_TOGGLE → 开关 vim
  ├─ Esc → TO(5)/TO(0) + 宽限
  ├─ Shift+Esc → ~ / `
  ├─ 层键 → 透传（LM 不清 pending）
  ├─ direct-mapped（NORMAL + 无 pending）→ 透传
  └─ 其他 → vim_glue_engine
       ↓
     引擎（operator/count/prefix/命令表）
       ↓ kv_emit(kc)
     适配层 vim_emit（press now）
       ↓ vim_glue_task（5ms 后 release）
     宿主
```

---

## 6. 关键设计决策

| 决策 | 方案 | 理由 |
|---|---|---|
| 模式表达 | QMK 层 | `TO()`/`MO()`/`LM()` 原生 |
| 单键映射 | 层映射（h/j/k/l、d/c/y） | QMK 拥有连发 |
| 视觉选区 | **引擎跟踪**（vchar/vline） | 层无法表达选区锚点 |
| Caps | **待定**（LT vs LM 冲突） | 见 §8 |
| shift/ctrl 层 | `LM(8, MOD_LSFT)`/`LM(10, MOD_LCTL)` | 层 + 真实修饰键 |
| vim 开关 | `VIM_TOGGLE`（Fn 层映射） | 不依赖 KC_CAPS |

---

## 7. 已知问题（审核发现）

### 7.1 已修复

| # | 问题 | 修复 |
|---|---|---|
| P0-1 | VISUAL 移动被吞（`engine.c` 丢弃返回值） | 返回 `feed_visual` 结果 |
| P0-2 | 进入 VISUAL 无初始选区 | `v`→`Shift+Right`、`V`→`Home+Shift+End` |
| P0-3 | LM 修饰键对 shadow 不可见 | `vim_glue_mod_update` 识别 `QK_LAYER_MOD` |
| P0-4 | 层键清 pending（`d$`/`dG` 失效） | LM 不算模式层 |
| P0-5 | 鼠标层被 sync 每 tick 关掉 | 不再强制管理层 7 |
| P1-6 | 层 8/10 数据错位 | 清掉重复映射 |
| P1-7 | Visual 实现被删（数据损坏） | **恢复 vchar/vline（397 行）** |

### 7.2 未修复

| # | 问题 | 严重度 | 说明 |
|---|---|---|---|
| **Caps** | `LT(11)` vs `LM(11)` 冲突 | **P0** | LT→F1-F12 不带 Ctrl 但其余键没 Ctrl；LM→Ctrl 对但 F1-F12 变 Ctrl+F1 |
| **CAG** | `Ctrl+C/D/Y` 被 CAG 拦截 | P1 | translate 在 CAG 之后 |
| **VIM_CTRL** | `Ctrl+F/B` 被 CAG 拦截 | P1 | 同上 |
| **门禁** | 22 个功能套件不在 `make` | P1 | 只跑 4 个胶水套件 |
| **tap gap** | 5ms vs BLE 15ms | P2 | 无线可能丢键 |
| **RGB** | 橙/青未接线 | P2 | `insert_flash_color=0` |

---

## 8. Caps 方案（待定）

### 需求
- Caps 单击 = Ctrl
- Caps 长按 = F1-F12（**不带 Ctrl**）
- Caps 长按 + 其他键 = Ctrl+键

### 三个方案

| 方案 | F1-F12 | 其他键 | 结论 |
|---|---|---|---|
| `LT(11, KC_LCTL)` | ✅ 不带 Ctrl | ❌ 没 Ctrl | 部分 |
| `LM(11, MOD_LCTL)` | ❌ Ctrl+F1 | ✅ Ctrl+键 | 部分 |
| **状态机**（旧实现） | ✅ | ✅ | **完整但复杂** |

**推荐**：状态机（旧 Caps FSM）——唯一能同时满足的。

---

## 9. 测试

### 9.1 门禁（`make glue-test`）

| 套件 | 断言 |
|---|---|
| `test_glue` | 337 |
| `test_pending_clear_probe` | 24 |
| `test_modifier_falsify` | 469 |
| `test_host_frames` | 13 |

### 9.2 引擎测试（`make test`）

**756 断言**

### 9.3 功能套件（不在门禁）

18 个 `test_func_*.c`，覆盖 readme 11 项。

---

## 10. 待办

1. **Caps 方案定案**（状态机）
2. **CAG 顺序**：translate 在 CAG 之前
3. **门禁恢复**：22 个功能套件纳入 `make`
4. **Visual 计数**：`3l` 扩展
5. **V/VISUAL_LINE**：v/V 切换
6. **RGB 接线**：橙/青
7. **测试用真实配置**（`normal_layer=5/6`、`LM(8)`、`LT(11)`）

---

## 11. 构建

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

**产物**：`nuphy_air75_v2_ansi_vim.bin`（~73 KB）
