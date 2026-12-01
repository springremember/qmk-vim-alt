# qmk-vim-fn 文档

---

# 第一节 项目说明

## 1.1 这是什么

**qmk-vim-fn 是一个通用的 QMK-Vim 注入项目。**

它不生产键盘，也不绑定任何特定键盘。它把 Vim 的编辑能力**注入**到任意一台已经能工作的 QMK 键盘里。

## 1.2 什么是「注入」

```
注入前：QMK 键盘（普通打字）
           │
           ▼
注入后：QMK 键盘（普通打字 + Vim 编辑）
```

注入的方式是**增加 QMK 层 + 一个引擎**：

| 注入内容 | 作用 |
|---|---|
| 若干 QMK 层 | 承载 Vim 模式（NORMAL/VISUAL/MOUSE…） |
| 引擎 | 处理有状态的命令（operator/count/prefix） |
| 适配层 | 把引擎输出变成宿主键（非阻塞） |

## 1.3 注入到键盘需要做什么

键盘侧只需要三件事：

1. **分配层号**（NORMAL=5、VISUAL=6…）
2. **映射物理键 → 层位置**（`KC_H` → 层的 `h` 位置）
3. **填配置结构体**（`vim_cfg_t`）

**不需要**重新设计键位语义——层里「h 是 ←」是项目定义好的。

## 1.4 通用性

| 归项目（通用） | 归键盘（特定） |
|---|---|
| 层的概念与内容 | 层号分配 |
| 引擎（状态机） | 物理键映射 |
| 适配层（emit/配对） | RGB / 指示灯 |
| 功能规格 | 触发键 |

**同一个引擎，注入到任意 QMK 键盘。**

## 1.5 边界

- **做**：Vim 编辑模式（NORMAL/VISUAL/MOUSE + 命令）
- **不做**：键盘本身、RGB 灯效设计、蓝牙/无线协议

---

# 第二节 层的概念与定义

## 2.1 六层

| 层 | 概念 | 内容 |
|---|---|---|
| **NORMAL** | 命令模式 | `h/j/k/l`→方向键、`d/c/y`→`VIM_D/C/Y` |
| **VISUAL** | 选择模式 | 同上 + 选区扩展 |
| **MOUSE** | 鼠标模式 | `h/j/k/l`→`KC_MS_*`、Space→左键、Enter→右键 |
| **NORMAL_SHIFT** | 大写变体 | `Shift+d/c/y`→`VIM_D/C/Y_UPPER`（`MO(8)`） |
| **NORMAL_CTRL** | Ctrl 变体 | `f/b`→`VIM_CTRL_F/B`（`MO(10)`） |
| **CAPS_HOLD** | Caps 模式 | `1`-`0`/`-`/`=`→`F1`-`F12`（`LT(11)`） |

## 2.2 层的键位表（通用）

**NORMAL 层**：

| 物理键 | 功能 | 实现 |
|---|---|---|
| `h` `j` `k` `l` | ← ↓ ↑ → | 层映射 |
| `w` `b` `e` | Ctrl+→ / Ctrl+← / Ctrl+→ | 引擎 |
| `0` `^` `$` | Home / Home / End | 引擎 |
| `G` `gg` | Ctrl+End / Ctrl+Home | 引擎 |
| `d` `c` `y` | operator | 引擎 |
| `x` `X` `s` `S` | 删字符/退格/替换/整行替换 | 引擎 |
| `p` `P` `u` `.` | 粘贴/撤销/重复 | 引擎 |
| `i` `I` `a` `A` `o` `O` | 插入 | 引擎 |
| `v` `V` | Visual | 引擎 |
| `Esc` | 回 Insert | 共享层 |

**VISUAL 层**：

| 物理键 | 功能 |
|---|---|
| `h` `j` `k` `l` | **Shift**+箭头（扩选区） |
| `d` `c` `y` | 对选区操作 |
| `v` `V` | 切换 charwise/linewise |
| `Esc` | 退出 |

**MOUSE 层**：

| 物理键 | 功能 |
|---|---|
| `h` `j` `k` `l` | `KC_MS_*` |
| `Space` | 左键 |
| `Enter` | 右键 |
| 退出键 | 回原模式 |

## 2.3 层的触发

| 层 | 进入 | 退出 |
|---|---|---|
| NORMAL | `Esc`（Insert 非宽限） | `i/a/o` / `Esc`（宽限） |
| VISUAL | `v` / `V` | `Esc` / `d/c/y` 执行后 |
| MOUSE | 触发键 | 退出键 / 其他键 |
| SHIFT | 按住 Shift（`LM`） | 松开 |
| CTRL | 按住 Ctrl（`LM`） | 松开 |

