# 项目说明

本项目用于qmk开源键盘增加vim功能和规范fn层快捷键  

包含：①vim切换功能+多qmk层定义+基础引擎 ②fn层规范 ③模拟鼠标模式qmk层定义

## 功能分类（定义）

```plaintext
qmk-vim-fn
│
├── ① VIM
│    │
│    ├── 1. 模式切换
│    │    ├── ESC ──────── Insert ↔ Normal（4 路径 + 3s 宽限）
│    │    ├── CAPS ─────── Caps = Ctrl
│    │    └── 灯光 ─────── RGB 状态指示（7 态）
│    │
│    ├── 2. 层定义（8 层）
│    │    │
│    │    ├── 普通（NORMAL）
│    │    │    ├── 切层 ────── v→VISUAL、g→NORMAL_G
│    │    │    ├── 字母成键 ── h/j/k/l→箭头、0/^→Home、$→End、x→Del、X→Bspc
│    │    │    ├── 层键码 ──── i/a/o/p/u/J/s/S/C/D/Y/w/b/e/G→VIM_*
│    │    │    ├── 其他字母 ── 吞掉
│    │    │    └── 修饰符 ──── Shift→SHIFT、Ctrl→CTRL、Alt/GUI→按住期间后续按键全部透传（如 Alt+1）、数字1-9→计数
│    │    │
│    │    ├── 普通的 G（NORMAL_G）【目的：g 前缀用层实现】
│    │    │    ├── g ────────→ VIM_GG（Ctrl+Home）
│    │    │    └── 回退 ───── 超时 / 非 g 键回 NORMAL
│    │    │
│    │    ├── 普通的 SHIFT（NORMAL_SHIFT）【目的：把 VIM 普通层的大写单字母指令用层实现】
│    │    │    ├── 白名单 ─── 仅 d/c/y 有效，其他键吞掉
│    │    │    ├── V ────────→ 进入可视行模式（VISUAL_LINE）
│    │    │    └── 回退 ───── 松开 Shift 回 NORMAL
│    │    │
│    │    ├── 普通的 CTRL（NORMAL_CTRL）【目的：把 VIM 的 Ctrl 单字母指令用层实现】
│    │    │    ├── 特殊 ───── 仅 f = Ctrl+F、b = Ctrl+B
│    │    │    ├── 其他 ───── 透传
│    │    │    └── 回退 ───── 松开 Ctrl 回 NORMAL
│    │    │
│    │    ├── 可视模式（VISUAL）
│    │    │    ├── 进入 ───── v
│    │    │    └── 回退 ───── Esc / d/c/y 执行后回 NORMAL
│    │    │
│    │    ├── 可视行模式（VISUAL_LINE）
│    │    │    ├── 进入 ───── V（SHIFT 层进入）
│    │    │    └── 回退 ───── Esc / d/c/y 执行后回 NORMAL
│    │    │
│    │    ├── 可视 SHIFT（VISUAL_SHIFT）【目的：可视模式下的大写单字母指令用层实现】
│    │    │    ├── 白名单 ─── 仅 D/C/Y 有效，其他键吞掉
│    │    │    └── 回退 ───── 松开 Shift 回 VISUAL
│    │    │
│    │    └── 可视行 SHIFT（VISUAL_LINE_SHIFT）【目的：可视行模式下的大写单字母指令用层实现】
│    │         ├── 白名单 ─── 仅 D/C/Y 有效，其他键吞掉
│    │         └── 回退 ───── 松开 Shift 回 VISUAL_LINE
│    │
│    ├── 3. VIM 引擎
│    │    ├── operator ── d/c/y + 目标
│    │    └── count ──── 计数
│    │
│    └── 4. 局限性
│         ├── 文本对象 ───── iw / aw / i"（需读文本）
│         ├── 搜索/查找 ─── / ? n N f t * # %（需读文本）
│         ├── 宏/寄存器 ─── @ / " / Ctrl+R
│         ├── 替换模式 ──── R
│         ├── 跳转 ──────── NG
│         ├── 段落移动 ──── {}
│         └── 屏幕行 ────── gj / gk / gJ
│
├── ② fn 层规范【前提：键盘自身无占用】
│    ├── F1-F12 ─────── Fn+1..0 = F1-F10；Fn+- / = = F11 / F12
│    ├── 音量 ───────── Fn+← / → = 音量【强制覆盖】
│    ├── 电量 ───────── Fn+Space = 电量
│    ├── 蓝牙/无线 ───── Fn+Q/W/E/R = BLE1/2/3、2.4G
│    └── VIM_TOGGLE ─── Caps 位置
│
└── ③ 鼠标模式
     ├── 方向 ───────── h/j/k/l、原生 ↑↓←→ → KC_MS_*（都是鼠标）
     ├── 按键 ───────── Space → 左键、Enter → 右键
     └── 进出 ───────── 右 Alt 短按 / TO(7) 进出
```

