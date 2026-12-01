# qmk-vim-fn 完全重构 — 设计文档

> 版本：REFACTOR-4（2026-12-01）
> 原则：**先定数据与边界，再写代码；每个部件只做架构赋予它的职责**

---

## 1. 架构总原则

| 原则 | 含义 |
|---|---|
| **模式 = QMK 层** | INSERT/NORMAL/VISUAL/MOUSE/SHIFT/CTRL 全部是 QMK 层，用 `TO()`/`MO()`/`LM()` 切换 |
| **单键 = 层映射** | `h/j/k/l/x/u/p/i/a/o/...` 全部由层直接映射到目标键码 |
| **引擎只管 4 件事** | **operator**（d/c/y 后等目标）、**count**（数字）、**prefix**（g/Z）、**timing**（Esc 宽限） |
| **适配层只管 3 件事** | **emit**（非阻塞 HID）、**配对**（吞 press → 吞 release）、**VIM_\* 翻译** |
| **准入 = 层** | 只处理「当前最高层 == vim 模式层」时的键 |

## 2. 层定义（7 层 → Air75 映射到 5..11）

| 层 | 内容 | 切换 |
|---|---|---|
| **5 NORMAL** | h/j/k/l→箭头、w/b/e→Ctrl+箭头、0/$/G/gg→Home/End/Ctrl+End/Ctrl+Home、d/c/y→VIM_D/C/Y、x→VIM_X、p→VIM_P、u→VIM_U、i/a/o→VIM_I/A/O、v→VIM_V、`=`/`-`/`/`→快捷键 | `TO(5)`（Esc 进） |
| **6 VISUAL** | h/j/k/l→**Shift**+箭头、d/c/y→VIM_D/C/Y、v→VIM_V、Esc→退出 | `TO(6)`（v 进） |
| **7 MOUSE** | h/j/k/l→KC_MS_*、Space→BTN1、Enter→BTN2、TO(0)/TO(5) 退出 | `TO(7)` |
| **8 NORMAL_SHIFT** | d/c/y→VIM_D/C_Y_UPPER | `LM(8, MOD_LSFT)` |
| **9 VISUAL_SHIFT** | 同层 6 + Shift | `LM(9, MOD_LSFT)` |
| **10 NORMAL_CTRL** | f/b→VIM_CTRL_F/B | `LM(10, MOD_LCTL)` |
| **11 CAPS_HOLD** | 1-0/-/=→F1-F12 | `LT(11, KC_LCTL)` |
| **Fn+Caps** | 层 1 的 Caps 位置 → `VIM_TOGGLE` | 层映射 |

**关键**：`LM()` 同时激活层 + 发真实修饰键 → 适配层的 shadow 能看到 Shift/Ctrl，CAG 和 Shift 折叠正确。

## 3. 代码边界

### 3.1 引擎（`engine/`，重写后 ~800 行）

**只管**：
```c
typedef enum { ST_IDLE, ST_OP, ST_CNT, ST_GP, ST_ZP } kv_state_t;

typedef struct {
    kv_state_t state;
    kv_keycode_t op;        // d/c/y
    uint16_t     count;     // 数字累积（最大 99）
    uint16_t     count_op;  // operator 前的计数
    // emit 队列（64 深）
} kv_ctx_t;
```

**API**：
```c
void kv_init(void);
void kv_set_emit(kv_emit_fn);
void kv_reset(void);                    // 模式切换时清状态
kv_result_t kv_feed(kv_keycode_t kc, bool shift, bool visual, bool visual_line);
void kv_task(uint32_t now_ms);          // emit 队列
```

**删除**：`kv_mode_t` / `kv_set_mode` / 所有模式逻辑 / 插入录制 / visual 选区跟踪。

**Visual**：由 `visual`/`visual_line` 参数告知（适配层从层状态读）。

**命令实现**：operator 的目标（w/b/e/0/$/G/gg）→ 产生 emit 序列；单键命令（x/u/p/...）**不在引擎**，由层直接映射成目标键码。

**但**：单键命令的复杂序列（x = Shift+→ Ctrl+X）无法用单键层映射表达 → 仍然是引擎的工作。

**重新划分**：
- **层能表达的单键** = 直接映射（h/j/k/l→箭头、w→Ctrl+→）
- **需要序列的单键命令**（x/s/X/S/C/D/Y/p/P/J/u/.）= 引擎的「命令表」

所以引擎 = operator + count + prefix + **命令表**（单键序列）。

### 3.2 适配层（`qmk/vim_glue.c` ~250 行）

- `vim_emit`：非阻塞两阶段，**按 add/drop 增删**（不 set_mods 全覆盖）
- 配对表：环形缓冲，物理键码
- 右 Shift：release 在配对之前
- `VIM_*` 翻译：`QK_USER` 区间（0x7E40+）
- **不拥有**：模式、层、Caps、RGB

### 3.3 共享层（`qmk/vim_keymap_common.c` ~200 行）

- `vim_pipeline_process`：
  1. `mod_update`
  2. `VIM_TOGGLE`（开关 vim）
  3. 层键 → 透传
  4. `Esc` → 模式切换（`TO()` 或 层状态）
  5. `Shift+Esc`
  6. `VIM_*` → 翻译 → 引擎
  7. 其他 → 透传
- 层同步：**电平式**（每 tick 强制 `layer_on/off`）
- RGB 状态色
- Insert flash

### 3.4 keymap（数据）

层表 + `LM()` + `VIM_TOGGLE`。**先写数据，审核后再编译。**

## 4. 数据流

```
按键
  ↓ QMK 层解析（h → KC_LEFT 或 VIM_X）
  ↓
vim_pipeline_process
  ├─ VIM_TOGGLE → 开关 vim
  ├─ Esc → TO(5)/TO(0)
  ├─ VIM_* → kv_feed(VIM_X, ...)
  └─ 其他 → 透传 QMK
       ↓
   引擎（operator/count/prefix/命令表）
       ↓ kv_emit(kc)
   适配层 vim_emit（非阻塞）
       ↓
   宿主
```

## 5. 实施顺序

1. **设计文档**（本文件）✅
2. **引擎重写**：`kv_feed` + operator/count/prefix/命令表（保留 984 单测的**可迁移部分**）
3. **适配层重写**：`vim_glue.c`
4. **共享层重写**：`vim_keymap_common.c`
5. **keymap 数据**：7 层完整表
6. **测试**：用真实配置（LM、VIM_TOGGLE、normal_layer=5/6）
7. **编译 + 刷机验证**

## 6. 验收标准

- `make test`（引擎）全绿
- `make glue-test` 全绿（测试用真实配置）
- 功能测试 11 项全绿
- 固件编译通过
- 真机：Esc/h/j/k/l/d/y/p/dd/yy/Visual/Shift 层/Ctrl 层/Caps 长按/鼠标层 全部可用