---

# 第三节 功能规格（11 项）

## §1 模式与切换

| 路径 | 行为 |
|---|---|
| `Esc`（Insert 非宽限） | → Normal，**不发 Esc** |
| `Esc`（Insert 3s 宽限内） | 真 Esc，留 Insert，重置宽限 |
| `Esc`（Normal 空闲） | 真 Esc，进 Insert，开 3s 窗 |
| `Esc`（Visual） | 退 Normal，**补发 1 Esc**（取消宿主选区） |
| `Esc`（Normal pending） | 仅取消 pending |
| `Esc`（CAG） | 透传 |
| `Fn+Caps`（`VIM_TOGGLE`） | 开关 vim |
| 裸 Caps | 无效果 |
| Caps 长按 | 层 11 |
| 模式切换 | 丢弃 pending |
| 右 Shift | 单独不发键；`右Shift+a`=A |

## §2 移动

`h/j/k/l`→箭头、`w/W`→Ctrl+→、`b/B`→Ctrl+←、`e/E`→Ctrl+→、`0/^`→Home、`$`→End、`G`→Ctrl+End、`gg`→Ctrl+Home、按住连发。

## §3 编辑

`x`→Shift+→+Ctrl+X、`s`→同 x+Insert、`X`→Shift+←+Ctrl+C+Bspc、`S/C/D/Y`、`p/P`、`J`、`u`、`.`、`dw/d$/d0/dG/ye/cw`、`dd/yy/cc/N`、`>`/`<`。

## §4 插入

`i/I/a/A/o/O` + 插入文本记录（`.` 回放）。

## §5 计数

`3j`/`2d3w`（乘法）/`10j`/`99j`、`0` 在计数中、`3dd/3yy/3cc`、`G/gg` 丢计数、`C D Y X x s p P J u .` 接受计数。

## §6 前缀

`g`（gg）、`Z`（ZZ→Ctrl+S）、`z`（不支持，透传）。

## §7 Visual

`v/V` 进/退、`d/c/y` 操作选区、`Esc` 退出、计数扩展（`3l`）、非 vim 键透传。

## §8 鼠标

`TO(7)` 进层、`h/j/k/l`→`KC_MS_*`、Space→左键、Enter→右键、退出回原模式。

## §9 Caps

长按→F1-F12；其余键→Ctrl+键。

> **待定**：用户要求「删除 Caps F 区」。

## §10 RGB

7 态：红（off）/蓝（Normal）/绿（Insert）/黄（pending）/紫（Visual）/玫红（Visual-Line）/青（mouse）。

## §11 不提供

`H/M/L/%/*` 透传、命名寄存器、`q` 宏、`zz/zt/zb`。

---

# 第四节 技术设计

## 4.1 引擎状态机

- **operator**：d/c/y + 目标
- **count**：2 位，乘积（`2d3w`=6）
- **prefix**：g/Z
- **timing**：Esc 宽限

## 4.2 非阻塞 emit

- press now, release 由 `vim_glue_task` 在 `VIM_TAP_GAP_MS` 后发
- 队列 `EMIT_CAP=256`
- 单报告

## 4.3 配对表

- 吞 press → 吞 release
- 物理键码，幂等
- 右 Shift 优先于通用配对

## 4.4 修饰影子

- 物理修饰（`KC_LCTL..KC_RGUI`）
- LM 层修饰（`QK_LAYER_MOD` 低 4 位）

## 4.5 插入录制

- `.` 回放（D25/D26/D28）
- 插入文本 + Left 补偿

---

# 第五节 Caps 方案（待定）

| 方案 | F1-F12 | 其余键 | 结论 |
|---|---|---|---|
| `LT(11, KC_LCTL)` | ✅ 不带 Ctrl | ❌ 没 Ctrl | 部分 |
| `LM(11, MOD_LCTL)` | ❌ Ctrl+F1 | ✅ Ctrl+键 | 部分 |
| **状态机** | ✅ | ✅ | **完整** |

---

# 第六节 工程规范

| 规则 | 内容 |
|---|---|
| 文档先行 | 改代码前先改文档 |
| TDD | 每条测试先红后绿 |
| 帧感知 | host_frame 模型 |
| 变异门禁 | 关键断言必须非空转 |
| 键码预算 | `EMIT_CAP=256` |
| 验收基线 | 门禁全绿 + 功能套件 |

---

# 第七节 历史

| 版本 | 内容 |
|---|---|
| V1.0 | 初始引擎 |
| V2.x | Esc/Caps/右 Shift 变更 |
| 2026-09 | 全面审查（D-*/A-*） |
| 2026-12 | 层化重构（进行中） |