---

# 一、VIM

## 1. 模式切换

### 1.1 ESC

**4 条路径**：

```
                    ┌──────────────────────────────┐
              ┌─────┤ Insert（非宽限）              ├──→ Normal（不发 Esc）
              │     └──────────────────────────────┘
              │     ┌──────────────────────────────┐
              ├─────┤ Insert（3s 宽限内）            ├──→ 真 Esc，留 Insert
              │     └──────────────────────────────┘
              │     ┌──────────────────────────────┐
   Esc ───────┼─────┤ Normal（空闲）                 ├──→ 真 Esc，进 Insert（开 3s 窗）
              │     └──────────────────────────────┘
              │     ┌──────────────────────────────┐
              ├─────┤ Visual / Visual-Line          ├──→ 退选区回 Normal（补发 1 Esc）
              │     └──────────────────────────────┘
              │     ┌──────────────────────────────┐
              └─────┤ pending（如 d 后）            ├──→ 仅取消 pending
                    └──────────────────────────────┘
```

**Esc 宽限（3s）**：

```
  Normal 空闲按 Esc
       │
       ├── 开 3s 窗口
       │
       ▼
  窗口内再按 Esc ──→ 真 Esc（重置计时）
  窗口过期后      ──→ 进 Insert
```

**规则**：
- 宽限**只**由「Normal 空闲按 Esc 回 Insert」开启
- 其余进 Insert 的路径（开机、`Caps` 开、`i/a/o`）**没有**宽限
- 模式切换**丢弃** pending（`d` 后切模式，`w` 不会变成 `dw`）

### 1.2 CAPS

```
  Caps
   │
   ├── 单击 ────→ Caps = Ctrl（按下发左 Ctrl，松开释放）
   │
   └── Fn + Caps ─→ VIM_TOGGLE ──→ 开关 vim
```

**Caps = Ctrl**：
- 按住 Caps 期间发左 Ctrl
- 松开即释放
- 与其他键组合 = Ctrl+键（如 Caps+C = Ctrl+C）

**Fn + Caps**：
- 开关 vim
- 开启 = 从 Insert 起
- 关闭 = 禁用 vim（恢复普通键盘）

### 1.3 灯光

```
  7 态颜色
   │
   ├── 绿   ── Insert
   ├── 橙   ── Insert（Normal --Esc--> Insert 后 3s 内）【强制覆盖】
   ├── 蓝   ── Normal（空闲）
   ├── 黄   ── Normal + pending
   ├── 紫   ── Visual（v）
   ├── 洋红 ── Visual-Line（V）
   ├── 青   ── 鼠标模式
   └── 红   ── vim 关闭
```

**规则**：
- pending 黄**不覆盖** Visual / Visual-Line
- 橙**只**由「Normal 空闲 Esc 回 Insert」开启（3s）
- 其余进 Insert 的路径**不亮橙**
- 32 位 timer（避免 65.5s 回绕）

## 2. 层定义

### 2.1 普通（NORMAL）

```
  NORMAL 层
   │
   ├── 1. 切层
   │    ├── v ────────→ 进入 VISUAL
   │    └── g ────────→ 进入 NORMAL_G 层
   │
   ├── 2. 字母成单个键（层映射，QMK 原生）
   │    ├── h j k l ──→ ← ↓ ↑ →
   │    ├── 0 ────────→ Home（KC_HOME）
   │    ├── ^ ────────→ Home（KC_HOME）
   │    ├── $ ────────→ End（KC_END）
   │    ├── x ────────→ Delete（KC_DEL）
   │    └── X ────────→ Backspace（KC_BSPC）
   │
   ├── 3. 字母成单个层键码
   │    │
   │    ├── 3a. 层键码（直接处理）
   │    │    ├── i → VIM_I    a → VIM_A    o → VIM_O
   │    │    ├── p → VIM_P    u → VIM_U    J → VIM_J
   │    │    ├── s/S/C/D/Y → VIM_S/S_UPPER/C_UPPER/D_UPPER/Y_UPPER
   │    │    ├── w/b/e → VIM_W/B/E（单键发 Ctrl+箭头；有 pending 时交引擎当目标）
   │    │    └── G → VIM_G（单键发 Ctrl+End）
   │    │
   │    └── 3b. 引擎键（状态机处理）
   │         ├── operator ── d → VIM_D    c → VIM_C    y → VIM_Y
   │         ├── count ───── 数字 1-9
   │         └── repeat ──── . → VIM_DOT
   │
   ├── 4. 其他字母
   │    └── 不在上表的字母 ──→ 吞掉（不发宿主）
   │
   ├── 5. 修饰符情况
   │    ├── Shift ────→ 进入 NORMAL_SHIFT 层
   │    ├── Ctrl ─────→ 进入 NORMAL_CTRL 层
   │    └── Alt/GUI ──→ 按住期间后续按键全部透传（如 Alt+1 → 宿主 Alt+1）
```

**触发**：`TO(5)`

### 2.2 普通的 SHIFT（NORMAL_SHIFT）

【目的：把 VIM 普通层的大写单字母指令用层实现】

```
  NORMAL_SHIFT 层（Shift 已按住，按的是字母键）
   │
   ├── 1. 切层
   │    └── v ────────→ 进入 VISUAL_LINE（Shift+v = V）
   │
   ├── 2. 字母成单个键
   │    └── （无）
   │
   ├── 3. 字母成单个层键码
   │    ├── d → VIM_D_UPPER ──→ D（删到行尾）
   │    ├── c → VIM_C_UPPER ──→ C（改到行尾）
   │    └── y → VIM_Y_UPPER ──→ Y（复制行）
   │
   ├── 4. 其他字母
   │    └── 白名单外一律吞掉（不发宿主）
   │
   └── 5. 修饰符情况
        └── 回退：松开 Shift 回 NORMAL
```

**触发**：`LM(8, MOD_LSFT)`（按住 Shift，层 + 真实 Shift）

### 2.3 普通的 CTRL（NORMAL_CTRL）

【目的：把 VIM 的 Ctrl 单字母指令用层实现】

```
  NORMAL_CTRL 层
   │
   ├── 1. 切层
   │    └── （无）
   │
   ├── 2. 字母成单个键
   │    └── （无）
   │
   ├── 3. 字母成单个层键码
   │    ├── f → VIM_CTRL_F ──→ Ctrl+F（PageDown）
   │    └── b → VIM_CTRL_B ──→ Ctrl+B（PageUp）
   │
   ├── 4. 其他字母
   │    └── 透传
   │
   └── 5. 修饰符情况
        └── 回退：松开 Ctrl 回 NORMAL
```

**触发**：`LM(10, MOD_LCTL)`（按住 Ctrl，层 + 真实 Ctrl）

### 2.4 可视模式（VISUAL）

```
  VISUAL 层
   │
   ├── 1. 切层
   │    ├── V ────────→ 切到 VISUAL_LINE
   │    └── Esc ──────→ 回 NORMAL
   │
   ├── 2. 字母成单个键
   │    ├── h j k l ──→ S(←) S(↓) S(↑) S(→)（扩选区）
   │    ├── w e ──────→ Ctrl+Shift+→
   │    ├── b ────────→ Ctrl+Shift+←
   │    ├── 0 ^ $ ────→ Shift+Home / Shift+End
   │    └── gg G ─────→ Ctrl+Shift+Home / Ctrl+Shift+End
   │
   ├── 3. 字母成单个层键码
   │    ├── d x ──────→ Ctrl+X（删除选区）
   │    ├── y ────────→ Ctrl+C + Esc（复制）
   │    ├── c s ──────→ Ctrl+X + INSERT（修改）
   │    └── p ────────→ Ctrl+V（粘贴覆盖）
   │
   ├── 4. 其他字母
   │    └── 吞掉（非法键，留在 VISUAL）
   │
   └── 5. 修饰符情况
        ├── Shift ────→ 进入 VISUAL_SHIFT 层
        └── 动作后回退：d/x/y/p → NORMAL；c/s → INSERT
```

**进入**：`v`（NORMAL 层）

### 2.5 可视行模式（VISUAL_LINE）

```
  VISUAL_LINE 层
   │
   ├── 1. 切层
   │    ├── v ────────→ 切回 VISUAL
   │    └── Esc ──────→ 回 NORMAL
   │
   ├── 2. 字母成单个键
   │    ├── h l 0 ^ $ ──→ 不发键（行范围不变，吞）
   │    ├── j k ────────→ Shift+↓ / Shift+↑（整行扩展）
   │    ├── w e ────────→ Shift+↓（下一行）
   │    ├── b ──────────→ Shift+↑（上一行）
   │    └── gg G ───────→ Ctrl+Shift+Home / End
   │
   ├── 3. 字母成单个层键码
   │    ├── d x ──────→ Ctrl+X（删整行）
   │    ├── y ────────→ Ctrl+C + Esc（复制整行）
   │    ├── c s ──────→ Ctrl+X + INSERT（改整行，留空行）
   │    └── p ────────→ Ctrl+V（粘贴覆盖）
   │
   ├── 4. 其他字母
   │    └── 吞掉（非法键，留在 VISUAL_LINE）
   │
   └── 5. 修饰符情况
        ├── Shift ────→ 进入 VISUAL_LINE_SHIFT 层
        └── 动作后回退：d/x/y/p → NORMAL；c/s → INSERT
```

**进入**：`V`（NORMAL_SHIFT 层）

**关键差异**（VISUAL vs VISUAL_LINE）：

```
                VISUAL（字符）          VISUAL_LINE（行）
  h/l           Shift+←/→             不发键（行范围不变）
  0/^/$         Shift+Home/End        不发键（行范围不变）
  w/e           Ctrl+Shift+→          Shift+↓
  b             Ctrl+Shift+←          Shift+↑
  j/k           Shift+↓/↑             Shift+↓/↑（整行）
  gg/G          Ctrl+Shift+Home/End   Ctrl+Shift+Home/End
  v/V           切换                  切换
```

**行选动作**：
- `V y` = linewise 寄存器（含 `\n`）
- `V d` = 真正删整行
- `V c` ≡ `V s`（删整行、留空行、进 INSERT）

### 2.6 可视 SHIFT（VISUAL_SHIFT）

【目的：可视模式下的大写单字母指令用层实现】

```
  VISUAL_SHIFT 层
   │
   ├── 1. 切层
   │    └── （无）
   │
   ├── 2. 字母成单个键
   │    └── （无）
   │
   ├── 3. 字母成单个层键码
   │    ├── d → VIM_D_UPPER ──→ D（删选区到行尾）
   │    ├── c → VIM_C_UPPER ──→ C（改到行尾）
   │    └── y → VIM_Y_UPPER ──→ Y（复制行）
   │
   ├── 4. 其他字母
   │    └── 白名单外一律吞掉
   │
   └── 5. 修饰符情况
        └── 回退：松开 Shift 回 VISUAL
```

### 2.7 可视行 SHIFT（VISUAL_LINE_SHIFT）

【目的：可视行模式下的大写单字母指令用层实现】

```
  VISUAL_LINE_SHIFT 层
   │
   ├── 1. 切层
   │    └── （无）
   │
   ├── 2. 字母成单个键
   │    └── （无）
   │
   ├── 3. 字母成单个层键码
   │    ├── d → VIM_D_UPPER ──→ D（删整行）
   │    ├── c → VIM_C_UPPER ──→ C（改整行）
   │    └── y → VIM_Y_UPPER ──→ Y（复制整行）
   │
   ├── 4. 其他字母
   │    └── 白名单外一律吞掉
   │
   └── 5. 修饰符情况
        └── 回退：松开 Shift 回 VISUAL_LINE
```

### 2.8 普通的 G（NORMAL_G）

【目的：g 前缀用层实现】

```
  NORMAL_G 层
   │
   ├── 1. 切层
   │    └── （无）
   │
   ├── 2. 字母成单个键
   │    └── （无）
   │
   ├── 3. 字母成单个层键码
   │    └── g → VIM_GG ──→ Ctrl+Home（文档首）
   │
   ├── 4. 其他字母
   │    └── 吞掉
   │
   └── 5. 修饰符情况
        └── 回退：超时 / 非 g 键回 NORMAL
```

**进入**：NORMAL 层按 `g`

## 3. VIM 引擎

### 3.1 operator（操作符）

```
  d / c / y
   │
   ├── 后接目标 ──→ w b e 0 $ G gg j k l
   │
   └── 自叠 ──────→ dd / cc / yy
```

**命令表**：
- `dw`（删词）、`d$`（删到行尾）、`d0`（删到行首）、`dG`（删到文件尾）
- `cw`（改词）、`cc`（改行）、`C`（改到行尾）
- `yy`（复制行）、`Y`（复制行）

### 3.2 count（计数）

```
  单数字 + 命令
   │
   ├── 3j ──────→ 下移 3 行
   ├── 3dd ─────→ 删 3 行
   ├── 3w ──────→ 移到第 3 个词首
   └── 9j ─────→ 下移 9 行
```

**规则**：
- 单数字（1-9）
- 后按覆盖（不累积、不乘积）
- `G`/`gg` 丢计数

## 4. 局限性

```
  ✗ 文本对象 ───── iw / aw / i"（需读文本）
  ✗ 搜索/查找 ─── / ? n N f t * # %（需读文本）
  ✗ 宏/寄存器 ─── @ / " / Ctrl+R
  ✗ 替换模式 ──── R
  ✗ 跳转 ──────── NG
  ✗ 段落移动 ──── {}
  ✗ 屏幕行 ────── gj / gk / gJ
```

**原因**：键盘只能发键码，无法读取缓冲区内容。

**其余非 vim 键码一律原样透传。**

---

# 二、fn 层规范

**前提**：键盘自身无占用（Fn 层空闲）。

## 2.1 F1-F12

```
  Fn + 1..0  ──→ F1-F10
  Fn + -     ──→ F11
  Fn + =     ──→ F12
```

## 2.2 音量【强制覆盖】

```
  Fn + ←  ──→ 音量-
  Fn + →  ──→ 音量+
```

**强制覆盖**：即使键盘原有其他功能，也强制用这个映射。

## 2.3 电量

```
  Fn + Space ──→ 电量显示
```

## 2.4 蓝牙/无线

```
  Fn + Q ──→ BLE1
  Fn + W ──→ BLE2
  Fn + E ──→ BLE3
  Fn + R ──→ 2.4G
```

## 2.5 VIM_TOGGLE

```
  Fn + Caps ──→ VIM_TOGGLE ──→ 开关 vim
```

**规范**：
1. Fn 层**必须**有 `VIM_TOGGLE`（Caps 位置）
2. F1-F12 在数字行
3. 音量强制在方向左右
4. Mac / Win 两个 Fn 层内容一致
5. Fn 层未定义的键（含修饰键）一律吞键
6. 层键（MO/LT/LM/TT/OSL）豁免放行

---

# 三、鼠标模式

## 3.1 方向

```
  鼠标模式（层 7）
   │
   └── h j k l、原生 ↑↓←→ ──→ KC_MS_*（都是鼠标）
```

## 3.2 按键

```
  Space ──→ KC_MS_BTN1（左键）
  Enter ──→ KC_MS_BTN2（右键）
```

## 3.3 进出

```
  进入
   │
   ├── 右 Alt 短按（< 200ms）──→ 进鼠标模式
   │
   └── TO(7) ─────────────→ 进层

  退出
   │
   ├── 右 Alt 短按 ──→ 出（回原模式）
   ├── TO(0) ────────→ BASE
   └── TO(5) ────────→ NORMAL
```

## 3.4 退出规则

```
  Shift（左/右）      ──→ 不退出（供 Shift+J/K 滚轮）
  Ctrl/Alt/Gui        ──→ 按下即退出（自动松开鼠标键，回原模式）
  其它任意非修饰键    ──→ 立即退出（自动松开，回原模式）
```

---

# 附录 A：RGB 状态

详见 §一.1.3。7 态：
- 绿（Insert）
- 橙（回到打字 3s）
- 蓝（Normal）
- 黄（pending）
- 紫（Visual）
- 洋红（Visual-Line）
- 青（mouse）
- 红（off）
