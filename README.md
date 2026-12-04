# 项目说明

本项目用于qmk开源键盘增加vim功能和规范fn层快捷键  

包含：①vim切换功能+多qmk层定义+单数字计数 ②fn层规范 ③模拟鼠标模式qmk层定义

## 这份文档讲什么

```
  这是什么   把一块 QMK 固件键盘，改成像 Vim 那样操作的键盘：
             h/j/k/l 移动、dd 删行、v 选中、Esc 切模式，还有 fn 层与鼠标模式。
             改造全在键盘里，不需要装任何电脑软件。

  给谁看     只想用键盘 → 看第一 ~ 三章（怎么按、什么效果）
             要改代码   → 再加第四章（内部怎么实现）
             要提测/发布 → 第五章

  怎么用上   刷带 vim 的固件 → 开机即 Insert（vim 默认开启），直接打字
             想回到普通键盘：按 Fn+Caps 关掉
```

## 术语小抄（第一次看先扫一遍）

```
  层            一整套按键映射表。同一颗键在不同层干不同的事：平时是 h，Vim 层是"左移"。
                模式层切换 = 整张模式表换掉（TO 互斥）；修饰层可叠在模式层上。
  模式          层的使用者视角：现在是 Insert（打字）/ Normal（命令）/ Visual（选中）。
  TO(层)        切到那一层，其它层全关（模式层用）。
  LM(层,修饰)   按住时临时开层，并且真的按住那个修饰键；松手自动回去。
                8 层方案没有修饰层（Shift/Ctrl 由 get_mods() 判）；此条只解释 LM 的概念。
  KC_TRNS       这一格不接管，交给下一层（"透明"）。
  KC_NO         这一格吞掉，什么都不发（"空"）。
  吞掉          按键被固件吃掉，电脑收不到。
  透传          原样发给电脑。
  宿主          被键盘控制的那台电脑。
  宽限期        3 秒保护期：Normal 按 Esc 回到 Insert 后 3 秒内再按 Esc，仍然发真 Esc。
  影子          固件自己记的一份「物理上还按着哪些修饰键」的按压记录（**主判断来源**）。
                原厂 Fn（myfn）会吞修饰、get_mods() 可能为 0，所以 Shift/Ctrl/Alt/GUI 判定一律读影子
                （vim_glue_mods()，§4.3）；get_mods() 只做发键前隔离/恢复，判定不与它交叉校验。同一次 matrix scan
                内的修饰竞态另读物理 raw matrix 补判（§4.3a）。
  glue          （本项目自造词）固件里把「一条 Vim 命令」翻译成一串真实按键的那段代码，
                下文也叫「执行层」，不是 QMK 官方概念。
  执行表        glue 里那张「键码 → 要发的按键序列」的表。
  pending       已按了数字、还没按命令的状态（如按了 3 还没按 j）。
  零帧          一个键都不发（连空报告都不发）。
```

## 目录

```
  功能分类（定义）────────── 全项目一览树

  一、VIM
    ├── 1. 模式切换 ─────── ESC / CAPS / 灯光
    ├── 2. 层定义 ───────── 8 层定稿（§2.0.0；历史编号见 §2.0.0a）
    ├── 3. 执行层 ───────── 层映射专用键码 + glue 查表；数字直传
    └── 3.4 参考 ────────── 鼠标模式速查、Caps/RGB、不提供的功能

  二、fn 层规范 ──────────── 底排约定 / 基础规则 / 硬件前提 / 键位 / 处理顺序
  三、鼠标模式 ──────────── 进出 / 键位 / 滚轮 / 退出规则
  四、技术设计 ──────────── 命令怎么变按键 / 消费栈 / 修饰影子 / 归一化 / 键码表 / 多行
  五、工程规范 ──────────── 文档先行 / 验收基线 / 测试规则 / 开发流程 / 发布与当前状态
```

## 功能分类（定义）

```plaintext
qmk-vim-fn
│
├── ① VIM
│    │
│    ├── 1. 模式切换
│    │    ├── ESC ──────── Esc 判定 6 条 + 3s 宽限（另有 Shift+Esc / Fn+Esc）
│    │    ├── CAPS ─────── Caps = Ctrl
│    │    └── 灯光 ─────── RGB 状态指示（8 色）
│    │
│    ├── 2. 层定义（8 层定稿，见 §2.0.0）
│    │    │
│    │    ├── 普通（NORMAL）
│    │    │    ├── 切层 ────── v→VISUAL、g→g_pending（V→VLINE 在 Shift 大写分支；旧 g 层已删除）
│    │    │    ├── 移动键 ──── h/j/k/l→箭头、w/b/e→Ctrl+方向、0→VIM_0（Home，近似）
│    │    │    ├── 层键码 ──── i/a/o/p/u/s/x→VIM_*（x 见 VIM_X）
│    │    │    │             （J/X/W/B/E/P/I/A/O/D/C/Y/S/G/$/^/=/V/>/< 是 Shift 组合，
│    │    │    │               由 get_mods() 运行时判，见 §2.0.0 §五；旧 SHIFT 层已删除）
│    │    │    │             （d/c/y/>/< → 各进对应操作符层；1-9→glue 记录计数）
│    │    │    ├── 其他按键 ── 字母/符号吞掉（例外：Bksp/Space/-/Shift+=// 见 §3.4.2；Enter/Tab/F 区/媒体键透传）；Esc→VIM_ESC（§1.1）
│    │    │    └── 修饰符 ──── Shift/Ctrl 用 get_mods() 判，Alt/GUI 读影子 vim_glue_mods()；
│    │    │                   都不占层（旧 normal_shift / normal_ctrl 层已删除）
│    │    │
│    │    ├── 可视 G（旧 VISUAL_G 层，已删除：g_pending 变量）
│    │    │    ├── g ────────→ gg（Ctrl+Shift+Home，扩选到文档首）
│    │    │    └── 回退 ───── 非 g 键立即回 VISUAL（无超时）
│    │    │
│    │    ├── 可视行 G（旧 VLINE_G 层，已删除：g_pending 变量）
│    │    │    ├── g ────────→ gg（Ctrl+Shift+Home，扩选到文档首）
│    │    │    └── 回退 ───── 非 g 键立即回 VISUAL_LINE（无超时）
│    │    │
│    │    ├── 普通的 G（normal_g 层）【目的：g 前缀用层实现】
│    │    │    ├── g ────────→ VIM_GG（Ctrl+Home）
│    │    │    └── 回退 ───── 非 g 键立即回 NORMAL（无超时）
│    │    │
│    │    ├── 普通的 SHIFT【历史层 17/18 已删除：Shift 由 get_mods() 运行时判】
│    │    │    ├── 白名单 ─── d/c/y/w/b/e/s/j/g/x/p/i/a/o + v/./, += + 4/6（按物理位置）；= → 下一行行首（§2.2）
│    │    │    ├── 右 Shift 数字 → F 区（**任何模式**都先按物理位置判：右 Shift+1..0/-/= → F1..F12，§2.9）
│    │    │    ├── 同 scan 兜底 ─ 左右 Shift 与目标键落在同一次 matrix scan 时读物理 raw matrix 补判（§4.3a）
│    │    │    ├── V ────────→ 进入可视行模式（VISUAL_LINE）
│    │    │    └── 回退 ───── 松开 Shift 回 NORMAL
│    │    │
│    │    ├── 普通的 CTRL【历史层 19 已删除：Ctrl 由 get_mods() 运行时判】
│    │    │    ├── 特殊 ───── f → VIM_CTRL_F、b → VIM_CTRL_B（glue 清 Ctrl 后发 PgDn/PgUp）
│    │    │    ├── 数字 ───── Ctrl+1..0/-/= 直接发宿主 chord（Ctrl+数字），**放弃计数**
│    │    │    ├── 其他 ───── 透传（显式写 BASE 值；仅无方向键键盘 h/j/k/l 仍作方向键）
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
│    │    ├── 可视 SHIFT【历史层 26 已删除：Shift 由 get_mods() 运行时判】
│    │    │    ├── 白名单 ─── d/c/y/g/v + 4/6（$ ^），其他键吞掉
│    │    │    ├── Shift+D/C ─→ 只作用当前选区（删/改选区），不当普通层的大写 D/C
│    │    │    ├── 同 scan 兜底 ─ Shift 与目标键同一次扫描时读物理 raw matrix 补判（§4.3a）
│    │    │    └── 回退 ───── 松开 Shift 回 VISUAL
│    │    │
│    │    └── 行选 SHIFT【历史层 29 已删除：Shift 由 get_mods() 运行时判】
│    │         ├── 白名单 ─── d/c/y/g/v + 4/6（行选下 4/6 不变、不发键），其他键吞掉
│    │         ├── Shift+D/C ─→ 只作用当前选区（删/改整行），不当普通层的大写 D/C
│    │         └── 同 scan 兜底 ─ 与 VISUAL_SHIFT 相同，读物理 raw matrix 补判（§4.3a）
│    │         └── 回退 ───── 松开 Shift 回 VISUAL_LINE
│    │
│    ├── 3. 执行层（层 + glue）
│    │    ├── operator ── d/c/y + 目标
│    │    ├── count ──── 计数
│    │
│    └── 4. 做不到的功能（键盘看不见屏幕；凡需读文本/视口或依赖具体编辑器行为的都不行）
│         ├── 文本对象 ───── iw / aw / i"（需读文本）
│         ├── 搜索/查找 ─── ? n N f t m * # % 与反引号/单引号跳转（`/` 只发 Ctrl+F，不做搜索）
│         ├── 宏/寄存器 ─── @ / " / Ctrl+R
│         ├── 替换模式 ──── R
│         ├── 跳转 ──────── N（搜索下一个）/ 计数+G（G 已提供：文档末，见 §2.0.0 §五）
│         ├── 命令行/分屏 ─ : （`.` 点重复**不支持**，见 §3.4.4）
│         ├── 段落移动 ──── {}
│         └── 屏幕行 ────── gj / gk / gJ
│
├── ② fn 层规范【原厂 Fn 不动，本项目只加 ENHANCED_FN(15) 覆盖层】
│    ├── 覆盖键 ─────── Fn+←/→ = 音量减/加；Fn+↑/↓ = 亮度加/减（覆盖原厂 RGB）
│    ├── VIM_TOGGLE ─── Fn+Caps（写在 15 层）
│    ├── 逃生键 ─────── H/V/M（方案原文；具体映射待实现承接报告细化）
│    ├── 其余 ───────── KC_TRNS 放行原厂 Fn：无线/电量/复位/休眠/侧灯/RGB/厂商码
│    └── F1-F12 ─────── 稳定入口是 右 Shift+数字（§二.6）；Fn+数字行保持原厂
│
└── ③ 鼠标模式（MOUSE 层）
     ├── 方向 ───────── h/j/k/l 与方向键 → KC_MS_* 指针移动（方向键按物理位置解析，§三.2）
     ├── 滚轮 ───────── Shift+J/K → 滚轮上下
     ├── 按键 ───────── Space → 左键（**按下即按住**，无 200ms 延迟）、Enter → 右键
     └── 进出 ───────── 底排 Alt 位短按进出
```

---

# 一、VIM

## 1. 模式切换

### 1.1 ESC

**判定表（四种基本 + 三个特殊场景）**：

```
  当前状态                      press→release 时长   结果（宿主 = 接收按键的电脑）
  ────────────────────────────────────────────────────────────────────────────
  Insert（宽限窗口外）          任意                 → Normal，宿主零帧
  Insert（宽限窗口内）          < 200ms              → 发真 Esc，留 Insert，重置窗口
  Insert（宽限窗口内）          ≥ 200ms              → Normal，宿主零帧，清窗口
  Normal（空闲）                任意                 → 发真 Esc，进 Insert，开 3s 窗
  Visual / Visual-Line          任意                 → 退选区回 Normal，补发恰好 1 个 Esc
  Insert/Normal + Ctrl/Alt/GUI  任意                 → 宿主和弦：**保留**修饰发 1 个 Esc
                                                        （宿主收到 Ctrl+Esc 等）；Insert 留 Insert、
                                                        Normal 留 Normal 并丢弃未完成命令
  操作符/前缀层内（D_OP 等）     任意                 → 退出未完成的命令回原模式；
  　　　　　　　　　　　　　　　　　　　　　　　　　　　只发 1 个 Esc：不吞、原样发给电脑（电脑收到一次 Esc）
  　　　　　　　　　　　　　　　　　　　　　　　　　　　且**不再**进入 Normal 层的空闲 Esc 判定
```

**实现**：

```
  press   ──→ 吞掉，记下时间戳与「当时所处的模式/层」
  release ──→ 按上表决定发不发键（判定只看 press→release 的时长与当时状态）
  press/release 必须成对吞，不留孤儿 release
  全程在 release 事件里完成，不依赖任何周期钩子
```

**按住 Fn 时**：Esc 完全归键盘处理（短按无功能、零帧），**不进入本节的 Esc 判定**。
**Air75 没有 Fn+Esc 3s EEPROM reset**：原厂复位是 Fn+`[` 长按 3s（`DEV_RESET`），与本节无关。

**Esc 宽限期（3 秒，grace period）**：

> 为什么要有它：Vim 用户频繁按 Esc，但很多软件 Esc 另有用途（关弹窗）。
> 插入模式按 Esc 只切模式不发键；普通模式按 Esc 发真 Esc。为「刚切回又想发真 Esc」留 3 秒宽限期。

```
  只由「Normal 空闲按 Esc 回 Insert」开启
  窗口内再按 Esc ──→ 真 Esc，并重置计时
  窗口过期后再按 ──→ 按 Insert 的规则处理（回 Normal）
  其余进 Insert 的路径（开机即 Insert、Fn+Caps 开启、`i/a/I/A/o/O`、`cc/S`、`c/s`、Visual `c/s`）都没有宽限
  （Fn+Caps 的切层在松开 Fn 之后执行，§二.4）
  （vim 默认开启，开机即 Insert——见 §1.2）
```

**两个边界**：

- 长按期间按下其它键 **不取消**判定（只认 Esc 自身 press→release 的事件时间）
- press 与 release 之间 vim 被关闭 → **丢弃本次判定**，release 仍吞掉、不发任何键

**Shift+Esc（仅 Insert）**：

```
  左 Shift + Esc ──→ ~（宿主收到 ~）
  右 Shift + Esc ──→ `（宿主收到 `，右 Shift 剥离，不发 Shift）
```

> BASE 层 Esc 位就是 `KC_ESC`，模式层是 `VIM_ESC`——**不是** `S(KC_GRV)`；写死组合码会让普通 Esc 也向宿主发 `~`。
> Shift+Esc 是**运行时**处理：Insert 下左 Shift → `tap_code16(S(KC_GRV))`（`~`）；
> 右 Shift → 先 `del_mods(MOD_RSFT)` 再发 `KC_GRV`（`` ` ``），保证右 Shift 不残留；全程不做按键快照，只看当时按住的 Shift。
> QMK 没有「`S(KC_GRV)` 遇右 Shift 自动改发 `` ` ``」的原生行为。

**按下被消费的键入栈**：松开到来时在栈里查找，命中则出栈并消费，未命中则正常放行。
（用栈，不维护按键/键码的配对表。）

### 1.2 CAPS

```
  Caps
   │
   ├── 单击 ────→ Caps = Ctrl（按下发左 Ctrl，松开释放）
   │
   └── Fn + Caps ─→ VIM_TOGGLE ──→ 开关 vim
```

**Caps = Ctrl**：
- 按住 Caps 期间发左 Ctrl；松开即释放
- 与其他键组合 = Ctrl+键（如 Caps+C = Ctrl+C）
- **范围**：Insert 与 NORMAL 下成立（NORMAL 下 `Caps+f`/`Caps+b` 由 `get_mods()` 判为 Ctrl 后走 Vim 翻页，见 §2.0.0 §五）；
  Visual / VLINE 下模式层优先，字母仍按可视命令（此时 Caps+C 是「修改选区」，不是 Ctrl+C）

**Caps Lock 不保留**：**规格（2026-12-03 已实现）**是 Caps 位移在两档都恒为 Ctrl（vim 关闭时也是 Ctrl）——承接报告 C-01
已确认的取舍，不是缺陷。
**交付状态（2026-12-03 已修）**：Mac/Win 两档 BASE 层 Caps 位均为 `KC_LCTL`，以源码为准
（`keymap.c` 层 0/2 的 Caps 位 = `KC_LCTL`；层 1/3 的 Caps 位 = `VIM_TOGGLE`），Win 档不再有 Caps Lock。

**实现约束（2026-12-03，已修）**：Caps 位在 **Mac/Win 两档 BASE 层（0/2）**都必须映射为 `KC_LCTL`，
**Win 档不得照抄原厂的 `KC_CAPS`**（Air75 原厂 Win 底排的 Caps 位就是 `KC_CAPS`）。
两档现已同为 `KC_LCTL`（2026-12-03 23:08 修复，以源码为准）。修复前的 final10 曾出现：
Mac 档 Caps=Ctrl 正确，Win 档 Caps=原生 Caps Lock——根因是层 2 的 `[3,0]` 写了 `KC_CAPS`，
宿主收到的是 Caps Lock、Caps+字母不是 Ctrl+字母；两档现在都写 `KC_LCTL`，`get_mods()` 直接可见（§2.0.0 §五），不再需要 `caps_down` 推断。

**默认状态（规格）**：vim 默认开启，开机即 Insert，不需要先按 Fn+Caps。
真机项见承接报告 §④ 的 U-14 / ESC-22。

**Fn + Caps**：
- 开关 vim
- 开启 = 从 Insert 起
- 关闭 = 禁用 vim（恢复普通键盘）
- **按住 Fn 期间**只翻转 `vim_enabled`；8 层方案下 Fn 已把 vim 模式层临时切走（§二.4），
  松开 Fn 后若有翻转，统一 `layer_move(BASE)`（开启从 Insert 起、关闭回普通键盘）

### 1.3 灯光

```
  7 种状态色 + 1 种覆盖色（橙）
   │
   ├── 绿   ── Insert
   ├── 橙   ── Insert（Normal --Esc--> Insert 后 3s 内）【强制覆盖】
   ├── 蓝   ── Normal（空闲）
   ├── 黄   ── Normal 且已按数字（按了 3 还没按命令）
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

> 以上 8 色是**推荐规范**；具体落点（哪个 LED、哪条灯带、亮度值）由各键盘的承接报告详细说明（§5.6）。

## 2. 层定义

**层是什么**：一套按键映射表。同一颗物理键，在 BASE 层打 `a`，在普通模式层可能发「左箭头」。
同一时刻只有一个**模式层**生效；修饰键（Shift/Ctrl/Alt/GUI）不占层，由运行时读取状态判定。

```
  例：按 h
    Insert（BASE 层）   ──→ 打出字母 h
    Normal（普通模式层）──→ 发左箭头（Vim 的「左移」）
    按住 Shift          ──→ get_mods() 判为 Shift，glue 走大写分支（见 2.2）
```

### 2.0.0 唯一权威层表（8 层定稿，2026-12-04）

> **2026-12-04 用户定稿：8 层方案。** 本节**整体取代**此前的 32 层表（vim 占 16-31）
> 与 16 层方案；旧编号一律视为历史，对应关系见 §2.0.0a。
> 层号、职责划分、构建配置**以本节为准**，其余章节与本节冲突时以本节为准。

#### 一、QMK 基础事实

```
  层（layer）  = layer_state | default_layer_state 的**最高置位 bit**
                 32 位位图（LAYER_STATE_32BIT），同一时刻只有最高位的层说了算
  _kb → _user  嵌套委托：键盘层 keymap.c 的 process_record_kb 先处理，
                 不得结论时 return false，落到用户层 process_record_user
  return false 吞键：process_record_user 返回 false 会短路 process_action，
                 该键不再进入 QMK 原生 action 管线（不发宿主）
```

#### 二、核心分工

**层管静态映射，glue 管组合与序列。零状态机、零 emit 队列。**

| 职责 | 归属 |
|---|---|
| 模式（NORMAL / VISUAL / VLINE / MOUSE） | 层，`TO()` 严格互斥 |
| 单键指令、h/j/k/l 方向键 | 层，原生连发 |
| 操作符 d/c/y 的目标键 | 独立操作符层（9/10/11），各放自己的键码 |
| 计数 | glue 的 `count` 变量，单数字 1-9，后按覆盖 |
| g 前缀 | `g_pending` 变量，不占层 |
| Shift / Ctrl / 右 Shift 大小写分流 | `get_mods()` 运行时判，不占层 |
| 缩进 `>>` / `<<` | `VIM_DOT` / `VIM_COMMA`，glue 读 Shift 分流 |
| 命令 → 键序列 | glue 同步成对发键，无队列、无 `wait_ms` |
| 未完成命令回退 | `VIM_PASSTHRU` + 物理位置重解析 |

#### 三、构建配置

```makefile
VIA_ENABLE = yes
LAYER_STATE_32BIT = yes
DYNAMIC_KEYMAP_LAYER_COUNT = 8    # VIA 只管 0-7
```

| 层 | 管理方式 | VIA 可见 |
|---|---|---|
| 0-7 | 动态键图（EEPROM） | ✅ |
| 8-15 | 静态编入（flash） | ❌ |
| 16-31 | 空 | ❌ |

> **为什么 8-15 静态**：VIA 的动态键图上限是 `DYNAMIC_KEYMAP_LAYER_COUNT`，EEPROM 放不下
> 更多层；vim 层是固件行为的一部分，不交给用户改键，故放 8-15 静态编入。
> `LAYER_STATE_32BIT` 仍然开启（未来扩展 + 原厂 0-4 之外的编号空间），但**本项目只定义 0-15**，
> 16-31 留空，不得再把 vim 层放到 16 以上。

> **配置约束（P2-5）**：`vim_cfg` 只约束 vim 代码；keymap 里 `TO(模式层)` 的层号必须与
> `vim_cfg` 对应字段一致（用宏/常量，避免双份硬编码）。只改 `vim_cfg` 而不同步 keymap 的
> `TO()`，模式切换就会指错层（或落到空层）。

#### 四、8 层表

| 层 | 名称 | 触发 | 承担 |
|---|---|---|---|
| 8 | NORMAL | `TO(8)` | Vim 单键；d/c/y → `TO(9/10/11)`；g → `g_pending`；`.`/`,` 放 `VIM_DOT`/`VIM_COMMA`；Fn 位写 `VIM_FN` |
| 9 | D_OP | `TO(9)` | `VIM_OP_D*` |
| 10 | C_OP | `TO(10)` | `VIM_OP_C*` |
| 11 | Y_OP | `TO(11)` | `VIM_OP_Y*` |
| 12 | VISUAL | `TO(12)` | 字符选；d/c/y 终结符；g → `g_pending`；Shift 用 `get_mods()` 判；Fn 位写 `VIM_FN` |
| 13 | VLINE | `TO(13)` | 行选；同上 |
| 14 | MOUSE | `TO(14)` | 鼠标 |
| 15 | ENHANCED_FN | `VIM_FN` | 只放 vim 特有键，其余 `KC_TRNS` 放行原厂 Fn 层 |

**原厂层（原位不动，0-7 段）**：

```
  层   名称                 说明
  ─────────────────────────────────────────────────────────────────────────────
  0    BASE (Mac)           NuPhy 原布局（Mac 档，底排 Ctrl/Opt/Cmd）
  1    FN (Mac)             原厂 Fn 层（本项目不再重定义，§二）
  2    BASE (Win)           NuPhy 原布局（Win 档，底排 Ctrl/Win/Alt）
  3    FN (Win)             原厂 Fn 层（与层 1 各自保持原厂）
  4    原厂侧灯层           Fn+M 打开（MO(4)），SIDE_* 控制侧灯
  5-7  （空）               预留；VIA 可寻址但不放功能
  ─────────────────────────────────────────────────────────────────────────────
  8-15 见上表                静态编入，VIA 不可见
  16-31（空）                不定义
```

**层序（QMK 按层号从高到低解析）**：`vim(8-15) > 原厂侧灯(4) > 原厂 Fn(1/3) > BASE(0/2)`。
**Fn 是例外**：按住 Fn 时 vim 模式层被 `layer_move` 切走，层栈变成
`ENHANCED_FN(15) > 原厂 Fn(1/3) > BASE(0/2)`（§二.4），不再需要物理位置重解析。

**层写法铁律（vim 8-15 通用，漏一条就有键不可达）**：

```
  1. Fn 键的位置写 `VIM_FN`（模式层 8/12/13/14 都要）
     → 不能写 KC_TRNS 后指望原厂 MO(fn_layer)：vim 模式下 Fn 走增强 Fn 层（§二）
     → 也不能写 KC_NO，否则 Fn 组合在 vim 模式下全失效
  2. Esc 位按下面「Esc 位统一约定」写：模式层 8-14 写 `VIM_ESC`，15 层写 `KC_TRNS`
  3. 要透传的键写 `KC_TRNS`，明确要吞的才写 `KC_NO`
     → 透传：F 区 / 媒体键 / 原厂层键（MO / LT / TO）落到 BASE
     → 吞掉：白名单外的字母与符号（§2.1「吞掉」清单）
  4. 操作符层（9/10/11）的非目标格写 `VIM_PASSTHRU`，**不能写 KC_NO**
     → 否则按键回调只拿到 KC_NO，拿不回原键，无法回退重解析

  例外（这些格是真实映射，既不是透传也不是吞）：
    1-9 计数位（VIM_1..VIM_9）、4/6 位的 $ ^、白名单内的键、
    以及 §3.4.2 在 Normal 下直接绑定的那几个键
```

> 记忆法：`KC_TRNS` = 这格不接管（继续往低层找）；`KC_NO` = 这格吞掉；
> `VIM_PASSTHRU` = 这格不接管，但请 glue 按物理位置重新识别。
> 写错不会报错，只会表现成「某个键在某个模式下没反应」或「操作符回退后键丢了」。

**Esc 位统一约定（vim 层 8-15）**：

```
  模式层（8 / 9 / 10 / 11 / 12 / 13 / 14）的 Esc 位一律写 `VIM_ESC`；
  增强 Fn 层（15）的 Esc 位写 `KC_TRNS`（Fn 按住时回原厂 Fn/BASE 的 Esc）；
  不能写 KC_NO——否则 §1.1 的判定收不到 Esc 键码，Esc 会被无声吞掉。

  收到 VIM_ESC 后按 §1.1 的判定表处理：
    NORMAL 空闲      → press 吞、release 发真 Esc 并进 Insert + 开 3s 宽限期
    Visual / VLINE   → 退选区回 NORMAL，补发恰好 1 个 Esc
    操作符（9/10/11）→ 退出未完成命令回 NORMAL，**只发这 1 个 Esc 就结束**
                       （2026-12-03 裁决；g 前缀不是层，见 §八）
```

> **「发 1 个 Esc」≠「裸 Esc」**：修饰键按下时不吞（§五）。本项目的「真 Esc」只表示
> **发 1 次 Esc 键码、不吞掉**；修饰剥不剥离按路径不同（代码现状）：
> Visual/VLINE、操作符、Normal 空闲这三条走 `send_plain_tap()`（`clear_mods()` → tap →
> `set_mods(saved)`），宿主收到裸 Esc；Ctrl/Alt/GUI+Esc 走宿主和弦路径，**保留**物理修饰。
> Normal+Shift+Esc 的最终结果由宿主决定（§1.1 的 `~`/`` ` `` 仅限 Insert）。

#### 五、修饰键与右 Shift

**Shift / Ctrl / 右 Shift 全部不占层，运行时判定**：

```c
static inline bool shift_active(void) { return (get_mods() & MOD_MASK_SHIFT) != 0; }
static inline bool ctrl_active(void)  { return (get_mods() & MOD_MASK_CTRL)  != 0; }
```

- **Shift**：`D`/`C`/`Y`/`W`/`B`/`E`/`G`/`X`/`P`/`A`/`I`/`O` 等大写命令由 `get_mods()` 判；
  需要 Shift 的符号（`$` `^` `=`）同样在 glue 里判 Shift，**不再有 NORMAL_SHIFT 层**。
- **Ctrl**：`f`/`b` 在 glue 入口判 `ctrl_active()`：按住 → 发 PageDown/PageUp；否则按普通命令处理。
  **不再有 NORMAL_CTRL 层**，也不再需要为其余 82 键显式写 BASE 值。
- **右 Shift 不占层**：透传 `KC_RSFT`；按住右 Shift 时 `get_mods()` 自然带 `MOD_RSFT`。
- **右 Shift + 数字/`-`/`=` → F 区**：`process_record_user` 入口判
  `get_mods() & MOD_MASK_RSFT`，`del_mods(MOD_RSFT)` 后 `tap_code16(KC_F1..KC_F12)`，再恢复。
  **优先级最高**，先于任何层映射与 vim 逻辑；任何模式都成立（§二.6）。

```c
/* 入口第一判：右 Shift + 数字 → F 区（任何模式） */
if (record->event.pressed && (get_mods() & MOD_MASK_RSFT)) {
    int fkey = rsft_digit_to_fkey(record->event.key);
    if (fkey) {
        uint8_t saved = get_mods();
        del_mods(MOD_MASK_RSFT);
        tap_code16(fkey);
        set_mods(saved);
        return false;                 /* 吞掉原键，F 区已发 */
    }
}
```

> 左 Shift+数字保持宿主原生行为（符号），不参与 F 区。
> 代价：右 Shift 下 4/6 不再是 `$`/`^`（发 F4/F6）；要打 `$`/`^` 用左 Shift。

#### 六、操作符层（9/10/11）

**每个操作符层只放自己的目标键码，glue 零分流**：

| 层 | w 位 | j 位 | d 位（自叠） |
|---|---|---|---|
| D_OP (9) | `VIM_OP_DW` | `VIM_OP_DJ` | `VIM_OP_DD` |
| C_OP (10) | `VIM_OP_CW` | `VIM_OP_CJ` | `VIM_OP_CC` |
| Y_OP (11) | `VIM_OP_YW` | `VIM_OP_YJ` | `VIM_OP_YY` |

- 执行完：d/y → `TO(8)`；c → `TO(BASE)`（进 INSERT）
- 非目标键 → `TO(8)`，`VIM_PASSTHRU` 按**物理位置**重解析
- **操作符之后不支持计数**：`d3w` 打不出来，只能写 `3dw`（数字位在操作符层不记 count，吞掉）
- 操作符层里 Shift 用 `get_mods()` 判：`d$` vs 数字（4 位）、`dG` vs `dgg`（g 位）

#### 七、VISUAL / VLINE（12/13）

- `d`/`c`/`y` 是**终结符**，按下即执行（不再等第二个键）
- VISUAL 没有操作符层，也没有 SHIFT 层
- Shift 用 `get_mods()` 判（`D`/`C`/`$`/`^`/`G` 等）
- `g` → `g_pending = true`，下一个 `g` 执行 `Ctrl+Shift+Home`（扩选到文档首）
- 移动键 → `VIM_VIS_*`，glue 发 `Shift+方向` / `Ctrl+Shift+方向`，按 count 重复
- 退出：`VIM_ESC` 退选区回 8；`y` 回 8；`c` 进 INSERT

#### 八、g 前缀（`g_pending` 变量，不占层）

```c
case VIM_G:
    if (get_mods() & MOD_MASK_SHIFT) { kv_g_upper(); }   /* G：Ctrl+End */
    else { g_pending = true; }
    return KV_CONSUMED;

/* 入口：任何键先看 g_pending */
if (g_pending) {
    g_pending = false;
    if (kc == VIM_G) { kv_gg(); }                        /* gg：Ctrl+Home */
    else { /* 回原模式，按物理位置重识别该键（VIM_PASSTHRU 同路径） */ }
}
```

- `g_pending` 在**切模式、Esc、命令执行后**清零
- 不占层：旧 `g_normal`(20) / `g_visual`(27) / `g_vline`(30) 三层删除
- g 之后按非 g 键：回到原模式重新识别该键（等同 `VIM_PASSTHRU` 的重解析路径）

#### 九、缩进（只做 `>>` / `<<`）

NORMAL 层 `.` 位放 `VIM_DOT`，`,` 位放 `VIM_COMMA`：

```c
case VIM_DOT:
    if (get_mods() & MOD_MASK_SHIFT) { kv_indent_gt(count ? count : 1); }
    return KV_CONSUMED;                                  /* 无 Shift 时是点重复/普通点号 */

case VIM_COMMA:
    if (get_mods() & MOD_MASK_SHIFT) { kv_indent_lt(count ? count : 1); }
    return KV_CONSUMED;
```

- **不做 `>motion`**：省掉 INDENT 层（旧 24 层删除），不需要 `indent_dir` 变量
- `>>` = Shift+`.`，`<<` = Shift+`,`；count 由 `3>>` 的 count 决定（默认 1）
- 无 Shift 的 `.` / `,` 一律吞掉（不支持点重复与反向查找，§十四），只有 Shift 分支执行缩进

#### 十、增强 Fn 层（15）

`VIM_FN` 按下时临时切层：`15 > 原厂 Fn(1/3) > BASE(0/2)`。
15 层只放 vim 要覆盖的键，其余 `KC_TRNS` 放行原厂 Fn 层。详见 **§二（fn 层规范）**。

```c
case VIM_FN:
    if (record->event.pressed) {
        saved_mode_layer = get_highest_layer(layer_state);
        layer_move(cfg_base_layer());
        layer_on(cfg_fn_layer());
        layer_on(enhanced_fn_layer);      /* 15 */
    } else {
        layer_off(enhanced_fn_layer);
        layer_off(cfg_fn_layer());
        layer_move(saved_mode_layer);
    }
    return KV_CONSUMED;
```

- 用 `layer_state_set_user` 的 `fn_temporary_switch` 标志区分「模式切换」和「Fn 临时切走」
  （前者要清 count、清 g_pending；后者不清）
- 原厂 Fn 层的厂商量子码由 QMK 原生处理，本项目不拦截

#### 十一、计数（单数字 1-9）

- `count = digit` **直接赋值**，后按覆盖，不累积、不乘积（`3d2w` 执行 2 个词）
- 清零：切模式、Esc、命令执行完；**进操作符层不清**（`3dd` 靠这个）
- 透传键（F 区 / Tab / Enter）不清；方向键归一化成 `VIM_H/J/K/L` 会消费 count
- 数字 `0`：`VIM_0` 是「行首」命令，不是计数 0（计数只有 1-9）

#### 十二、消费栈与重解析

- 按下被吞 → 物理位置压栈；松开到来 → 出栈匹配释放
- 栈里存**物理位置**（row/col），不存键码
- `VIM_PASSTHRU`：操作符/前缀层非目标键 → 切回原模式，按物理位置重解析
- **不开启 `STRICT_LAYER_RELEASE`**，不用 `process_record_nocache`

#### 十三、发键规则

- **同步成对发键**，无队列、无 `wait_ms`
- 发键前 `del_mods(get_mods())` 清物理修饰，发完恢复
- 例外：归一化方向键**保留** Ctrl/Alt/GUI，只清 Shift
- 单报告和弦；多行 Shift 选择用 `mod_on` / `mod_off`（按住 Shift 再连发 Down）

#### 十四、明确不支持

`H`/`M`/`L`、`%`、`*`/`#`、命名寄存器、宏录制 `q`、`.` 重复（作为独立功能）、
`zz`/`zt`/`zb`、`>motion`、VISUAL 的 `o`/`>`/`<`/`~`/`gv`/`:`、`d3w`/`c2w`、`12dd`
→ 对应位写 `KC_NO` 或吞掉，不假装支持。

> 说明：`<<`/`>>` 的**单行缩进**支持（§九），但 `>` 后接 motion（`>j`、`>ip`）不支持。
> 计数上限单数字（1-9），`12dd` 的两位数计数不支持。

#### 十五、迁移顺序

```
  1. 构建配置 → VIA 显示 0-7、EEPROM 不超限
  2. 建 8 层，单键搬家 → ST_IDLE 下非操作符 KV_PASSTHROUGH 单键行为不变
  3. 归一化表 + 准入查层 → dw/dh 正确
  4. 操作符层 + VIM_PASSTHRU 重解析 → dw/dd/3dw 正确
  5. VISUAL/VLINE + g_pending → v/d/y/c/gg 正确
  6. 增强 Fn 层 + 放行原厂 Fn 组合 → 全部可用
  7. 右 Shift+数字→F 区、>>/<< → 边缘键正确
  8. 全局搜 time_after32 / timer_elapsed32 → 49.7 天无溢出
```

#### 十六、和 16 层方案的对比

| | 16 层 | 8 层 |
|---|---|---|
| 左右 Shift 层 | 17/18 | 删，`get_mods()` 判 |
| NORMAL_CTRL | 19 | 删，`get_mods()` 判 |
| g 前缀层 | 20/27/30 | 删，`g_pending` 变量 |
| 缩进层 | 24 | 删，只做 `>>`/`<<` |
| 可视 Shift 层 | 26/29 | 删，`get_mods()` 判 |
| 右 Shift 层 | — | 不占层，入口判 `MOD_MASK_RSFT` |
| 增强 Fn 层 | — | 新增，放行原厂 Fn |
| VIA 隔离 | 无 | 有（VIA 管 0-7，8-15 静态） |
| 合计 | 16 | 8 |

#### 十七、一句话总纲

**8 层定稿**：`NORMAL=8 + D_OP=9 + C_OP=10 + Y_OP=11 + VISUAL=12 + VLINE=13 + MOUSE=14 + ENHANCED_FN=15`。
VIA 管 0-7，8-15 静态隔离。Shift/Ctrl/右 Shift/g/缩进全部用 `get_mods()` 和 `g_pending` 变量，不占层。
增强 Fn 层通过临时切层 `15 > 原厂Fn > BASE` 放行原厂行为，只放音量/亮度/VIM_TOGGLE/逃生键。
零状态机、零 emit 队列、同步成对发键、`VIM_PASSTHRU` 重解析回退。计数单数字后按覆盖，
操作符之后不支持计数。

### 2.0.0a 层号历史对照（2026-12-04 前的旧编号）

> §2.1–§2.10d、§三、§四里若还出现下列旧层号，**一律按本表理解**；
> 行为描述仍有效，**层号已失效**（旧编号是 32 层方案的产物，不能再写进 keymap）。
> 需要改代码时以 §2.0.0 为准。

| 旧层号 | 旧名称 | 8 层方案下的归属 |
|---|---|---|
| 16 | NORMAL | **8** NORMAL |
| 17 / 18 | NORMAL_SHIFT_L / R | 删除 → `get_mods()` 判 Shift（§五） |
| 19 | NORMAL_CTRL | 删除 → `get_mods()` 判 Ctrl（§五） |
| 20 | g_normal | 删除 → `g_pending` 变量（§八） |
| 21 | D_OP | **9** D_OP |
| 22 | C_OP | **10** C_OP |
| 23 | Y_OP | **11** Y_OP |
| 24 | INDENT | 删除 → `VIM_DOT`/`VIM_COMMA` 读 Shift（§九） |
| 25 | VISUAL | **12** VISUAL |
| 26 | VISUAL_SHIFT | 删除 → `get_mods()` 判 Shift（§七） |
| 27 | VISUAL_G | 删除 → `g_pending` 变量（§八） |
| 28 | VLINE | **13** VLINE |
| 29 | VLINE_SHIFT | 删除 → `get_mods()` 判 Shift（§七） |
| 30 | VLINE_G | 删除 → `g_pending` 变量（§八） |
| 31 | MOUSE | **14** MOUSE |
| — | （新增） | **15** ENHANCED_FN（§十 / §二） |
| 0-4 | BASE/FN/侧灯（原厂） | 不变（VIA 管 0-7） |
| 5-15 | 空/预留 | 5-7 空；8-15 改为 vim（§四） |
| 16-31 | vim 段 | **全部空置**，不再使用 |

**同时删除的旧机制**（不要在新代码里复活）：

```
  ✗ fn_reparse_process() 按物理位置重解析 Fn  → 由 ENHANCED_FN(15) 层栈取代（§二）
  ✗ vim_move_layer_or_defer 按住 Fn 推迟切层  → Fn 按住时 vim 层已被 layer_move 切走
  ✗ update_shift_layers() / update_ctrl_layer() 修饰层管线 → 无修饰层，get_mods() 直读
  ✗ NORMAL 层为 Ctrl 档显式写 82 个 BASE 值      → 无 19 层，透传即 BASE
  ✗ indent_dir 变量                              → 只做 >>/<</，方向由键位区分
  ✗ g 前缀的三套独立层                           → 单一 g_pending
```
### 2.0.1 层互斥与切层丢弃

**层互斥（QMK 原生 `TO()`）**：

```
  TO(layer) = QMK ACT_LAYER 动作
       │
       ├── 清 layer_state 所有位
       ├── 只设目标层
       └── → 天然互斥（不嵌套）

  模式层：NORMAL(8) / VISUAL(12) / VLINE(13) / MOUSE(14)
    ├── 不嵌套
    ├── 无「回退老层」概念——**鼠标模式是唯一例外**：
    │     它记住进入前的模式，退出时 layer_move 切回去（见第三章）
    └── 切到新层 = 旧层完全退出（鼠标退出也要显式切回，不能靠 TO 的副作用）
```

**没有修饰层（8 层方案的核心简化）**：

```
  Shift / Ctrl / Alt / GUI 都不占层，也不由 matrix_scan_user 刷新层位：
    shift_active() = get_mods() & MOD_MASK_SHIFT
    ctrl_active()  = get_mods() & MOD_MASK_CTRL
  同 scan 时序的兜底仍需保留：Shift/Ctrl 与目标键落在同一次 matrix scan 时，
  get_mods() 可能还看不到（或还留着旧值），凡会改变键码解析的判定
  （Shift 大小写、Ctrl+F/B、Ctrl/Alt/GUI 和弦、鼠标 Shift+J/K）按 §4.3a
  读物理 raw matrix 补判。
  旧 update_shift_layers() / update_ctrl_layer() 管线随 17/18/19/26/29 一起删除。
```

**Fn 的层栈（不是修饰层，是临时整栈切换）**：

```
  按下 VIM_FN ──→ 记 saved_mode_layer = 当前最高层
                  layer_move(BASE) → layer_on(Fn 1/3) → layer_on(15)
  松开 VIM_FN ──→ layer_off(15) → layer_off(Fn) → layer_move(saved_mode_layer)

  按下期间没有 vim 模式层，所以：
    ✗ 不存在「TO 会清掉 Fn 层」的问题（TO 根本发不出来）
    ✗ 不需要 fn_reparse_process() 按物理位置重解析
    ✗ 不需要 vim_move_layer_or_defer 推迟切层
    ✓ 原厂 Fn 层（1/3）与 15 层都按 QMK 原生层序解析：15 > Fn > BASE
    ✓ 15 层没写的键 KC_TRNS 自然落到原厂 Fn，原厂也没写再落到 BASE
  区分「模式切换」与「Fn 临时切走」用 fn_temporary_switch 标志
  （见 §二.4；前者清 count/g_pending，后者不清）。
```

**pending = 已记录但还没被消费的计数**。操作符（d/c/y）是**层**，
层一旦被切走就自然消失，不算 pending；g 前缀是 `g_pending` 变量。

```
  pending  −─→ glue 里记录的 count（VIM_1..VIM_9 而来，后按覆盖不累加）
  黄灯     −─→ Normal 且 count 已记录（RGB 见 §3.4.3）
  清零     −─→ 命令执行完 / Esc / 切模式（Normal↔Visual↔VLINE↔鼠标）/ vim 关闭
              **例外：进操作符层（D_OP/C_OP/Y_OP）不清**——3dd/3dw/3>> 靠这个
```

**切层时 count 保不保留**：

```
  保留（不清零）  进操作符层（D_OP / C_OP / Y_OP）
                  —— 3dd / 3dw / 3>> 都要求 count 跨过这一步
  清零           切到 Normal / Visual / Visual-Line / 鼠标、Esc、vim 关闭
  也不支持       操作符之后再计数（d3w）：操作符层收到数字一律吞掉
```

**切层丢弃其它状态**：模式切换（`TO()`）会丢弃未完成状态：

```
  计数（按 3 后切模式）──────→ 清零
  操作符（进了 D_OP 再切模式）→ 层被切走，等于丢弃（w 不会变 dw）
  g 前缀（g_pending=true 时切模式）→ g_pending 清零，等于丢弃
```

例：`d` → 切模式 → 回 NORMAL 按 `w`，只执行 `w`，不残留 `dw`。

**「非目标键重新识别」怎么做**（操作符层必须靠这个才能回退）：

```
  问题     QMK 交给回调的已经是「按当前层解析后的键码」，
           非目标格写 KC_NO 后，回调只拿到 KC_NO，拿不回原键是什么
  做法     非目标格不写 KC_NO，统一写一个标记键码 VIM_PASSTHRU
           glue 收到它时：
             ① 用 record->event.key 取物理位置（row/col）
             ② 切回原模式层（TO(8)）
             ③ keymap_key_to_keycode(原模式层, 位置) 重新解析这个键
             ④ 把解析结果再走一遍按键处理
  例外     数字键在**模式层**保持原有映射（VIM_1..9 → 记录 count）；
           进操作符层后按数字**吞掉**（不支持 d3w，要写 3dw）
```

**可视选区的状态**（VISUAL / VLINE 共用）：

```
  anchor   选区固定端（进入时 = 光标位置）
  cursor   活动端（随移动键变化）
  dir      方向：R（向右/向下扩）、L（向左/向上扩）
  off      行选偏移：VLINE 时记录活动端相对 anchor 的行数

  进入     anchor = cursor = 光标位置；dir = R
  h/l      字符级：cursor 左右移一格
  j/k      行级：cursor 上下移一行
  w/b/e    按词移动（字符级）/ 按行移动（行级）
  0/$/^    到行首/行尾/首个非空白（Shift 由 get_mods() 判）
  G/gg     到文档末/首（之后 off 失效，不许反向）
  动作键   先按 anchor↔cursor 把选区补齐，再执行动作，然后退出
```

### 2.1 普通（NORMAL，层 8）

> **层号阅读约定（2026-12-04）**：§2.1–§2.10d 的正文保留 32 层方案的行为描述与原键表；
> 其中出现的 16-31 是**历史层号**，8 层方案下的归属见 **§2.0.0a**。
> 标「历史层已删除」的小节（SHIFT / CTRL / G / INDENT）由 `get_mods()` / `g_pending`
> 运行时实现，不再有物理层；键表只用作「哪些键必须可达」的参考。

**本层只放「不需要 Shift」的键**；需要 Shift 的（^ $ > < J S V G）按 2.2 的运行时判定处理。
（`z` / `Z` 不再按白名单外字母吞掉：引擎提供 Z/ZZ，`ZZ` = 保存当前文件（发 `Ctrl+S`）；`.` 提供点重复。两者见下。）

```
  NORMAL 层
   │
   ├── 1. 切层
   │    ├── v ────────→ VIM_V（glue 先发「Shift+→」预选 1 字符，再切到 VISUAL 层）
   │    └── g ────────→ g_pending = true（不占层；下一键 g 执行 gg）
   │
   ├── 2. 字母成单个键（层映射，QMK 原生）
   │    ├── h j k l ──→ ← ↓ ↑ →
   │    └── 0 ────────→ VIM_0（glue 发 Home,Home 取列 0，见 §4.5b）
   │
   │    > x / X 不直接用原生码：要用 VIM_X / VIM_X_UPPER，否则 3x 无法按次数重复
   │
   ├── 3. 字母成单个层键码
   │    │
   │    ├── 3a. 单键命令
   │    │    ├── i → VIM_I    a → VIM_A    o → VIM_O
   │    │    ├── p → VIM_P    u → VIM_U    s → VIM_S
   │    │    ├── x → VIM_X（删字符，glue 按 count 重复）
   │    │    ├── w/b/e → VIM_W/B/E（单键发 Ctrl+箭头；有计数/操作符时交 glue 当目标）
   │    │    └── . / , → `VIM_DOT` / `VIM_COMMA`（无 Shift 吞掉：不做点重复/反向查找；Shift = >>/<<，见 §2.0.0 §九）
   │    │
   │    └── 3b. 前缀与计数
   │         ├── 操作符 ── d → TO(delete_op_layer)   c → TO(change_op_layer)   y → TO(yank_op_layer)
   │         └── 计数 ───── 数字 1-9 → VIM_1..VIM_9（glue 只记 count）
   │                        （右 Shift 按着时一律让位：1-9/0/-/= 发 F 区，见 §2.9；
   │                          该判定**优先于任何层映射**，也不记 count）
   │
   ├── 4. 其他按键
   │    ├── 其他字母 ──→ 吞掉（不发宿主）
   │    ├── 其他符号 ──→ 吞掉；例外是 §3.4.2 的「Normal 直接绑定表」
   │    │                （Backspace / Space / - / / / Enter / Tab / Shift+=）
   │    │                这些格在 8 层（NORMAL）里写**模式层专用码**（不是 KC_TRNS，也不经 glue 的计数）：
   │    │                  `-` → `VIMK_UP_HOME`（发 Up,Home）、`/` → `VIMK_FIND`（发 Ctrl+F）
   │    ├── Esc ───────→ VIM_ESC（press 吞、release 按 §1.1 判定，见 §2.0.0 Esc 约定）
   │    ├── 非 vim 键（F 区 / 媒体键 / 功能键）──→ 透传
   │    └── Fn 位 ─────→ VIM_FN（临时切增强 Fn 层栈 15 > 原厂 Fn > BASE，§二.4）
   │
   └── 5. 修饰符情况（Shift/Ctrl 不占层，运行时判）
        ├── Shift ────→ get_mods() 判：大写命令/符号由 glue 分流（§2.0.0 §五）
        ├── Ctrl ─────→ get_mods() 判：f/b 走 Vim 翻页；其余键透传 BASE 值（§2.3 为历史键表）
        ├── Alt ──────→ 运行时读影子 `vim_glue_mods()`：按住 Alt 时该键直接发 BASE 值
        ├── GUI ──────→ 运行时读影子 `vim_glue_mods()`：按住 GUI 时该键直接发 BASE 值
        └── h/j/k/l 例外（仅无方向键键盘）：按住 Ctrl/Alt/GUI 时仍作方向键
                        （Ctrl+h = Ctrl+←、Win+h = Win+←；见 §2.3 / §3.4.2）
                        有方向键的键盘（如 Air75）h/j/k/l 按上面的规则发 BASE 值，
                        方向键组合直接用键盘自己的物理方向键
```

> **「吞掉」与「回原模式重识别」的区别**（两种都是不发宿主，但语义不同）：
>
> ```
>   吞掉          只发生在模式层内部（NORMAL 的 q/z、Shift 组合的白名单外）
>                 含义：这个键在该模式下没有功能，直接丢弃
>   回原模式重识别  只发生在操作符层；g / 缩进不占层，用变量记等待状态，不切层
>                 含义：先 layer_move(原模式)，再把该键当新命令重新识别
>                 不能简单吞掉，否则 d 后面按个错的键会把后续输入也吃掉
> ```

> **需要 Shift 的键不在这里**：`> < J S V G $ ^` 全部按 2.2 的「Shift 运行时判定」处理（旧 17/18 层已删除），
> 本层对应物理位置（. / , / j / s / v / g / 4 / 6）按 2.2 的写法处理，不重复列。
> `z` 没有对应的 SHIFT 命令，本层直接吞掉（没有 Z 层）。

> **Fn 位必须写 `VIM_FN`**：模式层（8/12/13/14）里 Fn 那颗物理键若按「白名单外吞掉」
> 写成 `KC_NO`，Fn 组合（音量 / 亮度等）全部失效；写 `KC_TRNS` 则会被 vim 层的
> `KC_NO` 挡住、到不了 BASE 的 `MO(fn_layer)`——这就是 §2.0.0「层写法铁律」第 1 条。
> 8 层方案统一写 `VIM_FN`，由 glue 切 `15 > 原厂 Fn > BASE` 层栈（§二.4）。

**触发**：`TO(normal_layer)`

### 2.2 普通的 SHIFT（旧 NORMAL_SHIFT，17/18）【历史：层已删除，Shift 改 get_mods() 运行时判】

**本层按「物理位置」列，不按字符列**（`Shift+4` 就是位置 4）。

```
  NORMAL + Shift（get_mods() 判 Shift）
   │
   ├── 1. 切层
   │    ├── v ────────→ VIM_VLINE（先发 Home、Shift+End 选中整行，再切到 VISUAL_LINE 层）
   │    ├── . ────────→ 旧 INDENT 入口（8 层方案：VIM_DOT + Shift → kv_indent_gt，无 INDENT 层）
   │    └── , ────────→ 旧 INDENT 入口（8 层方案：VIM_COMMA + Shift → kv_indent_lt，无 INDENT 层）
   │
   ├── 2. 字母成单个键
   │    └── x → VIM_X_UPPER ──→ X（删前一字符；不能直接映射 KC_BSPC，
   │                              否则带 Shift 变前进删除）
   │
   ├── 3. 字母成单个层键码
   │    ├── d → VIM_D_UPPER ──→ D（删到行尾）
   │    ├── c → VIM_C_UPPER ──→ C（改到行尾）
   │    ├── y → VIM_Y_UPPER ──→ Y（复制行，行级）
   │    ├── s → VIM_S_UPPER ──→ S（改整行 ≡ cc；带 count N 时改 N 行 ≡ Ncc，N>1 的展开见 §4.5b）
   │    ├── w → VIM_W_UPPER ──→ W（Ctrl+→ 下一词首）
   │    ├── b → VIM_B_UPPER ──→ B（Ctrl+← 上一词首）
   │    ├── e → VIM_E_UPPER ──→ E（Ctrl+→ 词尾近似）
   │    ├── j → VIM_J_UPPER ──→ J（合并下一行）
   │    ├── g → VIM_G_UPPER ──→ G（Ctrl+End 文档末）
   │    ├── p → VIM_P_UPPER ──→ P（粘贴到光标前）
   │    ├── i → VIM_I_UPPER ──→ I（行首插入）
   │    ├── a → VIM_A_UPPER ──→ A（行尾插入）
   │    └── o → VIM_O_UPPER ──→ O（上方开行）
   │
   ├── 4. 数字与符号位（吃掉 Shift，交给 glue 清修饰后发）
   │    ├── 4 → VIM_DOLLAR ──→ $（行尾）
   │    ├── 6 → VIM_CARET  ──→ ^（行首第一个非空白）
   │    ├── = → VIM_DOWN_HOME ─→ 下一行行首（Down + Home）
   │    ├── 其余数字/符号 → KC_NO（吞掉，防漏出 !@# 等字符）
   │    ├── 右 Shift + 数字/符号 → F 区，优先于上面的映射（见 §2.9）
   │    │   代价：右 Shift 下 4/6 不再是 $ ^（发 F4/F6）；要打 $ ^ 请改用左 Shift
   │    └── 左右 Shift 只有「F 区」这一处不同，其余行为完全一致
   │
   ├── 5. 其他字母
   │    └── 白名单外一律吞掉（不发宿主）；`z` 位写 `LSFT(KC_Z)`（宿主收到大写 Z，**不是** ZZ 前缀）
   │
   └── 6. 修饰符情况
        └── 回退：松开 Shift 回 NORMAL
```

> **H/K/L 不提供**（H 需读视口、K/L 无对应命令）；`J`、`S` 提供，映射见上。
> **Z/ZZ 与 `.`：引擎已实现、Air75 层未接线（以代码为准）**：引擎有 `KV_DOT`（点重复）与
> `KV_C_Z`（第二次 Z 发 `Ctrl+S`）；但 Air75 的 NORMAL 层 `.` 位写 `KC_DOT`（宿主收到普通点号）、
> `z` 位是 `KC_NO`，Shift+z 位是 `LSFT(KC_Z)`（宿主收到大写 `Z`）。
> 因此**真机上 `ZZ` 不会保存、`.` 不会点重复**；要启用需改层映射（未做）。

**8 层方案（历史层已删除）**：不再有 SHIFT 层，也不 `layer_on/off`；Shift 按住时由 `get_mods()` 判，
由 glue 走大写/符号分支（§2.0.0 §五）。除「右 Shift + 数字位 → F 区」（§2.9）这一例外外，
左右 Shift 行为完全一致。下面的键表仅说明「Shift 按住时哪些键要可达」。

**Esc 位例外**：Shift 按住时 Esc 仍在 NORMAL 层的 `VIM_ESC` 位上，
按 Esc 后走 §1.1 的 Normal 空闲判定（真 Esc + 进 Insert + 开 3s 宽限期）——
「白名单外吞掉」不适用于 Esc。所有 vim 层的 Esc 写法见 §2.0.0「Esc 位统一约定」。

**重要**：本表所有大写/符号键码都必须在 glue 发键前清掉物理 Shift，否则 `D` 会变成 `Ctrl+Shift+X`。

### 2.3 普通的 CTRL（旧 NORMAL_CTRL，19）【历史：层已删除，Ctrl 改 get_mods() 运行时判】

```
  NORMAL_CTRL 层（Ctrl 已按住）
   │
   ├── 1. 切层
   │    └── （无）
   │
   ├── 2. 字母成单个键
   │    └── （无）
   │
   ├── 3. 字母成单个层键码
   │    ├── f ──→ VIM_CTRL_F ──→ glue 清掉按着的 Ctrl 后发 PageDown
   │    └── b ──→ VIM_CTRL_B ──→ glue 清掉按着的 Ctrl 后发 PageUp
   │
   │    > 不能直接映射 KC_PGDN：Ctrl 还按着，会变成 Ctrl+PageDown（浏览器切标签）
   │
   ├── 4. 其他键（全部透传 BASE 值，显式写；不能用 KC_TRNS——NORMAL 的 KC_NO 会挡住穿透）
   │    ├── h/j/k/l ──→ 仅无方向键键盘：KC_LEFT/DOWN/UP/RIGHT（Ctrl+h = Ctrl+←）
   │    │                 有方向键的键盘（如 Air75）：透传 BASE 值，不作方向键
   │    ├── 数字 1-9/0 ──→ 透传 BASE 数字：宿主直接收到 Ctrl+1 … Ctrl+0（**放弃计数**：
   │    │                 不记 count、不置 pending；Ctrl 档按住时计数一律失效，见 §3.3.7）
   │    └── 其余字母/符号 → 透传（同条款）
   │
   ├── 5. Esc
   │    └── KC_TRNS（穿透到 NORMAL 的 VIM_ESC，见 §2.0.0 Esc 约定）
   │
   └── 6. 修饰符情况
        └── 回退：松开 Ctrl 回 NORMAL
```

**8 层方案（历史层已删除）**：不再有 CTRL 层，也不 `update_ctrl_layer()`；
`ctrl_active() = get_mods() & MOD_MASK_CTRL` 在 glue 入口判。
Caps 位两档都写 `KC_LCTL`，按 Caps 时 `get_mods()` 直接可见 Ctrl（§2.0.0 §五）。

**Caps 恒为左 Ctrl（Mac/Win 两档强制一致）**：Caps 位在 BASE(0) 与 BASE(2) 都写 `KC_LCTL`；
2026-12-03 真机曾出现 Win 档该位为 `KC_CAPS` 的 bug，**已修**：Win BASE（层 2）Caps 位 = `KC_LCTL`、
Win Fn（层 3）Caps 位 = `VIM_TOGGLE`；若误写 `KC_CAPS`，`get_mods()` 看不到 Ctrl，Ctrl 语义全部失效。
8 层方案不再需要 `caps_down` 状态（Caps 就是物理 Ctrl）。

### 2.4 可视模式（VISUAL，层 12）


```
  VISUAL 层
   │
   ├── 1. 切层
   │    └── Esc ──────→ VIM_ESC（退选区回 NORMAL，补发 1 个 Esc；见 §1.1）
   │       （V 是 Shift+v，物理不可达，在 visual_shift 层处理，见 2.6）
   │
   ├── 2. 字母成单个键
   │    ├── h j k l ──→ VIM_VIS_H/J/K/L（glue 发 Shift+方向，按 count 重复）
   │    ├── w e ──────→ VIM_VIS_W/E（glue 发 Ctrl+Shift+→）
   │    ├── b ────────→ VIM_VIS_B（glue 发 Ctrl+Shift+←）
   │    ├── 0 ────────→ VIM_VIS_0（glue 发 Shift+Home）
   │    └── 1-9 ──────→ VIM_1..VIM_9（只记 count，供下一个移动/动作键展开）
   │       （^ $ G 需要 Shift，在 visual_shift 层处理，见 2.6）
   │
   ├── 3. 字母成单个层键码（由 glue 发序列并切层，层里不写宿主序列）
   │    ├── d x ──────→ VIM_VIS_D / VIM_VIS_X（glue 发 Ctrl+X，回 NORMAL）
   │    ├── y ────────→ VIM_VIS_Y（glue 发 Ctrl+C + Esc，回 NORMAL；
   │    │                    字符选另按条件补 Left 回位，见 §4.5b）
   │    ├── c s ──────→ VIM_VIS_C / VIM_VIS_S（glue 发 Ctrl+X，进 INSERT）
   │    └── p ────────→ VIM_VIS_P（glue 发 Ctrl+V + Esc，回 NORMAL）
   │
   │    > g ──→ g_pending = true（等 gg；旧 g_visual 层已删除，见 2.8a）
   │
   ├── 4. 其他字母
   │    └── 吞掉（非法键，留在 VISUAL，不产生 pending）
   │
   └── 5. 修饰符情况
        ├── Shift ────→ 按住 Shift 时按 2.6 的大写映射（get_mods() 判）
        └── 动作后回退：d/x/y/p → NORMAL；c/s → INSERT
```

**进入**：`v`（NORMAL 层）。进入时先发一个 `Shift+→` **预选光标下 1 个字符**（Vim 的 `v` 立即可见选区），
glue 据此记 `lo=0, hi=1, 方向=R`。

### 2.5 可视行模式（VLINE，层 13）


```
  VISUAL_LINE 层
   │
   ├── 1. 切层
   │    ├── v ────────→ 切回 VISUAL（glue 重识别为 `KV_V`；引擎补发 `Shift+→` 预选 1 字符，与 NORMAL `v` 进入同式）
   │    └── Esc ──────→ VIM_ESC（退选区回 NORMAL，补发 1 个 Esc；见 §1.1）
   │
   ├── 2. 字母成单个键
   │    ├── h l 0 ──────→ 不发键（行范围不变，吞）
   │    │   （^ $ 需要 Shift，按住 Shift 时处理，见 2.7；G 同理）
   │    ├── j k ────────→ VIM_VIS_J / VIM_VIS_K（Shift+↓/↑，按 count 重复）
   │    ├── w e ────────→ VIM_VIS_J（Shift+↓，按 count 重复）
   │    ├── b ──────────→ VIM_VIS_K（Shift+↑，按 count 重复）
   │    └── 1-9 ────────→ VIM_1..VIM_9（只记 count，供下一个移动/动作键展开）
   │
   ├── 3. 字母成单个层键码（由 glue 发序列并切层，层里不写宿主序列）
   │    ├── d x ──────→ VIM_VIS_D / VIM_VIS_X（glue 删整行，回 NORMAL）
   │    ├── y ────────→ VIM_VIS_Y（glue 复制整行 + Esc，回 NORMAL）
   │    ├── c s ──────→ VIM_VIS_C / VIM_VIS_S（glue 删整行、留空行，进 INSERT）
   │    └── p ────────→ VIM_VIS_P（glue 粘贴覆盖 + Esc，回 NORMAL）
   │
   │    > g ──→ g_pending = true（等 gg；旧 g_vline 层已删除，见 2.8b）
   │
   ├── 4. 其他字母
   │    └── 吞掉（非法键，留在 VISUAL_LINE）
   │
   └── 5. 修饰符情况
        ├── Shift ────→ 按住 Shift 时按 2.7 的大写映射（get_mods() 判）
        └── 动作后回退：d/x/y/p → NORMAL；c/s → INSERT
```

**进入**：`V`（NORMAL + Shift，见 2.2；键码 `VIM_VLINE`）。**两条进入路径的序列不一致（实现现状，功能冻结期只记录、不改码）**：
- NORMAL 的 `V`：`Home` **单次** + `Shift+End`（引擎 `enter_visual()`）；
- VISUAL 内按 `V`（VISUAL + Shift 时切 `visual_line_layer` → glue 重识别为 `KV_C_V`）：`Home` **两次** + `Shift+End`（引擎 `kv_emit_visual_line_enter()`，第二次 Home 防 smart-Home 停在首个非空白）。
单 Home 在 smart-Home 宿主上可能只从首个非空白开始选（带缩进行漏选缩进），属待解冻后修的已知项；详见 §4.5b `VIM_VLINE` 注。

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
- `V y` = linewise 寄存器（含 `\n`；**文档末行无换行时少一个换行**，见 §3.3.9 已知偏差）
- `V d` = 真正删整行
- `V c` ≡ `V s`（删整行、留空行、进 INSERT）
- **DOWN 态（向下扩选）先 `Shift+→`** 把行尾换行纳入，再 Ctrl+X/C；UP 态不补（会多选一行）
  ——具体序列见 §4.5b 的 `VIM_VIS_D/X/Y/C/S` 行（可视模式不再走 VIM_D_UPPER/C_UPPER）

**同 scan 兜底（VISUAL / VLINE 通用，§4.3a 强制）**：

```
  1. 进入：v / V 与紧随其后的方向键落在同一次 matrix scan 时，进入序列
    （Shift+→ 预选 1 字符 / Home+Shift+End 选整行）照发，但模式层切换与
    get_mods() 判定要按 §4.3a 读物理 raw matrix 补判
  2. Shift 重解析：Shift 与 h/j/k/l/d/c/y 同 scan 时仍要正确按 Shift 组合处理（VISUAL/VLINE；
    否则 Shift+J/K 静默变成字符移动、Shift+D 漏判成 d）
  3. Shift 松开与动作键同 scan：松开 Shift 的同一次 scan 内按 d，必须按「无 Shift」解析
  4. 缺矩阵几何的主机测试夹具退回顺序语义（§4.3a 规则 3），不得假装 raw 存在
```

### 2.6 可视 SHIFT（旧 VISUAL_SHIFT，26）【历史：层已删除，Shift 改 get_mods() 判】

> **8 层方案**：不再有 VISUAL_SHIFT 层；Shift 由 `get_mods()` 判，`D`/`C`/`$`/`^`/`G` 在 glue 里分流。
> 下面的键表仅说明「Shift 按住时哪些键要可达」，层号不可再写进 keymap。

**按物理位置列**（同 2.2）。

```
  VISUAL + Shift（get_mods() 判 Shift）
   │
   ├── 1. 切层
   │    └── v ────────→ TO(visual_line_layer)（V = 切行选；引擎发 `Home,Home,Shift+End`，
   │                       与 NORMAL `V` 的单 Home 不一致，见 §4.5b `VIM_VLINE` 注）
   │
   ├── 2. 字母成单个键
   │    └── （无）
   │
   ├── 3. 字母成单个层键码
   │    ├── d → VIM_VIS_D ──→ 删选区（与 d 完全相同：**只作用当前选区**，不延伸到行尾）
   │    ├── c → VIM_VIS_C ──→ 改选区（与 c 完全相同：只作用当前选区；执行后进 INSERT）
   │    ├── y → VIM_VIS_Y ──→ Ctrl+C + Esc（复制选区，回 NORMAL；
   │    │                       字符选另按条件补 Left 回位，见 §4.5b）
   │    └── g → VIM_VIS_G ──→ G（扩选到文档末 Ctrl+Shift+End）
   │
   ├── 4. 数字与符号位
   │    ├── 4 → VIM_VIS_DOL   ──→ $（扩选到行尾，不含换行）
   │    ├── 6 → VIM_VIS_CARET ──→ ^（扩选到行首；**行首首个非空白做不到，用行首近似**，见 §4.6）
   │    └── 其余 → KC_NO
   │
   ├── 5. 其他字母
   │    └── 白名单外一律吞掉
   │
   └── 6. 修饰符情况
        └── 回退：松开 Shift 回 VISUAL
```

**Esc 位例外**：本层的 Esc 写 `KC_TRNS`（穿透到 VISUAL 层的 `VIM_ESC`），
走 §1.1 的「退选区回 Normal、补发 1 个 Esc」；「白名单外吞掉」不适用于 Esc。

> **`Shift+D` / `Shift+C` 只作用选区（用户裁决，与 Vim 一致）**：可视模式下 `D` ≡ `d`、`C` ≡ `c`，
> 绝不做「选区再延伸到行尾才删/改」。旧写法 `VIM_D_UPPER` / `VIM_C_UPPER` 在本层**不得使用**
> （NORMAL 的 D/C 仍用它们）。

### 2.7 行选 SHIFT（旧 VLINE_SHIFT，29）【历史：层已删除，Shift 改 get_mods() 判】

> **8 层方案**：同 §2.6，VLINE 也没有 SHIFT 层；Shift 由 `get_mods()` 判。

**历史上的行选/字符选 Shift 层（8 层方案已删除）**：旧 `visual_shift_layer` 与 `visual_line_shift_layer`
按当前模式（VISUAL 还是 VISUAL_LINE）决定动作语义；现在 Shift 由 `get_mods()` 判，动作语义由 glue 看当前层决定。本层只服务行选（VISUAL_LINE）；
两种可视模式的 `Shift+D` / `Shift+C` 都映射 `VIM_VIS_D` / `VIM_VIS_C`（只作用选区），
由 glue 读当前是 VISUAL 还是 VISUAL_LINE 决定「字符选 / 整行」分支。

```
  VLINE + Shift（get_mods() 判 Shift）
   │
   ├── 1. 切层
   │    └── v ────────→ 在 VISUAL ↔ VISUAL_LINE 之间切换
   │
   ├── 2. 字母成单个键
   │    └── （无）
   │
   ├── 3. 字母成单个层键码
   │    ├── d → VIM_VIS_D ──→ 删整行（与 d 相同；DOWN 态先 Shift+→ 再 Ctrl+X；UP 态直接 Ctrl+X；
   │    │                      不要先 Home，否则会把多行选区塌成一行；UP 态是未验证假设，见 §4.5b）
   │    ├── c → VIM_VIS_C ──→ 改整行（与 c 相同；删完整行后补空行、进 INSERT）
   │    ├── y → VIM_VIS_Y ──→ Ctrl+C + Esc（复制整行，回 NORMAL）
   │    └── g → VIM_VIS_G ──→ G（物理 g 位 = Shift+g，扩选到文档末 Ctrl+Shift+End）
   │
   ├── 4. 数字与符号位
   │    ├── 4 → VIM_VIS_DOL ──→ $（行选：不变，不发键）
   │    ├── 6 → VIM_VIS_CARET ─→ ^（行选：不变，不发键）
   │    └── 其余 → KC_NO
   │
   ├── 5. 其他字母
   │    └── 白名单外一律吞掉
   │
   └── 6. 修饰符情况
        └── 回退：松开 Shift 回当前可视模式
```

**Esc 位例外**：本层的 Esc 写 `KC_TRNS`（穿透到 VISUAL_LINE 层的 `VIM_ESC`），
走 §1.1 的「退选区回 Normal、补发 1 个 Esc」；「白名单外吞掉」不适用于 Esc。

> 两种可视模式的动作差异由 glue 读「当前在 VISUAL 还是 VISUAL_LINE」决定，
> 两个模式各用各的 Shift 层，互不影响。

### 2.8 普通的 G（旧 normal_g 层，20）【历史：层已删除，改 g_pending 变量】

> **8 层方案**：g 前缀改为 glue 的 `g_pending` 变量（§2.0.0 §八），不再有 G 层。
> 下面的层描述仅作行为参考；「进入/退出」里的 `TO(g_normal)` 已作废。

```
  normal_g 层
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
   │    └── 回原模式重识别（先 layer_move 回去，再按该键的语义处理）
   │
   └── 5. 修饰符情况
        └── 回退：非 g 键立即回 NORMAL（无超时）
```

**进入（历史）**：NORMAL 层按 `g` → 旧 `TO(g_normal)`；8 层方案改为 `g_pending = true`

**退出与回退（历史写法）**（旧 `TO(g_normal)` 会清掉 NORMAL 层的位，必须显式切回；8 层方案不占层）：

```
  g → g ────→ 发 Ctrl+Home（8 层方案：g_pending 消费，仍在原层）
  非 g 键 ──→ 回原层，再把该键当新命令重新识别（VIM_PASSTHRU 同路径）
              （是 vim 键就按 NORMAL 层的语义执行；非 vim 键原样透传）
  Esc ─────→ 清 g_pending，不消费；发 1 次 Esc 给宿主，
              不再进入 Normal 层的空闲 Esc 判定（不会进 Insert）
```

**为什么不能靠键表固定切走**：按 `g` 之后如果按的不是 `g`，要先切回普通模式、
把这个键当新命令重新处理。「看完下一个键再回头改判」静态键表做不到，只能在按键运行时做。
——因为「被吞的键要重新识别」必须在运行时做。


### 2.8a 可视 G 前缀（旧 VISUAL_G，27）【历史：层已删除，改 g_pending 变量】

> **8 层方案**：VISUAL 里按 g 只置 `g_pending = true`（§2.0.0 §八），无独立层。

```
  VISUAL_G 层
   │
   ├── 1. 切层
   │    └── （无）
   │
   ├── 2. 字母成单个层键码
   │    └── g → VIM_VIS_GG ──→ Ctrl+Shift+Home（扩选到文档首）
   │
   ├── 3. 其他字母
   │    └── 回原模式重识别（先 layer_move 回 VISUAL，再按该键的语义处理）
   │
   └── 4. 修饰符情况
        └── 回退：非 g 键立即回 VISUAL（无超时）
```

**进入**：VISUAL 层按 `g` → 置 `g_pending`（不切层，计数保留）

**退出**：

```
  g → g ────→ Ctrl+Shift+Home（扩选到首），然后 TO(visual_layer) 回 VISUAL
  非 g 键 ──→ 先 TO(visual_layer)，再把该键当新命令重新识别
  KC_TRNS 位（Caps/Ctrl、Fn 行、媒体键…）──→ 不重识别：该键穿透交宿主；
            但 g 前缀（及计数）在此作废，下一次 g 重新开始前缀，不构成 gg
  Esc ─────→ TO(visual_layer) 回 VISUAL（原模式），**只发这 1 个 Esc 就结束**；
            不再套用 VISUAL 的 Esc 规则：不执行 §1.1 的「退选区回 NORMAL」、
            不补发第二个 Esc、不进 Insert、不开 3s 宽限期（§2.0.0 裁决，前缀层）
```

### 2.8b 行选 G 前缀（旧 VLINE_G，30）【历史：层已删除，改 g_pending 变量】

> **8 层方案**：VLINE 里按 g 只置 `g_pending = true`（§2.0.0 §八），无独立层。

```
  VLINE_G 层
   │
   ├── 1. 切层
   │    └── （无）
   │
   ├── 2. 字母成单个层键码
   │    └── g → VIM_VLINE_GG ──→ Ctrl+Shift+Home（扩选到文档首）
   │
   ├── 3. 其他字母
   │    └── 回原模式重识别（先 layer_move 回 VISUAL_LINE，再按该键的语义处理）
   │
   └── 4. 修饰符情况
        └── 回退：非 g 键立即回 VISUAL_LINE（无超时）
```

**进入**：VISUAL_LINE 层按 `g` → 置 `g_pending`（不切层，计数保留）

**退出**：

```
  g → g ────→ Ctrl+Shift+Home（扩选到首），然后 TO(visual_line_layer) 回 VISUAL_LINE
  非 g 键 ──→ 先 TO(visual_line_layer)，再把该键当新命令重新识别
  KC_TRNS 位（Caps/Ctrl、Fn 行、媒体键…）──→ 不重识别：该键穿透交宿主；
            但 g 前缀（及计数）在此作废，下一次 g 重新开始前缀，不构成 gg
  Esc ─────→ TO(visual_line_layer) 回 VISUAL_LINE（原模式），**只发这 1 个 Esc 就结束**；
            不再套用 VISUAL_LINE 的 Esc 规则：不执行 §1.1 的「退选区回 NORMAL」、
            不补发第二个 Esc、不进 Insert、不开 3s 宽限期（§2.0.0 裁决，前缀层）
```

### 2.9 右 Shift（不占层）

**左右 Shift 在 Shift 组合上行为一致（唯一例外：右 Shift + 数字位 → F 区，见下）**。

```
  vim 开启
   左 Shift 按住 ──→ 按当前模式（NORMAL/VISUAL/VLINE）的 Shift 组合解析
   右 Shift 按住 ──→ 同上，Shift 组合行为完全一致（F 区例外见下）
   松开           ──→ 回到无 Shift 解析（层不变）

   Insert / 鼠标模式 ──→ 不启用 Shift 组合：Shift 按原样发给宿主
                         （鼠标模式的方向键仍是指针移动，不因 Shift 改变；见 §三.2）

  vim 关闭
   左右 Shift ───→ 普通修饰键（原厂行为，不做任何拦截；F 区映射一并关闭）
```

**右 Shift + 数字 → F 区（vim 开启时任何模式都生效）**：

```
  右 Shift + 1..9 ──→ F1..F9
  右 Shift + 0 ────→ F10
  右 Shift + - ────→ F11
  右 Shift + = ────→ F12

  与层无关：Insert / Normal / Visual / Visual-Line / 鼠标模式都成立，
           不依赖任何 Shift 修饰层；
           右 Shift 按着时，层里 1-9/0/-/= 位的映射（计数、$ ^、吞掉）一律让位给 F 区。
           → 右 Shift+4 = F4（不是 $）、右 Shift+6 = F6（不是 ^）、右 Shift+3 不记 count；
             `>` `<`（Shift+. / Shift+,）与 `v`（Shift+v）不是数字位，不受影响。
  vim 关闭：整段不介入，左右 Shift 都是原厂修饰键。

  ⚠️ 代价（用户裁决，明确接受，不是 bug）：
   Insert 下右 Shift + 数字位打不出 Shift 符号（# ! @ $ % ^ & * ( ) _ + 分别落在
   3 1 2 4 5 6 7 8 9 0 - = 位）——要打这些符号请改用**左 Shift**；
   验收时不要把「Insert 下右 Shift+3 出 F3」判为缺陷。

  实现（process_record_user 最前面，任何层解析之前）：
   1. 判定 = 物理右 Shift 按着（按 record->event.key 的物理位置 / raw matrix，§4.3a）
      + BASE 位是数字位。BASE 位必须回查：
        keymap_key_to_keycode(cfg_base_layer(), record->event.key)
          ∈ { KC_1..KC_0, KC_MINS, KC_EQL }
      不能看层解析后的 keycode：Shift 组合下这些位写的是 VIM_1..9 / VIM_DOLLAR / KC_NO，
      拿到的是 KC_NO 或 vim 码，判不出「这是数字位」。
   2. 按下：改发裸 F 键（Shift 被剥离；Ctrl/Alt/GUI 等其它修饰照常生效，
      例如 Ctrl+右 Shift+3 宿主收到 Ctrl+F3），原数字键吞掉。
   3. 松开：同样吞掉，避免「无按下的松开」漏出数字。
   4. 右 Shift 本身照常发给宿主（修饰键不吞，见 §2.0.0 §五）。
```

### 2.10a 删除操作符（D_OP，层 9）【目的：d 之后的单键目标用层实现】

```
  D_OP 层（d 已按下，等目标）
   │
   ├── 1. 切层
   │    └── （无）
   │
   ├── 2. 字母成单个键
   │    └── （无）
   │
   ├── 3. 字母成单个层键码（目标）
   │    ├── d → VIM_OP_DD ──→ 删 N 行
   │    ├── w → VIM_OP_DW ──→ 删到下一词首
   │    ├── b → VIM_OP_DB ──→ 删到上一词首
   │    ├── e → VIM_OP_DE ──→ 删到词尾
   │    ├── j → VIM_OP_DJ ──→ 删到下一行（含本行）
   │    ├── k → VIM_OP_DK ──→ 删到上一行（含本行；N 个则含上面 N 行 + 本行）
   │    ├── l → VIM_OP_DL ──→ 删当前字符
   │    ├── 0 → VIM_OP_D0 ──→ 删到行首
   │    ├── 物理 4 位（$/4 同格）→ VIM_OP_DDOL（glue 读影子：有 Shift → d$；无 Shift → 吞掉）
   │    └── 物理 g 位（G/g 同格）→ VIM_OP_DG_OR_GG（glue 读影子：有 Shift → dG；
   │                                无 Shift → 记「第一次 g」，再按 g = dgg）
   │
   ├── 4. 其他字母
   │    └── 非目标键：先回 NORMAL，再把该键当新命令重新识别
   │
   └── 5. 修饰符情况（**操作符层里 Shift 用影子 vim_glue_mods() 运行时判断**）
       ├── 物理 4 位：无 Shift → 按「非法目标」吞掉（`d4` 无意义：不发键、清 pending、回 NORMAL）
        │               有 Shift → $ → 按 VIM_OP_DDOL 序列执行（d$）
        ├── 计数位置：**操作符之后不能再给计数**。D_OP 层里 1-9/0 没有映射，
        │              按数字 = 非目标键 → 回 NORMAL 重新识别：d 命令被取消，
        │              该数字变成 NORMAL 的 count —— `d3j` 实际等于 `3j`（不是删 3 行）。
        │              正确写法是计数放在操作符之前：`3dj` / `2cw`（见 §3.3.7）
        ├── 物理 g 位：无 Shift → VIM_OP_DG_OR_GG（等第二个 g = dgg）
        │               有 Shift → 按 VIM_OP_DG 序列执行（dG）
        └── Esc → VIM_ESC：回 NORMAL，**只发 1 个 Esc**（不重复、不走 Normal 的空闲
            Esc 判定、不进 Insert）；非目标键 → 回 NORMAL 后重新识别
```

**进入**：NORMAL 层按 `d` → `TO(delete_op_layer)`
**计数**：数字在 NORMAL 层已记进 glue 的 count，层里按目标后由 glue 按 count 执行

### 2.10b 修改操作符（C_OP，层 10）

与 D_OP 同一套目标键，只是动作换成「改」并进 Insert：

```
  cc → VIM_OP_CC（改 N 行）      cw → VIM_OP_CW（改到下一词首）
  cb → VIM_OP_CB（改到上一词首）  ce → VIM_OP_CE（改到词尾）
  cj → VIM_OP_CJ（改到下一行）    ck → VIM_OP_CK（改到上一行）
  cl → VIM_OP_CL（改当前字符）    c0 → VIM_OP_C0（改到行首）
  c$ → VIM_OP_CDOL（改到行尾）    cG → VIM_OP_CG（改到文档末）
  g  → VIM_OP_CG_OR_GG（第二次 g = cgg，带 Shift = cG）
```

> 表中按**语义**列。物理格与 D_OP 相同：4 位放 `VIM_OP_CDOL`（glue 读 Shift 决定 c$ 还是吞掉），
> g 位放 `VIM_OP_CG_OR_GG`（glue 读 Shift 决定 cG 还是 cgg）；层里不能一格两码。

**进入**：NORMAL 层按 `c` → `TO(change_op_layer)`
**回退**：Esc → VIM_ESC（回 NORMAL，**只发 1 个 Esc**，不走 Normal 空闲判定、不进 Insert）；
非目标键 → 回 NORMAL 后重新识别
**执行后**：c 类执行完回 **BASE（Insert）**，不是回 NORMAL

### 2.10c 复制操作符（Y_OP，层 11）

与 D_OP 同一套目标键，动作换成「复制」（只写剪贴板，不改内容）：

```
  yy → VIM_OP_YY（复制 N 行）    yw → VIM_OP_YW    yb → VIM_OP_YB
  ye → VIM_OP_YE                yj → VIM_OP_YJ    yk → VIM_OP_YK
  yl → VIM_OP_YL                y0 → VIM_OP_Y0    y$ → VIM_OP_YDOL
  yG → VIM_OP_YG                g  → VIM_OP_YG_OR_GG（第二次 g = ygg）
```

> 物理格处理同 §2.10a：4 位放 `VIM_OP_YDOL`、g 位放 `VIM_OP_YG_OR_GG`，Shift 由 glue 读影子判定。

**进入**：NORMAL 层按 `y` → `TO(yank_op_layer)`
**回退**：Esc → VIM_ESC（回 NORMAL，**只发 1 个 Esc**，不走 Normal 空闲判定、不进 Insert）；
非目标键 → 回 NORMAL 后重新识别
**执行后**：回 NORMAL（复制不进入 Insert）

### 2.10d 缩进操作符（旧 INDENT，24）【历史：层已删除，只保留 >>/<<】

> **8 层方案**：不做 `>motion`；缩进只保留 `>>` / `<<`，由 NORMAL 层 `.`/`,` 位的
> `VIM_DOT` / `VIM_COMMA` 读 Shift 分流（§2.0.0 §九），没有 INDENT 层、没有 `indent_dir`。

**历史（32 层方案）**：旧 INDENT 层用 `vim_indent_dir`（+1 / −1）+ `TO(indent_layer)` 支持
`>motion` 的一整串目标键（`>j` / `>G` / `2>$` …），层里放 `VIM_OP_GT` / `VIM_OP_LT` /
`VIM_OP_IND_*` 派发码。**该层与这套键码在 8 层方案全部删除**（§2.0.0a）：
`>j`、`>ip`、`>G`、`2>$` 等一律不支持（§2.0.0 §十四）。

**现在的实现**：

```
  NORMAL `.` 位 = VIM_DOT，`,` 位 = VIM_COMMA
  按下时若 get_mods() 带 Shift → kv_indent_gt/lt(count ? count : 1)
  否则吞掉（不做点重复、不做反向查找）
  执行完仍在 NORMAL（不再切层）
```

## 3. 执行层（层 + glue）

每条命令都由「层映射出专用键码 → glue 查表执行」完成。

```
  按键
   │
   ├── 层映射 ──→ 专用键码（VIM_* / VIM_OP_* / VIM_1..VIM_9）
   │
   └── glue 执行表
         ├── 单键命令 ──→ 直接发宿主键序列（h→←、x→VIM_X 再发 Delete、i→进 Insert…）
         ├── 操作符目标 ─→ 按记录的计数发键序列（VIM_OP_DD → 删 N 行）
         └── 数字 ─────→ 只记录计数，等下一个命令（不进状态机）
```

**计数怎么传**：

```
  按 3 ──→ NORMAL 层映射成 VIM_3 → glue 记 count=3
  按 d ──→ 普通模式层把 d 映射成「进入删除操作符层」
  按 d ──→ D_OP 层映射成 VIM_OP_DD → 执行：读 count=3 → 删 3 行
  其它 ──→ Esc / 命令执行完 / 切模式（Normal↔Visual↔Visual-Line↔鼠标）/ vim 关闭：清 count
            **透传键（F 区 / Tab / Enter / Alt 组合等）不清**
            方向键**不是**透传键：它归一化成 VIM_H/J/K/L，会消费 count 并按 count 重复（见 §4.5）
```

**规则**：
- 计数单数字（1-9），后按覆盖，不累积、不乘积
- `G`/`gg` 丢计数
- 计数只在 glue 的一个变量里，没有状态机

### 3.1 operator（操作符）

**d / c / y 各有一个层**（D_OP / C_OP / Y_OP），层里按目标键得到专用键码，glue 按目标发序列：

```
  进入 ──→ NORMAL 层按 d / c / y（TO 到对应层）
  层里 ──→ 目标键映射成专用键码（VIM_OP_DW 等）
  执行 ──→ glue 查表：发键序列（含计数展开），**然后按命令类型归层**：
           d / y 系列 → `layer_move(normal_layer)`；
           c 系列 → 进 BASE（Insert）；**只有行级**（cc / S / 行选 c/s）删完补空行，
           字符级（cw / C=c$ / s）**不补空行**，直接进 Insert
  自叠 ──→ 层里再按 d / c / y（dd / cc / yy）
  回退 ──→ Esc 或非目标键：回 NORMAL 并重新识别
  注意 ──→ 任何路径都必须有明确的层归还：不能只写「执行完回 NORMAL」，
           c 类执行完回 BASE（Insert），不是回 NORMAL
  Esc  ──→ 操作符层 Esc **只发 1 个** Esc 给宿主（§1.1）：退出未完成命令、回 NORMAL、
           不进 Insert、**不再**触发 NORMAL 空闲 Esc 判定（也不开 3s 宽限窗）
```

**命令表**：
- `dw`（删词）、`d$`（删到行尾）、`d0`（删到行首）、`dG`（删到文件尾）
- `dj` / `dk` / `dl`（行向删）、`db` / `de`（词向删）
- `cw`（改词）、`cc`（改行）、`C`（改到行尾）、`s`（改字符）
- `yy` / `Y`（复制行）、`yw` / `yb` / `ye` / `yj` / `yk` / `y0` / `y$` / `yG`
- 完整目标键见 §2.10a-c

### 3.2 数字直传

```
  单数字 + 命令
   │
   ├── 3j ──────→ 下移 3 行（层里 j 的映射值按 count 重复发）
   ├── 3dd ─────→ 删 3 行
   ├── 3w ──────→ 移到第 3 个词首（**操作符后不支持计数**：d3w 按 d 后再按 3 不支持，写成 3dw）
   └── 9j ─────→ 下移 9 行
```

**数字怎么到执行**：NORMAL 层的 1-9 映射成 `VIM_1..VIM_9`（不是原生码），
glue 收到后只记一个整数 count，**不进任何状态机**；下一条命令执行时读它。


### 3.3 动作参考（移动 / 编辑 / 插入 / 计数 / 前缀 / Visual）

> 速查表。

#### 3.3.1 移动（Normal / Visual）

```
  h j k l ──→ ← ↓ ↑ →（层映射，可按住连续移动）
  w W e E ──→ Ctrl+→
  b B ──────→ Ctrl+←
  0 ^ ──────→ Home（0 走 VIM_0，^ 走 VIM_CARET）
  $ ────────→ End
  G ────────→ Ctrl+End（文档末）
  gg ───────→ Ctrl+Home（文档首，经 g_pending）
```

> `e`/`E` 与 `w` 在键注入下近似相同（宿主词跳只能到词首）。

#### 3.3.2 编辑（Normal）

```
  x ──→ 删光标处字符（VIM_X 交 glue，支持 3x 按次数删）
  s ──→ 改字符（Shift+→ + Ctrl+X 后进 Insert；Vim 的 s ≡ cl）
  X ──→ 删光标前一字符（VIM_X_UPPER，glue 清 Shift 后发 Backspace）
  S ──→ 改整行（≡ cc：留一个空行、寄存器行级，进 Insert）
  C ──→ 改到行尾（c$，进 Insert）
  D ──→ 删到行尾（d$）
  Y ──→ 行级复制（≡ yy），不是 y$
  p P ─→ 粘贴（Ctrl+V），按无名寄存器类型定位
  J ──→ 合并下一行（End + Space + Delete + ←，光标留在那个空格上；不去下一行前导空白）
  u ──→ 撤销（Ctrl+Z 单次）；Nu 撤销 N 次
```

**`p`/`P` 粘在哪，取决于剪贴板里是「整行」还是「几个字符」**：

> 实现：glue 维护一个变量 `last_yank_kind`（行级 / 字符级），
> 每次 dd/yy/Y/cc/S/行选/dj 置行级，s/dw/yl 置字符级（小写 s 字符级、S 行级）；
> 用户从别处复制的内容无法判断，**默认按字符级**处理。


```
  整行来自      dd / yy / Y / cc / S / 行选 / dj
  几个字符来自  s / dw / yl
  x / X 不写剪贴板：所以 x 之后按 p，粘的是别处复制的内容，不是刚删的字
```

```
  字符级 p ──→ 光标字符之后（先 →）
  字符级 P ──→ 光标字符之前（直接粘）
  行级   p ──→ 下一行新建一行（先 End,→）
  行级   P ──→ 当前行上方（先 Home，再 Ctrl+V；不要直接粘到行中）
```

**`x`/`X` 与寄存器**：`x` 走 Delete 键、`X` 走 Backspace 键，**宿主直接删，不写剪贴板**。
所以 Vim 里「`x` 写无名寄存器、`xp` 交换两字符」在本项目**不成立**；
要寄存器语义的删除请用 `s` / `c` / `d` 系列。

#### 3.3.3 操作符 + 动作

```
  d w ──→ 删除到下一词首          y e ──→ 复制到词尾
  d $ ──→ 删除到行尾              c w ──→ 改到下一词首（进 Insert）
  d 0 ──→ 删除到行首              d G ──→ 删除到文档末
```

#### 3.3.4 行操作（操作符自叠）

```
  dd / Ndd ──→ 删除（N 行）
  yy / Nyy ──→ 复制（N 行），复制后补 Esc 取消宿主残留选区，否则下一个键会替换刚复制的内容
  cc / Ncc ──→ 修改整行（N 行），留一个空行后进 Insert
```

- `dd` **行尾有换行时能连换行一起删掉，且不在开头留空行**；末行无换行是例外（见下）。做法：选到行尾后，再多选一个字符，把行尾那个换行一起选中。
- 整条 `dd` 只产生**一次删除**（一个 `Ctrl+X`），所以按一次 `u` 就能全部还原，和真 Vim 一样。
  例外：**文档最后一行没有换行时，删完会留一个空行**（`Shift+→` 无处可去），这是已知偏差。
- `cc`/`S` 与 `dd` **不同**：按 Vim 语义**留一个空行**（`Ctrl+X` 后补 `Shift+Enter,←`），三种行位置都正确，无名寄存器是**行级**（含换行）。

#### 3.3.5 缩进

```
  > / < + 移动 ──→ 缩进 / 反缩进（到移动范围）
  >> / << ──────→ 当前（或 N 行）缩进 / 反缩进

  目标（2026-12-03 裁决：以代码为准，承认支持）：
    w/b/e/j/k ──→ 按移动范围缩进（>j 含本行共 N+1 行；>k 同理）
    h/l/0/^ ───→ 恒缩进当前 1 行（计数不扩行）
    $ ─────────→ 按 count 缩进 N 行（2>$ = 2 行）
    G / gg ────→ 缩进到文末 / 文首

  缩进字符用 Tab：缩进发 Tab，反缩进发 Shift+Tab（不使用空格缩进）
  单行/短范围的实现由引擎 kv_emit_indent_motion() 直接发键（§2.10d / §4.5b）
```

#### 3.3.6 插入（Normal → Insert）

```
  i ──→ 光标处进入 Insert
  I ──→ 行首（Home）后进入 Insert
  a ──→ 光标右侧进入 Insert
  A ──→ 行尾（End）后进入 Insert
  o ──→ 下方新起一行并进入 Insert（End + Shift+Enter）
  O ──→ 上方新起一行并进入 Insert（Home + Shift+Enter + ↑）
```

> 换行统一用 `Shift+Enter`（部分编辑器 `Enter` 行为不一致）。

**退出插入时的光标补偿**（内部编号 D26，可跳过）：

```
  非空插入（本次 Insert 至少发过一个字符键）──→ 补恰好 1 个 Left
  空插入（i<Esc>、o<Esc>、O<Esc>）──────────→ 不补
  空插入（a<Esc>、A<Esc>）──────────────────→ 补 1 个 Left
      原因：a 先右移一列、A 先到行尾，不补就比 Vim 多右一列
  cc/S 后的空行 ──────────────────────────→ 保留它自己的 Shift+Enter,←（特例）
```

> 宿主的 `Left` 在列 0 会回绕到上一行行尾，所以 `i/o/O` 的空插入不补；
> `a/A` 不在列 0，补了才对齐 Vim。

**先记再放（3i / 3o 的原理）**：

```
  录制起点   收到带 count 的插入入口（i/a/I/A/o/O）时开始记
  记什么     入口之后、Esc 之前发出的每一个字符键
             （字符键 = 非修饰、非层键、键码 < 0x7C00 的 HID 键，含退格/回车/Tab/F 区/方向键）
  重放       退出 Insert 时，把记下的内容再发 (N−1) 遍
  顺序       先发第 1 遍（用户自己打的），再补 (N−1) 遍（录制只记入口之内的内容，不含入口与数字），最后补 D26 的 Left
  o/O 差异   每遍都要重发入口（End,Shift+Enter / Home,Shift+Enter,Up）
  溢出       超过 64 个字符键（第 65 个）→ 只插一遍，不重复
             此时「补一个左方向键」仍要做——补偿是光标语义，与是否溢出无关
```

#### 3.3.7 计数（**本项目为单数字，见 §3.2**）

> 注意：本项目采用**单数字**计数（1-9，后按覆盖，不累积、不乘积）；
> 不是多位计数，也不支持 `2d3w` 这种前后相乘。

```
  作用于 ──→ 移动、行操作（3dd / 3yy / 3cc）、缩进（3>>）、单键编辑、3C / 3D / 3Y
  插入入口 ─→ N 加在 i/a/I/A/o/O = 键入的文本重复 N 次（平铺，不嵌套）
              ├── i/a/I/A ── 只重复文本，不重发入口（宿主无模态，重发 a/A 会多移一列）
              └── o/O ───── 每次重复都重发入口（Vim 的计数开行 = 每行一次）
  范围   ──→ s/c/cc/C/S 的计数是范围（删几个字符/几行），文本只插一次
             S 与 cc 同等：N 是行数（3S ≡ 3cc），改完 N 行后只留一个空行再进 Insert
             （展开见 §4.5b 的 `VIM_S_UPPER`：先 Shift+Down ×(N−1)，再 Shift+End/Shift+→）
  丢弃   ──→ G gg v V
  不支持 ─→ **操作符之后的计数**（d3j / c2w / y2w）：操作符层里数字位不是目标键——
             物理 4 位（$/4）无 Shift 时被显式吞掉，其余数字位按「非目标键」回 NORMAL
             重新识别；两种都是 d/c/y 丢失、数字变成新的 count，所以计数必须写在
             操作符之前（3dj / 2cw，见 §2.10a）
```

#### 3.3.8 前缀键

```
  g + g ──→ gg（文档首，经 g_pending）
  Z + Z ──→ ZZ（引擎实现：发 Ctrl+S；只保存、不退出编辑器；计数丢弃，`3ZZ` ≡ `ZZ`）
             **Air75 层未接线**：Shift+z 位是 `LSFT(KC_Z)`（宿主收到大写 Z），见 §2.2
```

g 前缀只认唯一的后续键 `g`；Z 前缀只认唯一的后续键 `Z`（Shift+z）。两个前缀按到其它键都
**回原模式并把该键当新命令重新识别**（非 vim 键则原样透传）。

#### 3.3.9 Visual / Visual-Line

```
  v ──→ 进入 Visual（字符级）
  V ──→ 进入 Visual-Line（行选）：进入即选中整行（Home → Shift+End），移动按整行扩展
  移动键（可带计数，如 3l）──→ 扩展选区；两模式输出不同，见 §2.5「关键差异」
  d / x ──→ 删除选区（VIM_VIS_D / VIM_VIS_X：glue 发 Ctrl+X，直接作用于当前选区）
  y ──────→ 复制选区（VIM_VIS_Y：Ctrl+C，随后补 Esc 取消宿主残留选区；字符选另按
            `!s_v_abs && s_v_end_r` 补 Left×(hi−lo) 回选区起点，见 §4.5b）
  c / s ──→ 修改选区（VIM_VIS_C / VIM_VIS_S：Ctrl+X，进入 Insert）
  p ──────→ 粘贴覆盖选区（VIM_VIS_P：Ctrl+V + Esc）
  Esc ────→ 退出选区回 Normal
```

**动作按行、与方向无关**：`y`/`d`/`x`/`c`/`s` 先保证字符选区覆盖**整行**（DOWN 态补一次 `Shift+Right` 把行尾换行纳入），因此 `V y` 得到 **linewise 寄存器**（含 `\n`），`V j y` / `V k y` / `V gg y` 都复制**完整多行**；`V d` 真正**删掉整行**（末行无换行时留一个空行，见下）；`V c` 与 `V s` **完全等价**。

**已知偏差**：

```
  词动作 ──→ w/e/b 按整行近似（Vim 是词动作）
  光标  ──→ 动作后停在活动端（Vim 停在选区首行）
  行选入口 ──→ NORMAL `V` 发单次 Home、VISUAL 内 `v`→`V` 发两次 Home，两入口序列不一致
              （单 Home 在 smart-Home 宿主上带缩进行可能少选缩进；功能冻结期只记录，见 §4.5b）
  字符 y 回位 ──→ 仅当偏移模型可信且活动端在右端时补 Left×(hi−lo) 回选区起点；
              纵向/词/绝对列动作过的选区不补，光标停在活动端（Vim 停在选区起点，见 §4.5b）
  末行  ──→ 无换行时 V d 留一个空行、V y 的寄存器少一个换行
  反向  ──→ 用 G/gg 扩过选区后再往反方向移动容易出错（程序记不住起点在哪行）；
            要反向选请退出重选，不要接着移动
            （v 路径的重锚尚未接入，vbd 会得到空选区→Ctrl+X 可能切整行）
  V y p ─→ V y 得行级寄存器，p 按行级规则在下一行新建粘贴
  软上限 ──→ 一条命令最多发 250 个按键动作（防失控的保护值，不是队列）；
            行选到上限后同向移动不再扩展，而不是丢键错乱
  计数  ──→ 3G/3gg 的计数被丢弃
  粘贴  ──→ 可视 p 不更新宿主剪贴板
  切换  ──→ V 后按 v 切字符选时宿主选区仍是整行
```

**计数**在两种可视模式都生效：单数字（1-9，后按覆盖），随后**一个移动键**按计数重复；数字期间**不产生多键 pending**（Visual 下 pending 恒为 false），按 `Esc` 退出可视会丢弃未消费的计数。

**动作后退出可视**：

```
  y ──→ 复制后回 Normal
  d / x ──→ 删除后回 Normal
  c / s ──→ 剪 + 进 Insert
  p ──→ 粘贴后回 Normal
```

**可视内按 Shift（get_mods() 判）**：

```
  Shift+D / Shift+C ──→ **只作用于当前选区**（Ctrl+X 一次），不再 Shift+End 扩到行尾；
                        选区就是用户已经选好的范围（行选仍按 DOWN/UP 态补 Shift+→，见 §4.5b）
  同 scan 兜底 ───────→ Shift 与 D/C 落在同一次 matrix scan 时必须读物理 raw matrix
                        的 Shift 位补判（§4.3a）；否则会退化成 NORMAL 的 D/C
                        （扩到行尾 / 改到行尾，直接改错文本）。VISUAL 与 VLINE 都做
```

未列出的键（`i`/`a`、`<`/`>`）在 Visual 内为**非法键**：保持在 Visual（吞键，不退出、不插入、不产生 pending）；这不属于「非 vim 键透传」规则。**数字不算非法键**——它就是计数前缀（见上一段）。

### 3.4 鼠标 / Caps / RGB / 不提供

> 速查表。

#### 3.4.1 鼠标模式（速查，权威定义见第三章）

进出、键位、退出规则的**权威定义在第三章**，这里只放一行摘要：

```
  底排 Alt 位短按（<200ms）进出鼠标模式；长按（≥200ms）当修饰键（Win: RAlt / Mac: RCmd）
```

```
  h j k l ──→ 指针 左/下/上/右
  方向键 ← ↓ ↑ → ──→ 指针 左/下/上/右（与 h j k l 等价，不退出鼠标模式）
  Shift+J ──→ 滚轮向下
  Shift+K ──→ 滚轮向上
  Space ────→ 左键：**按下即按住（无 200ms 判定）**，松开即释放；按住移动 = 拖动、原地按放 = 单击
  Enter ────→ 右键
  左/右 Shift ──→ 不退出鼠标模式（正常发给宿主；Shift 由物理修饰影子 vim_glue_mods() 判定，同 scan 时按 §4.3a 补判，供 Shift+J/K）
  Ctrl/Alt/Gui ──→ 按下即退出，自动松开所有鼠标键/指针/滚轮，回原模式并重新识别该修饰键
  方向键 = 指针移动，不是「其它键」：按住持续移动，松开停止（不退出鼠标模式）
  其它非修饰键 ──→ 立即退出，自动松开所有按下的鼠标键/指针/滚轮，回原模式并重新识别该键码
```

#### 3.4.2 键盘层实现（Normal 下）

```
  Backspace ──→ 左移（←）
  Space ──────→ 右移（→）
  - ──────────→ 上一行行首（Up + Home 两键序列，键码 `VIMK_UP_HOME`，已实现）

  Shift+= ────→ 下一行行首（Down + Home）
  Ctrl+F/B ───→ 下翻页 / 上翻页（PgDn / PgUp）
  / ──────────→ 调用宿主查找（`VIMK_FIND`：清修饰 → Ctrl+F ↓↑ → 恢复，已实现）
              **不能**复用 `VIM_CTRL_F`（那是 PageDown，会变成翻页）

  Enter / Tab → 透传真实按键
```

**Shift+Esc（仅 Insert）**：权威定义见 §1.1「Shift+Esc」（左 `Shift` = `~`、右 `Shift` = `` ` ``，QMK 原生组合键码成对发出）。

**Esc（Insert ↔ Normal 切换）**：`Insert` 按 `Esc` → 吞键进 `Normal`（不发 Esc）；`Normal` 空闲按 `Esc` → 发真实 `Esc` 回 `Insert`，并开启 **3s 宽限窗口**（窗口内再按 `Esc` 仍是真实 `Esc`，不切回 Normal；窗口过期后恢复切换语义）。

- **Normal 下按住 `Ctrl`/`Alt`/`GUI`**：普通键组合原样透传宿主（如 `Ctrl+C`）。8 层方案三种修饰都不占层：Ctrl 由 `get_mods()` 判（只有 f/b 特判成翻页），Alt/GUI 读影子 `vim_glue_mods()` 后把该键按 BASE 值发出（修饰键不吞，见 §2.0.0 §五）。**`h/j/k/l` 只对没有方向键的键盘例外**——那种键盘没有物理方向键，按住 Ctrl/Alt/GUI 时仍作方向键（`Ctrl+h` 发 `Ctrl+←`、`Win+h` 发 `Win+←`，见 §2.3）；有方向键的键盘（如 Air75）直接透传 BASE 值。
  **两个例外**：① Ctrl 按住时 `f`/`b` → `VIM_CTRL_F`/`VIM_CTRL_B` → PageDown/PageUp（Vim 翻页），
  不是 `Ctrl+F`/`Ctrl+B` 原生组合；② **数字位不记计数**：Ctrl/Caps 按住时 `1-9/0` 透传 BASE 值，
  直接发宿主 chord（如浏览器 `Ctrl+1` 切标签），不进 `count`。
- **左右 `Shift`**（仅 vim 开启）：行为完全一致，都靠 `get_mods()` 判（旧 17/18/26/29 层已删除）；除右 Shift+数字→F 区外无差别。
- **右 Shift + 数字 → F 区（任何模式）**：`1-9/0/-/=` 在右 Shift 按住时一律发 `F1..F12`（裸 F 键，不带 Shift），**优先于**所有层的数字位（计数、`$`/`^`、吞掉）——Insert / Normal / Visual / VLINE / 鼠标 / 操作符层全都成立（权威定义见 §2.9）。
- **Caps（两档都必须是 Ctrl）**：Caps 位在 **Mac BASE(0) 与 Win BASE(2) 两档都映射 `KC_LCTL`**；8 层方案没有 CTRL 层，`get_mods()` 直接可见 Ctrl。**不得照抄原厂 Win 档的 `KC_CAPS`**（`get_mods()` 看不到 Ctrl）。Caps Lock 不保留，`Fn+Caps` = `VIM_TOGGLE`（§1.2 / §2.0.0）。
- **Fn 层按本项目规格**：原厂 Fn 层（1/3）不动；`VIM_FN` 临时切 `15 > 原厂 Fn > BASE` 层栈，15 层只覆盖音量/亮度/Fn+Caps/逃生键（§二.3 / §二.4）。

#### 3.4.3 状态指示（RGB）

颜色定义见 §1.3「灯光」，这里只补实现细节：

```
  绿   #00FF00 ── Insert（普通打字）
  橙   #FF8000 ── Insert 后 3 秒宽限期（覆盖色）
  蓝   #0000FF ── Normal（普通模式）
  黄   #FFFF00 ── Normal 且已按数字（等命令）
  紫   #800080 ── Visual（字符选）
  洋红 #FF0080 ── Visual-Line（行选）
  青   #00FFFF ── 鼠标模式
  红   #FF0000 ── vim 已关闭
```

> 两种紫色**必须不同**：一个字符选、一个行选。
> 未在表里的模式（操作符）沿用其所属模式的颜色。

- 两种紫色是**不同的**，用于区分字符选与行选，不要合并
- 状态色由 `vim_rgb_state_color()` 给出；橙是**覆盖色**，由 `vim_insert_flash_color()` 叠加（色值 `0` = 不覆盖）
- 窗口计时用 **32 位** timer：QMK `timer_read()` 是 16 位，65536ms 回绕会让已过期窗口「复活」（持续打字 65.5s 后 3s 假亮橙），故一律 `timer_read32()/timer_elapsed32()`
- pending 黄**不覆盖** Visual / Visual-Line；Visual 内没有多键 pending，单数字计数也不算 pending
- **落点不在本 README 写死**：具体落点（哪个 LED、哪条灯带、亮度值）由各键盘的承接报告详细说明（§5.6）

#### 3.4.4 不提供的功能

**为什么做不到**：键盘只能假装按了某些键，看不见屏幕上的字。
凡是需要「先知道文本内容」的命令（搜索、文本对象、宏、替换模式）都做不到——
这不是没实现，是原理上不行。

```
  文本对象 ──→ iw / aw / i" 等（需识别文本边界）
  搜索查找 ──→ ? n N f t * # %、m、反引号/单引号跳转（需读文本）
              （`/` 例外：Normal 下只发 Ctrl+F 呼出宿主查找，不做 vim 搜索）
  宏与寄存器 ─→ @ 宏、" 前缀、Ctrl+R 带寄存器
  分屏与命令行 → 分屏命令、命令行 :
  其它 ─────→ 替换模式 R、段落移动 {}、屏幕行 gj/gk/gJ
              （`gJ` 不保证不误触：它按 Shift+j，Shift 由 get_mods() 判，见 §2.2 历史键表）
```

**引擎支持但本项目不提供（8 层方案，因此不算「已提供」）**：`.` 点重复 与 `Z`+`Z` 保存。
引擎侧曾有 `KV_DOT`（录制最近一条修改命令并回放、`N.` 重复 N 次）与 `KV_C_Z`（第二次 `Z` 发 `Ctrl+S`）；
**8 层方案明确不支持**（§2.0.0 §十四）：NORMAL 层 `.` 位是 `VIM_DOT`（无 Shift 吞掉、Shift = `>>`），
`,` 位是 `VIM_COMMA`（无 Shift 吞掉、Shift = `<<`）；`z` 位仍为 `KC_NO`。
所以点重复与 ZZ 保存都不再提供，键表也不再为它们留位。

原因：键盘只能发键码，无法读取编辑器缓冲区；上述命令要么需读文本，要么依赖具体编辑器行为。

其余**非 vim 键码**一律原样透传——但 **NORMAL 层吞掉的字母与符号是例外**（见 §2.1 第 4 类），
它们不会到达这一条规则。

> 注：执行层**禁用阻塞式 `wait_ms`**（发键是成对的，不需要等待）；仅键盘层的保命流程（如 bootloader 组合键）可例外使用 `wait_ms`。


# 二、fn 层规范

> **前提**：这些键位依赖键盘自身的硬件与固件能力；键盘没有的能力，本规范不要求实现。
>
> **总原则（2026-12-04 定稿，8 层方案）：原厂 Fn 层保持原厂，本项目只加一层覆盖。**
> 原厂 Fn 层（Mac 1 / Win 3）**不再逐键重定义**，也不再要求两档一致；
> vim 开启时按 Fn = `VIM_FN`，临时切到 **ENHANCED_FN(15) > 原厂 Fn(1/3) > BASE(0/2)** 的层栈，
> 15 层只放本项目要覆盖的键（音量 / 亮度 / Fn+Caps / 逃生键），其余 `KC_TRNS` 放行原厂。
> 这样原厂的 F 区、BLE、电量、复位、睡眠、侧灯、RGB、厂商量子码全部原样可用，
> 本项目只改「必须改」的几颗键（原厂 Win 档 Fn+方向是 RGB，本项目要音量/亮度）。

> **裁决演进**：2026-12-04 早先「重新定义 Fn 层、两档同一套」的方案**作废**（它要重写整层、
> 还得维护两档一致）；以本节的 8 层增强 Fn 方案为准。旧 `fn_reparse_process()` 物理位置重解析
> 同时删除——层栈原生解析已经够用（§2.0.0a）。

## 二.0 底排约定（Space 右侧）

> **硬件适配前提**：fn 层与鼠标模式都按「逻辑位置」写 keymap，不按物理键名。
> 采用本约定后，绝大多数键盘无需调整物理键位；仅个别键盘需按下表对齐逻辑键码。

```
  Space 右侧（非方向键）从左到右：Alt、Fn、Menu、Ctrl
    Menu 仅当右侧 4 个键位时存在
    Ctrl 当右侧 ≥3 个键位时存在

  右侧（非方向键）数   从左到右
  ──────────────────────────────────────
  2                    Alt  Fn
  3                    Alt  Fn  Ctrl
  4                    Alt  Fn  Menu  Ctrl

  「Alt 位」是逻辑位置，不是物理键名：
    Win 档 → KC_RALT
    Mac 档 → KC_RCMD（右 Command，MOD_RGUI）
    右 Cmd / 右 Alt 只是普通修饰键，**不是 Mac/Win 切换键**

  鼠标入口固定在「Alt 位」：
    短按（< 200ms）→ 进出鼠标模式
    长按（≥ 200ms）→ 当修饰键（Win 档: RAlt / Mac 档: RCmd）

  例（Air75 V2，左三键随 Mac/Win 档不同）：
    Mac 档底排（左→右）：Ctrl / Opt(LAlt) / Cmd(LGUI) / Space / Cmd / Fn / Ctrl / ← / ↓ / →
    Win 档底排（左→右）：Ctrl / Win(LGUI) / Alt(LAlt) / Space / Alt / Fn / Ctrl / ← / ↓ / →
    Space 右侧非方向键：Cmd|Alt / Fn / Ctrl（3 个）→ Alt 位 = 第一个 Cmd|Alt

  Air75 V2 的 Mac/Win 档：
    SYS_MODE_PIN（config.h:21，C1）是机身侧面**物理拨动开关**；
    ansi.c 按开关状态 default_layer_set(1<<0)（Mac）/ default_layer_set(1<<2)（Win）
    （文件内 175/178、307/315、377 等几处都会在拨档变化时同步），
    不是右 Cmd；本项目保留该开关，两档各一套层，**不做 Win→Mac 映射**：
      Mac 档：BASE=0、FN=1（底排 Ctrl / Opt / Cmd）
      Win 档：BASE=2、FN=3（底排 Ctrl / Win / Alt）
    Caps 位 [3,0]：原厂两档都是 KC_CAPS；本项目**规格**要求两档 BASE 都写 KC_LCTL
    （Caps=Ctrl，Caps Lock 不保留，见 §1.2 / §2.0.0）。
    **实现状态（2026-12-03 已修）**：Mac 档（层 0）与 Win 档（层 2）两档 BASE 均已写 `KC_LCTL`
    （以代码 `keymap.c` 层 2 的 Caps 位 = `KC_LCTL` 为准）；早期交付固件 final10 的 Win 档曾表现为原生 Caps Lock，现已修复。
    规格不变：两档都必须 Caps=Ctrl。
    vim 代码按 default_layer 动态取 BASE/FN
    （vim_cfg.win_base_layer = 2、vim_cfg.win_fn_layer = 3，见 §2.0.0 / §4.5a）。
    右 Cmd 位（Mac 档 RCmd / Win 档 RAlt）让位给鼠标入口：
    短按进鼠标模式、长按发修饰（Mac: RCmd / Win: RAlt）
```

**统计口径**：

- 只统计 Space 右侧的**非方向键**；含原生方向键的键盘，方向键位不动
- 右 `Shift` 通常在上一行，不计入
- **左三键随 Mac/Win 档不同**（Mac: Ctrl / Opt / Cmd；Win: Ctrl / Win / Alt），
  不在本约定的统计范围内，但 keymap 必须按档写对（照抄原厂各档底排）
- 本约定只约束 Space 右侧非方向键的逻辑键码

## 二.1 基础规则

```
  规则 1 ──→ 原厂 Fn 层（1/3）保持原样，本项目不逐键重定义、不要求两档一致
  规则 2 ──→ vim 开启时 Fn 位 = VIM_FN：临时切 15 > 原厂 Fn(1/3) > BASE(0/2)
  规则 3 ──→ ENHANCED_FN(15) 只放本项目要覆盖的键（§二.3），其余 KC_TRNS 放行原厂
  规则 4 ──→ 原厂没有、本项目也做不到的，不做也不假装做
  规则 5 ──→ F1-F12 的稳定入口是右 Shift+数字（§二.6）；Fn+数字行保持原厂
             （Air75 原厂是 BLE/2.4G 通道，不是 F 区——本项目不覆盖、也不改回 F 区）
```

> **本层的边界**：15 层不是「新的完整 Fn 层」，只是一张**覆盖表**。
> 任何「15 层里没写」的键都必须写 `KC_TRNS`，让它落到原厂 Fn 层；
> 写成 `KC_NO` 会把原厂 Fn 的同位置功能挖掉。

## 二.2 硬件前提

```
  项            需要键盘具备
  ────────────────────────────────────────────────────────────────
  Fn 层          有 Fn 键，且固件支持对应层（Air75 V2：Mac 1 / Win 3）
  F1-F12         无特殊要求（标准键码）；由 右 Shift+数字 提供（§二.6）
                 原厂 Fn 层若在数字行是 F1-F12 则原样保留；Air75 原厂是无线通道
  音量/亮度      键盘能发媒体键（KC_VOLD/VOLU/BRIU/BRID）；
                 本项目在 ENHANCED_FN(15) 用它们覆盖原厂 Fn 方向键
  电量           无线键盘，能读电池电量；按原厂键位（本项目不改）
  蓝牙/无线      三模键盘，由厂商固件处理；按原厂键位（本项目不改）
  初始化         键盘原厂的初始化/恢复出厂键（Air75 V2 为 DEV_RESET，厂商实现）
  bootloader     键盘原厂固件自带 bootloader 键位（本规范不修改、不覆盖）；
                 Air75 V2 为按住 Esc 插线进 DFU，不经过 keymap
  休眠/唤醒      无物理开关、非 USB 有线时才有意义；唤醒键由布局决定
  RGB            键盘有 RGB 灯；RGB 速度/RGB_TEST 保持原厂键位
```

> 底排布局不满足 §二.0 的键盘，先对齐逻辑键位；鼠标模式的入口就是该 **Alt 位**（§三.1）。

## 二.3 键位

**ENHANCED_FN(15)：本项目只覆盖下面这些键，其余一律 `KC_TRNS` 放行原厂 Fn。**

```
  【15 层覆盖（本项目定义）】
    Fn+←         音量减（KC_VOLD）
    Fn+→         音量加（KC_VOLU）
    Fn+↑         屏幕亮度加（KC_BRIU）
    Fn+↓         屏幕亮度减（KC_BRID）
    Fn+Caps      开关 vim（VIM_TOGGLE）
    H / V / M    逃生键
                 （方案原文只给「逃生键」三字：用途是 Fn 按住时的应急出入口；
                   具体映射与键码待实现承接报告细化，本 README 不臆造）

  【其余全部 KC_TRNS → 原厂 Fn 层（1/3），本项目不改】
    Fn+数字行          原厂映射（本项目不覆盖；旧文档称 Air75 原厂为 BLE/2.4G，
                       需真机核对——不把「原厂是 F 区」当既定事实）
    Fn+其余字母/组合   原厂映射，本项目不逐一列举、也不搬位置
    Fn+空格            原厂电量
    Fn+[ / ] / \      原厂复位 / 睡眠 / 电量
    Fn+M               原厂侧灯控制层 MO(4)
    Fn+, / Fn+.       原厂 RGB 速度
    Fn+C               原厂 RGB_TEST
    Fn+B               原厂电量数字
    顶排物理 F 键、媒体键、bootloader 组合键、厂商量子码
```

> **两档不再要求一致**：15 层是两档共用的覆盖表，落在哪一档的 Fn 层上由当前
> `default_layer` 决定（Mac 1 / Win 3）。原厂两档 Fn 的差异全部保留，这是 8 层方案
> 相对「重定义整层」的收益。
> **实现位置**：`keymap.c` 层 15（静态编入）；`vim_cfg.enhanced_fn_layer = 15`。
> 数字行 = 第 2 排（`~ 1..0 - = Backspace` 那一行），不是顶排物理 F 区。

## 二.4 处理顺序

**Fn 走层栈，不走物理位置重解析**（15 > 原厂 Fn 1/3 > BASE 0/2）：

```
  按键按下后按这个顺序判断（process_record_user 钩子）
    │
    ├── 0. bootloader 键位（最高优先级，本规范完全不介入）
    │        若键盘原厂有该组合；Air75 V2 为按住 Esc 插线进 DFU，
    │        不经过 process_record，本规范天然不介入
    │
    ├── 1. 右 Shift + 数字/-/= → F 区（§二.6）
    │        入口第一判，优先级最高，任何模式都成立
    │
    ├── 2. VIM_FN（vim 开启时的 Fn 位）
    │        press：saved_mode_layer = get_highest_layer(layer_state)
    │               layer_move(BASE) → layer_on(Fn) → layer_on(15)
    │        release：layer_off(15) → layer_off(Fn) → layer_move(saved_mode_layer)
    │        用 fn_temporary_switch 标志区分「模式切换」与「Fn 临时切走」
    │
    ├── 3. Fn 按住期间：QMK 原生按 15 > 原厂 Fn > BASE 解析
    │        15 层有定义 → 发覆盖键（音量/亮度/VIM_TOGGLE/逃生键）
    │        15 层是 KC_TRNS → 原厂 Fn 层；原厂也没有 → BASE
    │        厂商量子码由 QMK 原生处理，本项目不拦截
    │
    └── 4. vim 逻辑（只在 vim 开启且模式层生效时接管）
```

**VIM_FN 实现骨架**：

```c
case VIM_FN:
    if (record->event.pressed) {
        fn_temporary_switch = true;                 /* 告诉 layer_state_set_user 别清 count */
        saved_mode_layer = get_highest_layer(layer_state);
        layer_move(cfg_base_layer());
        layer_on(cfg_fn_layer());
        layer_on(cfg_enhanced_fn_layer());          /* 15 */
    } else {
        layer_off(cfg_enhanced_fn_layer());
        layer_off(cfg_fn_layer());
        layer_move(saved_mode_layer);               /* 边界见下 */
        fn_temporary_switch = false;
    }
    return KV_CONSUMED;
```

```
  layer_state_set_user 里的分流：
    fn_temporary_switch == true  → 这是 Fn 的临时整栈切换：
                                   不清 count、不清 g_pending、不重算模式缓存
    fn_temporary_switch == false → 这是用户切模式（TO）：
                                   清 count、清 g_pending、刷新模式相关状态

  释放时的边界（实现补充，2026-12-04，待用户确认）：
    Fn 按住期间若按了 Fn+Caps 关掉 vim（VIM_TOGGLE），saved_mode_layer 已无意义；
    release 时若 vim 已关闭，恢复目标改为 cfg_base_layer()，不得回到 vim 模式层。
    实现：VIM_TOGGLE 分支里若 fn_temporary_switch 为真，同时把 saved_mode_layer
    置为 cfg_base_layer()。
```

> **不需要 `fn_reparse_process()`**：15 层就是普通层，QMK 原生按层号从高到低找第一个
> 非 `KC_TRNS` 的格；原厂 Fn 层的厂商码由 QMK 自己的 `process_record` 处理。
> **不需要 `vim_move_layer_or_defer`**：Fn 按住时 vim 模式层已被 `layer_move` 切走，
> 任何 `TO()` 都发不出来（键都落到 Fn/BASE）。
> 原厂 keymap 里没有、本项目也确实做不到的键，不做也不假装做——§二.1 规则 4。

## 二.5 与其他模块的关系

```
  vim 执行层 ─→ Fn 层按键不经过 vim 执行层（Fn 按住时 vim 模式层已切走）
  Caps ──────→ BASE 两档 Caps=Ctrl（§1.2）；Fn+Caps = VIM_TOGGLE（在 15 层）
  RGB ───────→ Fn+, / Fn+. / Fn+C 保持原厂（本项目不覆盖）
  鼠标 ──────→ Fn 层无鼠标键；H/V/M 逃生键的具体映射待细化
  F 区 ──────→ 任何模式下 右 Shift+数字 = F1..F12（§二.6）；Fn+数字行保持原厂
  层栈 ──────→ 15 > 原厂 Fn(1/3) > BASE(0/2)，见 §2.0.0 §十 / §二.4
```

## 二.6 F 区入口：右 Shift + 数字（任何模式）

> 为什么需要：Fn+数字行在原厂是无线通道（Air75），本项目不改回 F 区；右 Shift+数字是
> 不依赖 Fn 的 F 区入口。
> F1–F12 的入口因此独立于 Fn 层，任何模式（Insert / Normal / Visual / VLINE / 鼠标）都成立。

```
  右 Shift + 1..9、0   → F1..F10
  右 Shift + -         → F11
  右 Shift + =         → F12
  右 Shift 本身剥离，不向宿主残留 Shift（F 键不带 Shift）
```

```c
/* process_record_user 入口第一判（§2.0.0 五） */
if (record->event.pressed && (get_mods() & MOD_MASK_RSFT)) {
    int fkey = rsft_digit_to_fkey(record->event.key);
    if (fkey) {
        uint8_t saved = get_mods();
        del_mods(MOD_MASK_RSFT);
        tap_code16(fkey);
        set_mods(saved);
        return false;
    }
}
```

> 该组合只由右 Shift 触发；左 Shift+数字保持宿主原生行为（数字符号），不参与 F 区。
> 与 Fn 层互不影响：Fn 按住时仍按 §二.4 走层栈（原厂 Fn 的数字行映射）；右 Shift+数字不需要 Fn。
> **优先级**：高于任何层映射、高于 VIM_PASSTHRU 重解析、高于 g_pending 判定。
> 代价：右 Shift 下 4/6 不再是 `$`/`^`（发 F4/F6）；要打 `$`/`^` 请用左 Shift。
# 三、鼠标模式

鼠标模式是**独立模式层**（`mouse_layer`），与 Normal / Visual / Visual-Line 并列
（Insert 就是 BASE 层 0/2，没有独立的 vim 层）。
进入前记下当前**模式**，退出时切回该模式对应的层——这是全文唯一不按「切层就彻底切走」
处理的地方（别的模式切换不需要知道「从哪来」，只有鼠标模式要）。
从 `g` / 操作符 / 缩进等临时层进入时，**丢弃未完成命令、不恢复临时层**，
退出回父模式层（Normal / Visual / VLINE）。

## 三.1 进出

> **200ms 判定怎么做**：底排 Alt 位按下时先不发键，只记时间戳与「已按下」；
> 在 `matrix_scan_user`（`vim_keymap_common_task()`）里检查是否已超过 200ms：
> 超过则补发该修饰键按下（Win: RAlt / Mac: RCmd）；未超过就抬起时判定为「短按」，切换鼠标模式。
> 这是全文唯一需要周期检查的地方，原因：短按/长按必须在按住期间区分。
> （鼠标 Space 的「长按拖动」不需要周期检查：按下即按左键、松开即释放，按住期间天然是拖动。）

```
  底排 Alt 位 短按（< 200ms） ──→ 进/出鼠标模式（不输出键）
  底排 Alt 位 长按（≥ 200ms） ──→ 当修饰键（Win: RAlt / Mac: RCmd）
  vim 关闭时                ──→ 立即当普通修饰键，无 200ms 判定，不进入鼠标模式
  退出                      ──→ layer_move(进入前模式对应的层)
                                 （g/操作符/缩进等临时层按父模式处理，未完成命令丢弃）
```

> 可从 Insert / Normal / Visual / VLINE 以及 `g` / 操作符 / 缩进临时层进入；
> 进入时 `kv_set_mode(MOUSE)` 丢弃未完成命令，**从 Visual / VLINE 进入时另存选区模型**，
> 退出回到同一可视模式时恢复（否则往返一次后下一次 `j/k` 的选区范围会错）。
> 底排 Alt 位的 press 不参与「修饰键按下即退出」的规则，否则永远等不到 200ms 判定。

## 三.2 键位（`mouse_layer`）

```
  h j k l ──→ 指针 左/下/上/右（MOUSE 层 14 直接映射 MS_LEFT/MS_DOWN/MS_UP/MS_RGHT）
  方向键 ← ↓ ↑ → ──→ 指针 左/下/上/右（与 h j k l 等价，不退出鼠标模式）
  左/右 Shift+J ──→ 滚轮向下（运行时按物理修饰影子判定；见三.3）
  左/右 Shift+K ──→ 滚轮向上（同理）
  Space ────→ 左键：按下即按住左键，松开即释放（无阈值；按住期间移动即拖动，短按即单击）
  Enter ────→ 右键
  右 Shift+数字 ──→ F 区（F1..F12，任何模式都生效，鼠标模式内也不退出）
```

> **方向键解析（必须按物理位置，不可只看 keycode）**：物理方向键在 MOUSE 层里可能落到
> `KC_TRNS`（穿透到 BASE 的 `KC_LEFT/…`），也可能被 MOUSE 层映射成 `MS_WHL*`
> （本键盘 MOUSE 层 14 把物理 ↑/↓ 位写成滚轮旧映射 `MS_WHLU`/`MS_WHLD`）。所以 press 与 release 都要**先按物理位置**
> 查 BASE 层得到 `KC_LEFT/DOWN/UP/RGHT`，再映射为 `MS_LEFT/DOWN/UP/RGHT`，并用同一物理位置配对；
> 这一步必须排在 `is_mouse_key()` 之前，否则方向键会被当成「其它键」退出鼠标模式、或被当成滚轮。
> `h/j/k/l` 仍由 MOUSE 层映射为指针；只有 `Shift+J/K` 是滚轮（§三.3）。
> MOUSE 层（14）的 ↑/↓ 旧滚轮映射由上面的物理位置解析在运行时覆盖，不需要改 keymap。

## 三.3 滚轮（运行时判断）

```
  按住 Shift（物理修饰影子 vim_glue_mods() 判定）时：
   ├── J ──→ 滚轮向下（MS_WHLD）
   └── K ──→ 滚轮向上（MS_WHLU）
```

> **鼠标 Shift 态用运行时判断**：MOUSE 层把 J/K 解析成 `MS_DOWN`/`MS_UP`，
> 所以 glue 收到的是这两个码，不是 `KC_J`/`KC_K`；收到时若 Shift 成立就改发
> `MS_WHLD`/`MS_WHLU`。**不要按物理键位去匹配 J/K**（以后若有别的键映射到
> `MS_DOWN`/`MS_UP`，也应同样按 Shift 转滚轮）。
> Shift 判定读**物理修饰影子** `vim_glue_mods()`（与 §4.3 同源：影子 = 物理按压，
> 不依赖系统 mod）；`get_mods()` 在 Fn/异常路径可能被吞，不用它做主判断。
> 修饰键不吞（见 §2.0.0 §五），所以影子能记到按下/松开。

> **同 scan 竞态（§4.3a 的具体场景）**：Shift 与 J/K 在同一个 matrix scan 内按下时
> （手速快），QMK 按行序处理，J/K 所在行先于 Shift 行，影子与 `get_mods()`
> 都还看不到 Shift，去抖后的 matrix 也可能尚未确认。实现必须再读**物理 raw
> matrix**（去抖前）的 Shift 位补判；顺序路径（Shift 已按住/已松开，跨 scan）
> 仍由影子判定，行为不变。

## 三.4 退出规则

```
  左/右 Shift ──→ 不退出（正常发给宿主；Shift 由物理修饰影子判定，同 scan 按 §4.3a 补判）
  右 Shift+数字 ─→ F 区（§2.9），不退出鼠标模式；数字不按「其它键」处理
  Caps → 两档 BASE 都映射为 Ctrl（§1.2），所以与 Ctrl 相同：按下即退出，并重新识别为 Ctrl
  Ctrl/Alt/Gui ─→ 按下即退出：松开所有鼠标键/指针/滚轮，回原模式，并重新识别该修饰键
  方向键 ← ↓ ↑ → ─→ 指针移动，不是「其它键」：按住持续移动，松开停止
  其它任意键 ───→ 立即退出：松开所有鼠标键/指针/滚轮，回原模式，并重新识别该键码
```

> 「重新识别该键码」必须在退出动作里做：否则为退出而吃掉的那个键会丢失。
> 退出时若返回 Visual / VLINE，恢复进入时保存的选区模型；Esc 退出不走这条路径，
> 不恢复选区（下一次 Visual 从干净状态开始）。

# 四、技术设计

## 4.1 成对发键（无队列）

```
  一条命令 = 一串按键动作
  每个动作成对发出：press 立即 → release 紧跟
  被消费的 press 进消费栈；release 到来时在栈里找同键，找到就抵消（不发给宿主）
```

- **没有队列**：不积压、不延迟、不需要后台任务排空
- **命令只在 press 执行一次**：所有 VIM_* 模式/命令键码在按下时处理并压入消费栈；
  松开只做出栈匹配，绝不重复执行——否则命令键按下瞬间切层后，
  同一颗键的松开会被新层再解析一次，命令执行两遍
  （物理修饰键不在此列：它们不吞、按下/松开都交给 QMK，见 §2.0.0 §五）
- **不依赖周期钩子**：所有发键都在按键事件里同步完成；**唯一**周期钩子是鼠标底排
  Alt 位的 200ms 短按/长按判定（§三.1）。**鼠标 Space 不走该判定**——按下即按住，
  松开即释放（裁决 2026-12-03：无 200ms）
- **Ctrl+数字直接发宿主 chord**：NORMAL 空闲态下 `Ctrl+1..9` 不做「候选扣留」，
  按下即按宿主和弦同步发出——不等待下一个键、没有 500ms 超时、不参与 count
  （裁决 2026-12-03「Ctrl+数字 → 直接宿主 chord」）。数字计数只走 `VIM_1..VIM_9`，
  与物理 Ctrl 组合无交集
- **必须清修饰再发**：发键前 `del_mods(get_mods())` 清掉用户按着的**全部物理修饰**
  （Ctrl/Shift/Alt/GUI）——否则 `Ctrl+f` 会发成 `Ctrl+PGDN`、`D` 会发成 `Ctrl+Shift+X`。发完恢复
  **唯一例外**：归一化后的方向键（VIM_H/J/K/L）**保留 Ctrl/Alt/GUI、只清 Shift**——
  否则用户直接按方向键时的 `Ctrl+←` 会被清修饰抹掉；无方向键键盘上的
  `Ctrl+h = Ctrl+←`、`Win+h = Win+←` 也依赖这一条（见 §2.3 / §4.5）
- **单报告和弦**：修饰键 + 键合并为一份报告（治真机「p 多 v」/ 无线丢报告）

## 4.2 消费栈（被吞掉的键怎么记住松开）

**要解决的问题**：

```
  有些键被固件拦下来、不发给电脑（叫「吞掉」）。
  如果只吞「按下」不吞「松开」，电脑会收到一个「只松开、没按下」的怪事件，
  按键状态会卡住。所以要记一份清单：哪些键的按下被吞了，松开也要一起吞。
  （修饰键不吞，见 §2.0.0 §五；消费栈管的是被吞的 vim 键与层键。）
```

**怎么做**：

```
  按下被吞 ──→ 把物理位置压进清单（栈；可附带按下时的层键码/释放动作）
  松开到来 ──→ 在清单里找同一个位置
                 ├── 找到 ──→ 出栈；有释放动作先执行，这次松开也不发给电脑
                 └── 没找到 ──→ 正常交给键盘
```

- 清单里存**物理按键位置**（matrix 行列），不存层解析后的键码——
  否则按下时在 A 层、松开时已切到 B 层，两者解析结果不同，匹配不到
- 匹配**只用物理位置**；栈项里的层键码只作为「出栈释放动作」的参数，不参与匹配
- 栈项可带**释放动作**：Fn 层处理遇到的层键（MO/LT/TO）在出栈时执行对应 layer_off/恢复；
  需要 release 的自定义码在出栈时把 release 转发给 `process_record_quantum`；
  普通被吞键与基础键的释放动作为空（Fn 见 §2.0.0 §十：15 > 原厂 Fn > BASE）
- 松开时用**按下时缓存的层**解析（QMK 的 source-layer 机制）；
  因此不能开启 `STRICT_LAYER_RELEASE`，也不要用 `process_record_nocache`
- **深度不是单一数值**：主配对表 32 项（`PAIR_CAP = 32`；被吞的普通键与 VIM_* 都走它），
  另有三个独立的转发/派发栈：Fn 层 8 深（`FN_STACK`）、右 Shift+数字 8 深（`RS_STACK`）、
  重识别键（VIM_PASSTHRU / 层键）转发 4 深（`REID_STACK`）。
  重识别栈只有 4 深：同时按住 5 个被重识别的键时，最先按下的那个可能配对失败（漏 release），
  属已知限制；其余两个转发栈 8 深（实战很少超过 4）
- 主配对表满时**不再压入**——宁可多放行一个松开，也不能把有效项挤掉
- 用**按物理位置查找的固定表**配对，不是按键码表、也不是后进先出的栈：
  匹配与按下/松开顺序无关，同一个物理位置再次按下只记一次

## 4.3 修饰影子（主判断来源）

**影子是什么**：固件自己记的一份「现在物理上还按着哪些修饰键」的副本
（**物理按压记录**，与系统 mod 状态无关）。

**为什么必须以它为主判断**：

```
  **原厂 Fn（myfn）路径会吞修饰**，被吞的修饰不会反映到 get_mods() 上：
  Fn 相关的按下/长按路径里 get_mods() 可能为 0，甚至已被前一条命令清掉。
  所以「Shift 是否按着」「Ctrl/Alt/GUI 是否按着」这类判定**不能读 get_mods()**，
  一律读影子（vim_glue_mods()）。

  get_mods() 只承担发键前的隔离/恢复（§4.1 的 del_mods + restore）；
  判定逻辑不读 get_mods()，也不与影子交叉校验，一律以影子为准
```

**影子是哪些判定的来源**（当前实现）：

```
  Ctrl/Alt/GUI 宿主和弦总闸、NORMAL 空闲态的 Ctrl+数字判定
  NORMAL 的 Shift 大写判定（dd、Shift+J/K）
  is_shift_held / is_ctrl_held（glue 对外查询）
  （8 层方案没有修饰层；影子只服务 Shift/Ctrl 判定与宿主和弦）
  全部读 vim_glue_mods()，不读 get_mods()
```

**更新时机**：在 `process_record_user` 入口调用 `vim_glue_mod_update(keycode, pressed)`，
按**解析后的 keycode**（`KC_LCTL..KC_RGUI` 与 `QK_LAYER_MOD..QK_LAYER_MOD_MAX`）
置位/清位——不是按 `record->event.key` 的物理行列。局限：某层若把非修饰物理位置映射成
`KC_LSFT`，影子会置位，与「物理按压」语义有偏差；Caps 位仍按物理位置单独识别
（§1.2，两套识别方式并存，Caps 不走影子）。

**怎么记**：

```
  物理修饰键（左/右 Ctrl、Shift、Alt、GUI）──→ 按下置位、松开清位
  LM 层修饰（LM(层, 修饰)）───────────────→ 同样置位，因为它真的按住了修饰键
  修饰键本身不吞：按下/松开都原样发给宿主；影子记录的是按压事实，
  不因「宿主是否收到」而改变
```

**同 scan 的补充**：影子也要等 `process_record` 才更新，同一次 scan 内来不及，
所以另有 §4.3a 的 raw matrix 兜底（影子不能替代 raw matrix）。

## 4.3a 同 scan 修饰键可见性（raw matrix 兜底，强制）

```
  问题    QMK 一次 matrix scan 是「自顶向下、逐行」处理的；8 层方案没有修饰层，
          Shift/Ctrl 完全来自 get_mods()/影子，而它们的更新发生在 process_record
          （同一次 scan 内）与 matrix_scan_user（整次扫描之后）。
          修饰键的按下/松开若与目标键落在同一次 scan：get_mods() 与影子都可能还是旧值；
          去抖后的 matrix 还可能晚一拍。
  后果    dd：松开 Shift 与第一次 d 同 scan → d 仍被判成大写 D，
          进不了 D_OP，dd 偶发失效（2026-12-03 真机）。
          Shift+J/K：Shift 与 J/K 同 scan → 仍按指针移动，偶发不滚轮（同日真机）。
          Visual/VLine 同理：Shift 与 V/移动键同 scan → Shift 状态读到旧值，
          Shift+D/C 可能按普通 d/c 执行（裁决：一并兜底）。
  规则    1) 凡是「同一次 scan 内的修饰状态会改变键码解析」的判定，必须在
             影子/层位之外，额外读物理 raw matrix（去抖前）的修饰键位补判；
          2) raw matrix 只补判：顺序路径（修饰已按住/已松开，跨 scan）仍以影子为准，
             行为不变；
          3) raw matrix 读取必须封装成可替换钩子（如 vim_raw_matrix_is_on /
             vim_raw_matrix_modeled）；主机测试夹具没有矩阵几何时退回顺序语义，
             不能假装 raw 存在；
          4) 必须覆盖四类：NORMAL 的 Shift 层重解析（dd）、鼠标 Shift+J/K、
             NORMAL 的 Ctrl/Alt/GUI 同 scan 和弦（3+Ctrl/Alt+Shift+J）、
             VISUAL/VLINE 的 Shift 层重解析（Shift+V、Visual 内 Shift+D/C）；
          5) raw matrix 只用于「按键事件」路径，不要在周期任务里当状态机输入。
  为什么影子不够
          影子记的是「已进入 process_record 的物理按压」，同 scan 的修饰事件
          可能还没进回调；所以影子不能替代 raw matrix（§4.3）。
```

## 4.4 无队列（两个上限，不是队列）

- 没有 emit 队列，因此**没有队列容量、没有溢出策略**
- 一条命令的键数由命令本身决定（`9dd` = Home + Home + Shift+Down×8 + Shift+End
  + Shift+→ + Ctrl+X ≈ **13 个按键动作 / 26 份报告**，见 §4.7）
- 发键预算的上限只有**两个**：
  - **REC_MAX = 64**：计数插入（`3i` 等）的录制容量常量（内存保护）；超限后的
    插入行为（只插一遍、仍补左移）见 §3.3.6，本节只定义常量
  - **250 个按键动作**：单条命令的软上限（`KV_CMD_KEY_BUDGET`，防失控的保护值，
    见 §3.3.9），到达后同向移动不再扩展，而不是丢键错乱
    （历史队列容量 256 已废弃，勿再按 256 计算键数）
- 两个上限互不替代：REC_MAX 管「录制文本的长度」，250 管「一条命令一次发多少动作」
- 本节不含移动/选区跨度上限：Visual / Visual-Line 的光标偏移另有封顶
  `KV_VCHAR_MAX_OFF = KV_VLINE_MAX_OFF = 100`（行选/字符选跨度最多 100），
  会直接收窄 `99j` / `V99j` 的可达范围

## 4.5 归一化（计数如何生效）

```
  KC_LEFT / KC_H  ──→ VIM_H
  KC_DOWN / KC_J  ──→ VIM_J
  KC_UP   / KC_K  ──→ VIM_K
  KC_RGHT / KC_L  ──→ VIM_L
```

**为什么需要它**：普通模式层把 `h/j/k/l` 映射成方向键（这样能按住连续移动）。
glue 收到这四个值后**归一化回 VIM_H/J/K/L**，于是：

```
  没有 count ──→ 原样发宿主方向键（原生连发，手感不变）
  有 count   ──→ 按 count 重复发 N 次（3j = 下移 3 行）
```

- **归一化，不是反解**：同一条规则同时覆盖「层映射来的箭头」和「用户直接按方向键」
- **方向键保留修饰**：发 VIM_H/J/K/L 对应的箭头时，保留物理 Ctrl/Alt/GUI、只清 Shift；
  有 count 重复时同样保留（否则 `Ctrl+←` 会变成纯 `←`，见 §4.1 的例外；
  无方向键键盘上的 `Ctrl+h` 也依赖这条）
- 操作符层里收到方向键或原键都能当目标（`dl` 与 `d→` 等价）
- `x`/`X` **不做归一化**：它们在普通模式层用 `VIM_X` / `VIM_X_UPPER` 交 glue，
  不直接映射成 Delete/Backspace（否则 `3x` 无法按次数重复）
- **数字不参与归一化**：`VIM_1..VIM_9` 只记 count；物理 `Ctrl+数字` 走 §4.1 的
  宿主 chord 直发路径，两者互不影响

## 4.5a 发键接口与配置头（实现骨架）

**发键接口**（glue 对外的全部能力）：

```c
void vim_emit_key(uint16_t kc);                  /* 发一个键：按下 → 抬起 */
void vim_emit_key_n(uint16_t kc, uint8_t n);     /* 同一个键重复 n 次 */
void vim_emit_chord(uint16_t mods, uint16_t kc); /* 修饰 + 键合成一份报告 */
void vim_emit_seq(const uint16_t *seq, uint8_t len); /* 一串键，按顺序发 */
void vim_emit_mod_on(uint16_t mod);              /* 按住某个修饰（后续发键保留它） */
void vim_emit_mod_off(uint16_t mod);             /* 松开该修饰 */
void vim_emit_clear_mods(void);                  /* 发键前清物理修饰 */
void vim_emit_restore_mods(void);                /* 发完恢复 */
```

**规则**：

```
  单键/和弦类（key / key_n / chord / seq）内部先 clear_mods、发完 restore，调用方不用管
  clear/restore_mods 只服务于「自己管理修饰」的路径：调用方用了 mod_on/mod_off 就由调用方
  成对清/恢复，避免内部再清一次把 mod_on 按住的 Shift 清掉（§4.7 多行选择）
  clear_mods 只清「用户物理按着的修饰」，不动 emit 自己用 mod_on 按住的修饰
  单报告和弦走 chord()，不要拆成两份报告
  连续发同一键时用 key_n()，中间必须让宿主收到完整的一按一抬
  多行 Shift 选择（§4.7）可用 mod_on(MOD_LSFT) … mod_off(MOD_LSFT) 一直按住，
  也可用逐次「Shift+方向」和弦；都不要靠物理 Shift
```

**配置头**（层号在这里定，不在文档里写死）：

```c
typedef struct {
    uint8_t base_layer;                    /* 0  Mac 档原厂打字层 */
    uint8_t fn_layer;                      /* 1  Mac 档原厂 Fn 层 */
    uint8_t win_base_layer;                /* 2  Win 档原厂打字层（0xFF = 无 Win 档） */
    uint8_t win_fn_layer;                  /* 3  Win 档原厂 Fn 层（0xFF = 无 Win 档） */
    uint8_t side_light_layer;              /* 4  原厂侧灯层（Fn+M 的 MO(4)，0 = 无） */
    uint8_t normal_layer;                  /* 8  普通 */
    uint8_t delete_op_layer;               /* 9  d */
    uint8_t change_op_layer;               /* 10 c */
    uint8_t yank_op_layer;                 /* 11 y */
    uint8_t visual_layer;                  /* 12 字符选 */
    uint8_t visual_line_layer;             /* 13 行选 */
    uint8_t mouse_layer;                   /* 14 鼠标 */
    uint8_t enhanced_fn_layer;             /* 15 增强 Fn（覆盖原厂 Fn） */
} vim_cfg_t;
```

**约束**：
- 所有字段值必须两两不同（编译期 `_Static_assert` 或运行期启动检查）
- **BASE/FN 按 `default_layer` 动态取**：`cfg_base_layer()` 在
  `layer_state_cmp(default_layer_state, win_base_layer)` 为真时返回 `win_base_layer`，否则返回 `base_layer`；
  `cfg_fn_layer()` 同理（见 §2.0.0 的层序）。**不得在 `default_layer_state_set_user`
  里把 Win 默认层映射回 Mac**——否则拨到 Win 档仍用 Mac 键位，Win/Alt 物理位置错乱
  （2026-12-03 实机返工的根因）
- `0xFF` 哨兵（无 Win 档）**不参与两两不同检查**；`cfg_base_layer()` / `cfg_fn_layer()`
  遇 `0xFF` 直接返回 Mac 侧字段，**不得**拿 `0xFF` 去 `layer_state_cmp`
- 8 层方案没有修饰层：Shift/Ctrl 用 `get_mods()`，不再 `layer_on/off`（旧 17/18/19/26/29 已删除）
- 层号范围 0-15 本项目实际使用（`LAYER_STATE_32BIT` 仍开，16-31 空置；VIA 只寻址 0-7，vim 8-15 静态）
- 鼠标 Shift 滚轮不走层：在 `mouse_layer` 内读物理修饰影子 `vim_glue_mods()`（详见三.3）
- **鼠标方向键 = 指针移动**：按物理位置解析成 `KC_MS_LEFT/DOWN/UP/RGHT`，按住持续移动、
  不退出鼠标模式（§三.2）；**鼠标 Space 按下即按住左键**（拖动），松开释放——
  **不做 200ms 判定**，不需要计时器（§三.1）
- **增强 Fn 层（15）**：原厂 Fn 层（1/3）不动；`VIM_FN` 临时切 `15 > 1/3 > 0/2` 层栈
  （§2.0.0 §十 / §二.4），不再有 `fn_reparse_process()`
- 运行期状态（不在配置头里，**非全集**）：`vim_enabled`、`count`、`last_yank_kind`、
  `mouse_mode`（进入前记录的模式层）、`esc_press_ts`（§1.1 的 3s 宽限）、
  底排 Alt 位 200ms 计时（§三.1）、修饰键影子（§4.3）、消费栈；层号与它们无关

## 4.5b 执行表（键码 → 要发的按键序列）

**两条总规则**：

```
  规则 1  **优先**拆成两个键码（如 VIM_DOLLAR / VIM_VIS_DOL）；
          但操作符 **允许按模式分支**（如 VIM_VIS_D/C 同时服务字符选与行选）——
          拆开会长出 6 个新码，得不偿失；VIM_D_UPPER/C_UPPER 现为 NORMAL 专用
  规则 2  可视模式的移动一律用 VIM_VIS_* 专用键码，不用静态层映射
          ——否则 glue 收不到，count 无法生效
```



**这是给实现者的核心表**：每个键码收到后，glue 要按这里的序列发键。
`N` = 计数（默认 1）；`↓/↑` 表示按下/松开；发键前一律先清物理修饰（见 §4.1；
例外：归一化方向键保留 Ctrl/Alt/GUI，见 §4.5）。
`Home,Home` 连写两次：第一次到「首个非空白」，第二次到列 0（宿主 Home 的两种语义）；
所有需要**绝对列 0** 的序列统一写两次（`0`、`d0`、`S`、`cc`、`yy` 等），避免不同宿主差异。
**`^` 例外，只发一次 Home**：`^` 要的就是「首个非空白」，单次 Home 正好；`0` 与 `^` 必须区别对待——
单次 `Shift+Home` 在 smart-Home 宿主上停在首个非空白，`d0` 会漏删行首缩进、可视 `0` 到不了列 0。
`^` 依赖宿主 smart-Home，属**近似实现（未真机验证）**，列入真机验收清单。

```
  单键命令
  ──────────────────────────────────────────────────────────────
  VIM_I       原地进 Insert（不发键）
  VIM_A       → ↓↑ 后进 Insert（右移一列）
  VIM_O       End ↓↑, Shift+Enter ↓↑ → 进 Insert（下方新行）
  VIM_P       按 last_yank_kind 决定：字符级 → → ↓↑, Ctrl+V ↓↑；行级 → End ↓↑, → ↓↑, Shift+Enter ↓↑, Ctrl+V ↓↑
  VIM_U       Ctrl+Z ↓↑ × N
  VIM_S       Shift+→ ↓↑ ×N, Ctrl+X ↓↑ → 进 Insert（N 个字符）
  VIM_X       Delete ↓↑ × N
  VIM_X_UPPER Backspace ↓↑ × N
  VIM_W       Ctrl+→ ↓↑ × N
  VIM_B       Ctrl+← ↓↑ × N
  VIM_E       Ctrl+→ ↓↑ × N（词尾近似）
  VIM_0       Home ↓↑, Home ↓↑（两次 Home 取列 0，避开「首个非空白」语义）
  VIM_DOWN_HOME ↓ ↓↑, Home ↓↑（下一行行首，= Shift+=）
  VIMK_UP_HOME ↑ ↓↑, Home ↓↑（上一行行首，= NORMAL 的 - 位）
  VIM_DOLLAR  End ↓↑
  VIM_CARET   Home ↓↑（`^` 近似：依赖宿主 smart-Home，未真机验证；列 0 用双 Home）
  VIM_ESC     不发固定序列：按 §1.1 判定（press 吞、release 决定；Visual 下补发 1 个 Esc）
  VIM_PASSTHRU 不发键：切回原模式层，按物理位置重新解析该键（§2.0.1）

  大写命令
  ──────────────────────────────────────────────────────────────
  VIM_D_UPPER
    语义      D = d$（删到行尾），**不是**删整行；只有行选（VLINE 的 Shift+D，走 VIM_VIS_D）态才等价 linewise
    NORMAL 无选区：Shift+End ↓↑, Ctrl+X ↓↑（删到行尾）
    NORMAL 下带 count N>1（D 的多行形态）：
        Shift+End ↓↑, Shift+Down ↓↑×(N−1), Shift+End ↓↑, Ctrl+X ↓↑（一次）
        —— 从光标删到第 N 行行尾；不先 Home、不补 Shift+→（不是整行 linewise；行选路径见 VIM_VIS_D 行）
    可视（VISUAL / VLINE 的 Shift+D）**不走本码**：一律 VIM_VIS_D（只作用当前选区；
        字符选/行选的序列见 VIM_VIS_D 行）；本码仅 NORMAL_SHIFT 使用
  VIM_C_UPPER
    NORMAL 无选区：Shift+End ↓↑, Ctrl+X ↓↑ → 进 Insert（C = c$，改到行尾）
    可视（VISUAL / VLINE 的 Shift+C）**不走本码**：一律 VIM_VIS_C（只作用当前选区；
        字符选/行选的序列见 VIM_VIS_C 行）；本码仅 NORMAL_SHIFT 使用
    NORMAL 下带 count N>1：
        Shift+End ↓↑, Shift+Down ↓↑×(N−1), Shift+End ↓↑, Ctrl+X ↓↑ → 进 Insert
        —— 改到第 N 行行尾；C 不是整行操作，不补 Shift+Enter/←（不留空行）

    ⚠️ §2.7 把 D 写成「删整行」是**行选态**的简写；NORMAL 的 D 是 d$（删到行尾）。
       两处冲突以本表为准：字符级/无选区一律删到行尾，只有行选态才是整行。

    ⚠️ VIM_VIS_D/C 的「UP 态直接 Ctrl+X」是一个**未真机验证的宿主假设**：
       假定向上扩选时，宿主已把选区顶端的「上一行行尾换行」算进选区（等价于整行 linewise），
       所以不再补 Shift+→；若实测删完多留/少留一行，改成「UP 态也先 Shift+→ ↓↑ 再 Ctrl+X」，
       并把结论补进真机验收清单——单靠本表定不了，只能真机确认
  VIM_Y_UPPER 只用于 Shift+Y：Home,Home,Shift+Down ↓↑×(N−1),Shift+End ↓↑,Shift+→ ↓↑,
              Ctrl+C ↓↑, Esc ↓↑, Up ↓↑×N（Y ≡ yy；带 count N 时改 N 行，一次 Ctrl+C）
              （可视模式的 y 用 VIM_VIS_Y，不共用本码）
  VIM_S_UPPER Home,Home,Shift+Down ↓↑×(N−1),Shift+End ↓↑,Shift+→ ↓↑,Ctrl+X ↓↑,
              Shift+Enter ↓↑,← ↓↑ → 进 Insert（S ≡ cc；带 count N 时改 N 行 ≡ Ncc，
              与 VIM_OP_CC 同式（S ≡ cc 都是整行 linewise；不是 C_UPPER 的 c$ 序列）
  VIM_J_UPPER End ↓↑, Space ↓↑, Delete ↓↑, ← ↓↑      （J 合并行）
  VIM_P_UPPER 按 last_yank_kind 分支：字符级 → Ctrl+V ↓↑（粘在光标前）；
              行级 → Home ↓↑, Ctrl+V ↓↑（粘在当前行上方，不要先 End）
  VIM_I_UPPER Home ↓↑ → 进 Insert
  VIM_A_UPPER End ↓↑ → 进 Insert
  VIM_O_UPPER Home ↓↑, Shift+Enter ↓↑, Up ↓↑ → 进 Insert
  VIM_W_UPPER / B_UPPER / E_UPPER  同小写（Ctrl+→ / Ctrl+← / Ctrl+→）
  VIM_G_UPPER 只用于 Shift+G：Ctrl+End ↓↑

  前缀子层
  ──────────────────────────────────────────────────────────────
  VIM_GG       Ctrl+Home ↓↑            （g→g，normal_g）
  VIM_VIS_GG   Ctrl+Shift+Home ↓↑      （可视 g→g）
  VIM_VLINE_GG Ctrl+Shift+Home ↓↑      （行选 g→g，g_pending）

  操作符（D 系列；C/Y 系列同结构，见下）
  ──────────────────────────────────────────────────────────────
  VIM_OP_DD   Home,Home,Shift+Down×(N−1),Shift+End,Shift+→,Ctrl+X ↓↑
  VIM_OP_DW   Ctrl+Shift+→ ↓↑ × N, Ctrl+X ↓↑
  VIM_OP_DB   Ctrl+Shift+← ↓↑ × N, Ctrl+X ↓↑
  VIM_OP_DE   Ctrl+Shift+→ ↓↑ × N, Ctrl+X ↓↑
  VIM_OP_DJ   Home,Home,Shift+Down ↓↑ × (N+1), Ctrl+X ↓↑    （含本行，N=1 删 2 行）
  VIM_OP_DK   Home,Home, ↑ ↓↑ × N, Home, Shift+↓ ↓↑ × (N+1), Ctrl+X ↓↑
              （先把光标移到上一 N 行的行首，再向下选 N+1 行；含本行，N=1 删 2 行。
               ⚠️ 不能写成「Home, Shift+↑×N, Shift+↓×(N+1)」：
                  实测（Chrome textarea）Shift+↓ 越过锚点后选区会塌回本行、只选中本行，
                  会少删上一行；本式的 Up×N 先把光标移到上一 N 行行首，再向下选，才含本行）
  VIM_OP_DL   Shift+→ ↓↑ × N, Ctrl+X ↓↑
  VIM_OP_D0   Shift+Home ↓↑ ×2, Ctrl+X ↓↑   （两次保证列 0；单次会停在首个非空白）
  VIM_OP_DDOL Shift+End ↓↑, Ctrl+X ↓↑
  VIM_OP_DG   Home,Home, Ctrl+Shift+End ↓↑, Ctrl+X ↓↑（绝对列 0 需双 Home）
  VIM_OP_DG_OR_GG  物理 g 位（层里只放这一个码）：读影子 vim_glue_mods()
              有 Shift → 按 VIM_OP_DG 执行（dG，立即发，不等第二个 g）
              无 Shift → 第一次 g 不发键，只置 g_pending；
                         第二次 g → 按 VIM_OP_DGG 执行（dgg）；
                         Esc / 非目标键 → 清 g_pending，回 NORMAL 重新识别
  VIM_OP_DGG  Home,Home, Ctrl+Shift+Home ↓↑, Ctrl+X ↓↑（**glue 内部码**：由 OR_GG 第二次 g 派生，层不直接产出）
  VIM_OP_YY   Home,Home, Shift+Down ↓↑×(N−1), Shift+End ↓↑, Shift+→ ↓↑,
              Ctrl+C ↓↑, Esc ↓↑, Up ↓↑×N（yy / Nyy；与 VIM_Y_UPPER 同序列：
              引擎 `kv_emit_line_op(KV_Y,N)`，glue 把本码映射成 `KV_Y`；
              末段 Up×N 把光标从第 N+1 行行首退回原行行首）

  操作符通用规则
  ──────────────────────────────────────────────────────────────
  C 系列     把上面每条末尾的 Ctrl+X 之后接「→ 进 Insert」
  C 行级     改整行后要留空行：Ctrl+X ↓↑, Shift+Enter ↓↑, ← ↓↑, → 进 Insert
             （cc / S / 行选 c/s 都走这条；字符级的 c/s 不补留空行）
  Y 系列     把 Ctrl+X 换成 Ctrl+C ↓↑，并在末尾补 Esc ↓↑（取消宿主残留选区）
  方向       每个操作符先用「Shift+方向」（或 Ctrl+Shift+Home/End 到文档首尾）把目标范围选出来，
             再执行 Ctrl+X/C

  可视模式
  ──────────────────────────────────────────────────────────────
  VIM_V       Shift+→ ↓↑ → 切到 VISUAL 层（先选中 1 个字符）
  VIM_VLINE   Home ↓↑, Shift+End ↓↑ → 切到 VISUAL_LINE 层（选中整行）
              ⚠️ 本行只描述 **NORMAL 的 V**（单 Home）：glue 收本码后 `kv_kbd(KV_C_V)`，引擎 `enter_visual()` 发 `Home,Shift+End`。
                  VISUAL 内 `v`→`V` **不走本码**（走 VISUAL_SHIFT 的 `TO(visual_line_layer)`，重识别为 `KV_C_V`），
                  引擎 `kv_emit_visual_line_enter()` 发 **Home,Home,Shift+End**（双 Home）。
                  两入口序列不一致：NORMAL 路径不符本节「绝对列 0 统一写两次」总规则，
                  带缩进行在 smart-Home 宿主上可能少选缩进（待解冻后修码）。
  VIM_VIS_D   字符选：Ctrl+X ↓↑；行选（**DOWN 态**）：Shift+→ ↓↑, Ctrl+X ↓↑（先把换行纳入）→ 回 NORMAL
  VIM_VIS_X   字符选：Ctrl+X ↓↑；行选（**DOWN 态**）：Shift+→ ↓↑, Ctrl+X ↓↑ → 回 NORMAL
  VIM_VIS_Y   字符选：Ctrl+C ↓↑, Esc ↓↑；随后**仅当** `!s_v_abs && s_v_end_r` 时补
              Left ↓↑ × (hi−lo) 把光标移回选区起点（最左端）；
              `s_v_abs`（进入后还做过 j/k/w/b/e/0/^/$/G 等依赖文本/绝对列的动作）或
              活动端在左端（`!s_v_end_r`）时**不补**，Esc 后光标停在宿主落点（已知偏差）；
              行选（**DOWN 态**）：Shift+→ ↓↑, Ctrl+C ↓↑, Esc ↓↑ → 回 NORMAL（行选无 Left 回位）
  （行选的 Shift+→ **只在 DOWN 态（向下扩选）必须**：向上扩选时选区顶部已含上一行的换行，
    再发 Shift+→ 会多选一行——见 §3.3.9 与 X-0120）
  （可视移动 VIM_VIS_H/J/K/L/W/B/E/0/G/GG 的序列见 §4.6；glue 一律按 count 重复。
    VISUAL / VLINE 的 Shift 判定同样受同 scan 竞态影响：Shift 与 v/V 同 scan 时层位可能
    还没刷新，按 §4.3a 读物理 raw matrix 补判兜底——2026-12-03 裁决，VISUAL/VLINE 同 scan 兜底）
  VIM_VIS_C   字符选：Ctrl+X ↓↑ → 进 Insert；行选（DOWN 态）：Shift+→ ↓↑, Ctrl+X ↓↑, Shift+Enter ↓↑, ← ↓↑ → 进 Insert（留空行）
  VIM_VIS_S   字符选：Ctrl+X ↓↑ → 进 Insert；行选（DOWN 态）：Shift+→ ↓↑, Ctrl+X ↓↑, Shift+Enter ↓↑, ← ↓↑ → 进 Insert（留空行）
  VIM_VIS_P   Ctrl+V ↓↑, Esc ↓↑ → 回 NORMAL
  VIM_VIS_DOL   字符选：Shift+End ↓↑（不含 Shift+→）；行选：不发键
  VIM_VIS_0     字符选：Shift+Home ↓↑ ×2（列 0，双 Home）；行选：不发键
  VIM_VIS_CARET 字符选：Shift+Home ↓↑（单次，`^` 近似）；行选：不发键

  缩进
  ──────────────────────────────────────────────────────────────
  VIM_INDENT_GT  【历史·8 层已删除】旧 INDENT 入口（8 层改用 VIM_DOT + Shift）
  VIM_INDENT_LT  【历史·8 层已删除】旧 INDENT 入口（8 层改用 VIM_COMMA + Shift）
  VIM_OP_GT      >>：Home,Home, Shift+Down ↓↑ × N, Tab ↓↑（N 行；选区存在时宿主按行缩进）
  VIM_OP_LT      <<：同上，Tab 换成 Shift+Tab ↓↑
  VIM_OP_IND_W   【历史·8 层已删除】旧缩进层方向派发码（下同 B/E/J/K）
  VIM_OP_GT_W    >w：选到下一词首（Ctrl+Shift+→ ↓↑），Tab ↓↑（跨行时逐行）
  VIM_OP_LT_W    <w：同上，Shift+Tab ↓↑
  VIM_OP_GT_B    >b：选到上一词首（Ctrl+Shift+← ↓↑），Tab ↓↑
  VIM_OP_LT_B    <b：同上，Shift+Tab ↓↑
  VIM_OP_GT_E    >e：选到词尾（Ctrl+Shift+→ ↓↑），Tab ↓↑
  VIM_OP_LT_E    <e：同上，Shift+Tab ↓↑
  VIM_OP_GT_J    >j：Home,Home, Shift+Down ↓↑ × (N+1), Tab ↓↑（含本行共 N+1 行）
  VIM_OP_LT_J    <j：同上，Shift+Tab ↓↑
  VIM_OP_GT_K    >k：Home,Home, ↑ ↓↑ × N, Home, Shift+Down ↓↑ × (N+1), Tab ↓↑（含本行共 N+1 行）
  VIM_OP_LT_K    <k：同上，Shift+Tab ↓↑
  >0 / >^ / >$ / >h / >l / >G / >gg
               **已支持（2026-12-03 用户裁决）**：0/^/h/l 恒缩进当前 1 行（计数不扩行），
               $ 按 count 缩进 N 行（2>$ = 2 行），G 缩进到文末、gg 缩进到文首；
               反向 <0 / <$ / <G 同理（Shift+Tab）。这些目标**不设派发码**，
               由引擎 kv_emit_indent_motion() 直接发键（见 §2.10d）
  （GT_*/LT_* 是 glue 内部执行码；w/b/e/j/k 这 5 格在层里只产出 IND_* 派发码，见 §4.6。
    0/^/$/h/l/G/gg **不占层格、不设派发码**：进入缩进态后由引擎按 motion 直接派发
    kv_emit_indent_motion()/kv_emit_indent_line()，层里这些位未接派发码（多写 VIM_PASSTHRU / KC_NO），
    透传回 NORMAL 后按「非目标键」取消命令——要让 Air75 真机可用，需把这些目标位
    接到缩进态识别路径（当前实现已支持，键位尚未接线，见 §2.10d））

  保存与开关
  ──────────────────────────────────────────────────────────────
  VIM_TOGGLE  切 vim 开关（见 §1.2）

  计数
  ──────────────────────────────────────────────────────────────
  VIM_1..9    只记 count，不发任何键（后按覆盖）
  Ctrl/Caps + 数字  不计数：数字位显式写 BASE 值，直接按宿主 chord 透传（Ctrl+1..0）
  右 Shift + 数字   任何模式都发 F 区（F1..F12），优先于计数与 $ ^（§2.9）

  修饰相关
  ──────────────────────────────────────────────────────────────
  VIM_CTRL_F  del_mods(全部) → PageDown ↓↑ → restore
  VIM_CTRL_B  del_mods(全部) → PageUp ↓↑ → restore
  VIMK_FIND   del_mods(全部) → Ctrl+F ↓↑ → restore（NORMAL 的 / 位：宿主查找。
              Ctrl 由 glue 自己按下再松开（成对 ↓↑），**不是**复用 VIM_CTRL_F 的 PageDown）
```

## 4.6 键码表（VIM_*）

**原则：层映射产出的 VIM_* 键码只能是这表里的；表里没有的 VIM_*，就是层不该用的。**
（`KC_TRNS` / `KC_NO` 是 QMK 原生码、不是 VIM_*，不受本表限制；BASE 原厂键码与鼠标 `KC_MS_*`
也不受限：§2.3 的透传、§3.4.2 的绑定、鼠标层都用原厂码。）

```
  单键命令（NORMAL 层用）
  ─────────────────────────────────────────────────────
  VIM_I / VIM_A / VIM_O       i / a / o（进 Insert）
  VIM_P / VIM_U / VIM_S       p / u / s
  VIM_W / VIM_B / VIM_E       w / b / e（Ctrl+箭头）
  VIM_X                       x（删当前字符；3x 由 glue 按 count 重复）
  VIM_0                       0（列 0，glue 发 Home,Home；不是计数）
  VIMK_UP_HOME                上一行行首（= ↑, Home；NORMAL 的 - 位，见 §3.4.2）

  计数（NORMAL / Visual 通用）
  ─────────────────────────────────────────────────────
  VIM_1 .. VIM_9              数字计数，glue 只记 count（零帧、不切层）

  大写与符号（Shift 由 get_mods() 判；旧 SHIFT 层 17/18/26/29 已删除）
  ─────────────────────────────────────────────────────
  VIM_D_UPPER / VIM_C_UPPER / VIM_Y_UPPER          D / C / Y
  VIM_W_UPPER / VIM_B_UPPER / VIM_E_UPPER          W / B / E
  VIM_J_UPPER / VIM_S_UPPER / VIM_G_UPPER          J / S / G
  VIM_P_UPPER / VIM_I_UPPER / VIM_A_UPPER / VIM_O_UPPER   P / I / A / O
  VIM_X_UPPER                        X（删前一字符）
  VIM_DOLLAR / VIM_CARET             $ / ^
  VIM_DOWN_HOME                      下一行行首（= ↓, Home；不是可视移动，不按 count 重复）

  前缀子层用
  ─────────────────────────────────────────────────────
  VIM_GG                 g→g（Ctrl+Home，normal_g）
  VIM_VIS_GG             g→g（Ctrl+Shift+Home，g_pending）
  VIM_VLINE_GG           g→g（Ctrl+Shift+Home，g_pending）

  操作符层用（D / C / Y 三套同构，逐条列全）
  ─────────────────────────────────────────────────────
  VIM_OP_DD / DW / DB / DE    dd / dw / db / de
  VIM_OP_DJ / DK / DL         dj / dk / dl
  VIM_OP_D0 / DDOL            d0 / d$
  VIM_OP_DG                   dG（**glue 内部码**：OR_GG 读影子有 Shift 时派发，层里只产出 OR_GG）
  VIM_OP_CC / CW / CB / CE    cc / cw / cb / ce
  VIM_OP_CJ / CK / CL         cj / ck / cl
  VIM_OP_C0 / CDOL            c0 / c$
  VIM_OP_CG                   cG（**glue 内部码**，同 DG）
  VIM_OP_YY / YW / YB / YE    yy / yw / yb / ye
  VIM_OP_YJ / YK / YL         yj / yk / yl
  VIM_OP_Y0 / YDOL            y0 / y$
  VIM_OP_YG                   yG（**glue 内部码**，同 DG）
  VIM_OP_DG_OR_GG / CG_OR_GG / YG_OR_GG
                              操作符层物理 g 位的唯一格：读影子 vim_glue_mods()
                              有 Shift → DG/CG/YG；无 Shift → 等第二个 g = DGG/CGG/YGG
  VIM_OP_DGG / CGG / YGG      **glue 内部码**：由 OR_GG 第二次 g 派生，层不直接产出
  （物理 4 位同理：唯一格是 `*_DOL`，glue 读 Shift 决定 `d$`/`c$`/`y$` 还是吞掉；
    操作符后不支持计数，见 §2.10a）

  缩进用（历史·8 层方案已删除，见 §2.0.0 §九）
  ─────────────────────────────────────────────────────
  VIM_DOT / VIM_COMMA          NORMAL 的 . / , 位；Shift → kv_indent_gt/lt(count ? count : 1)
                               无 Shift 吞掉（不做点重复/反向查找）
  （旧 VIM_INDENT_* / VIM_OP_IND_* / VIM_OP_GT_* / LT_* 与 vim_indent_dir
    随 INDENT 层一起删除，仅在本表留作历史对照，不得再产出）

  归一化（glue 内部用，不由层产出）
  ─────────────────────────────────────────────────────
  VIM_H / VIM_J / VIM_K / VIM_L   层映射的 KC_LEFT/DOWN/UP/RGHT 归一化而来

  模式开关与入口
  ─────────────────────────────────────────────────────
  VIM_V                  进入字符选（先发 Shift+→ 预选 1 字符）
  VIM_VLINE              进入行选（先发 Home、Shift+End 选中整行；仅 NORMAL 入口——
                         VISUAL 内 `v`→`V` 发 Home×2，见 §4.5b `VIM_VLINE` 注）
  VIM_TOGGLE             Fn+Caps 开关 vim（15 层；见 §1.2 / §二.3）
  VIM_FN                 模式层（8/12/13/14）的 Fn 位：临时切 15 > 原厂 Fn > BASE（§二.4）
  VIM_ESC                模式层（8/9/10/11/12/13/14）的 Esc 位：按 §1.1 判定，不发固定序列
                         操作符层（9/10/11）：退出未完成命令，
                         原样发**恰好 1 个** Esc（不吞、不补、不进 Insert）
                         （15 ENHANCED_FN 的 Esc 格写 KC_TRNS，Fn 按住时回原厂；
                           8 层方案无修饰层，不再有「整层显式写 BASE 值」的写法）
                         14 MOUSE 的 Esc 不写 VIM_ESC：按 §三.4 退出规则处理
  VIM_CTRL_F / VIM_CTRL_B   Ctrl 按下时的 f/b（get_mods() 判）：清修饰后发 PageDown / PageUp
  VIMK_FIND                 NORMAL 的 / 位（§3.4.2）：清修饰 → Ctrl+F ↓↑ → 恢复；
                            宿主查找，**不能**复用 VIM_CTRL_F（那是 PageDown）
  VIM_PASSTHRU              操作符层（9/10/11）非目标格的标记码：回原模式重识别
                            （g 前缀不占层，非 g 键走同一套物理位置重解析；缩进层已删除）

  可视模式动作（层映射到这里，由 glue 发序列并切层）
  ─────────────────────────────────────────────────────
  VIM_VIS_D / VIM_VIS_X  删选区（Ctrl+X），回 NORMAL
  VIM_VIS_Y              复制选区（Ctrl+C + Esc），回 NORMAL；字符选另按条件补 Left 回位（§4.5b）
  VIM_VIS_C / VIM_VIS_S  剪选区（Ctrl+X），进 Insert
  VIM_VIS_P              粘贴覆盖（Ctrl+V + Esc），回 NORMAL

  可视移动（glue 要按 count 重复，所以必须有专用键码）
  ─────────────────────────────────────────────────────
  VIM_VIS_H              Shift+←，按 count 重复
  VIM_VIS_J              Shift+↓，按 count 重复
  VIM_VIS_K              Shift+↑，按 count 重复
  VIM_VIS_L              Shift+→，按 count 重复
  VIM_VIS_W              Ctrl+Shift+→
  VIM_VIS_B              Ctrl+Shift+←
  VIM_VIS_E              Ctrl+Shift+→（词尾近似）
  VIM_VIS_0              Shift+Home ↓↑ ×2（列 0，双 Home）
  VIM_VIS_CARET          Shift+Home ↓↑（单次；`^` 依赖宿主 smart-Home，属近似，未真机验证）
  VIM_VIS_DOL            Shift+End（字符级，不含换行）
  VIM_VIS_G              Ctrl+Shift+End
  VIM_VIS_GG             Ctrl+Shift+Home
```

> **计数只走 VIM_1..9**：Ctrl/Caps+数字 与 右 Shift+数字 都不是计数（前者透传宿主 chord、
> 后者发 F 区），计数规则不适用于这两种组合。
> `x`/`X` 用 `VIM_X` / `VIM_X_UPPER` 交 glue（这样 `3x` 才能按次数删）；
> glue 发键前会清掉物理修饰，所以带 Shift 也不会变成前进删除。
> **分组规则**：`VIM_X` / `VIM_X_UPPER` 属于「单键/大写命令」，不是「计数」或「可视移动」；
> `VIM_1..9` 属于计数（Normal 与可视内通用）；旧 `VIM_OP_IND_*` / `VIM_OP_GT_*` / `LT_*` 属已删除的缩进层，仅作历史对照。

## 4.7 多行 Shift 选择法

```
  6dd = Home, Home, Shift+Down×5, Shift+End, Shift+→, Ctrl+X
```

**不是**循环 6 次 `dd`。

- **顺序关键**：先 `Shift+Down` 下移，再 `Shift+End`/`Shift+→` 收行尾；反了会在末行夹取时漏选最后一行
- `Shift+End` 只到末字符，`Shift+→` 把**行尾换行**纳入半开选区（否则首行留空行 = 数据损坏）
- `Shift+Down` 只在 `n>1` 时出现，共 `n−1` 次
- Shift 必须在**每次 Shift+方向 期间按住**：`§4.5b` 的 `Shift+↓ ↓↑` 就是逐次和弦形式；
  整段选择期间一直按住（`vim_emit_mod_on/off`）也等效，跨宿主更稳
- **Ctrl+X 之前 Shift 必须已松开**：逐次和弦形式本身已松开；若用 mod_on 一直按住，
  则先 `vim_emit_mod_off(MOD_LSFT)`——否则会发成 `Ctrl+Shift+X`（剪切变别的命令）
- 整条命令是**一次宿主编辑**（一个 `Ctrl+X`）→ 一次 `u` 即完整恢复

# 五、工程规范

## 5.0 写文件权限（2026-12-03 修订）

替代原「主代理禁止写文件」，按用户 2026-12-03 硬性规则拆分：

- **规格/裁决类文档**（README.md、承接报告等）：主代理可以写。任何 README 修改
  先经人工确认；确认后**立即 `git commit`**（用户已授权），不得把改动留在工作区。
- **实现/测试代码**（src/、test/、Makefile、keymap.c 等）：一律交给子代理在指定
  副本或仓库修改；主代理只读（grep/read）、只协调、只验收。
- 主代理不得直接改实现/测试代码；违反视为流程错误，改动作废并回退。

原因：原规则一刀切禁止主代理写 README，与「任何已确认事项必须立即写入项目 README」
冲突，会阻断已裁决结论落盘；实现代码由子代理写、主代理独立验收，独立性仍成立。

## 5.1 文档先行

改代码前先改文档（硬性顺序）。

**任何对本 README 的修改，必须先经人工确认；确认后修改完立即 `git commit`，
不得把改动留在工作区。**

## 5.2 验收基线（当前实际门禁）

**只约定「跑什么、必须是什么结果」；测试框架与用例清单不写在这里。**

交付仓库 `qmk-vim-fn/` 根目录**没有 Makefile**。旧文档里的
`make test` / `make glue-test` 只存在于 `archive/engine/Makefile`，属**旧引擎
归档**（引用 `../qmk/vim_glue.c` 旧路径，16 层时代的旧版本），不适用于当前 8 层方案（vim 层 8-15，本项目只定义 0-15，见 §2.0.0），不能作为验收依据。

当前 8 层方案（vim 层 8-15，见 §2.0.0）的门禁：

```
  运行目录   实现方自备的持久验收目录（**当前仓库内没有** test-final-final；
             旧路径 ~/project/myqmk/air75-fix-alt/verify/test-final-final/ 在本工作区不存在）
  命令       make all
  子目标     static / host / compile / selftest / device / coverage
  通过标准   全绿（0 FAIL）
```

```
  目标              必须的结果
  ────────────────────────────────────────
  make all          全绿（A/B 两套门禁全部 PASS）
  功能套件          全绿（0 FAIL）
  矩阵测试          对基线无 NEW-FAIL（不得有新增失败）
                    ── 这是矩阵的例外；其余套件一律 0 FAIL
  承接报告          每个键盘必须有（§5.6），缺报告视为未适配完成
```

注意：

- `make all` 跑的是源码快照（`SOURCE`，见 `config.mk`），报告必须写清快照来源；
  快照与交付源码不一致时，门禁结果无效。
- 最近的 `final-gate-all.log` 记录 8 门禁 PASS，但日志内路径为 `/tmp/impl32-final2`
  （旧 /tmp 工作区，已按 §5.7 禁用），**只能在持久目录复跑后才能作为当前证据**。

## 5.3 测试规则

```
  TDD ────── 每条测试先红后绿
  帧感知 ─── host_frame 模型
  变异门禁 ── 关键断言必须非空转
```


## 5.4 开发流程（三路并行 + TDD）

**核心规则：每个要产出的环节都并行多个子代理，做的是同一件事，不是分工。**
多份独立产出，再合并或选优，避免单份遗漏。

```
  第 0 步  两个子代理 ── 各写一份「键盘承接报告」（要求见 §5.6）
              ├── 一个子代理合并：报告合并 = 并集 + 按同一事实去重
              │   （同一键盘只留一份；报告合并不同于实现选优）
              │   → keymaps/<键盘>/承接报告.md
              ├── 硬件事实必须基于源码核实，逐条标注 file:line
              ├── 承接清单逐项对照本 README
              ├── 不承接 / 偏差 / 未验证项都要写清
              └── 报告未通过 → 不许开工（后续步骤的前置闸门）

  第 1 步  三个子代理 ── 各写一份完整测试规则
              └── 三份产出全部交第 2 步合并

  第 2 步  一个子代理 ── 合并 + 评审（同一个人做完，不再拆成两步）
              ├── 合并三份：**不去重**，三份全部保留（并集）
              ├── 只处理「同一行为、不同期望」的**冲突**：
              │   逐条以本 README 为准裁决，并在合并稿里标注
              │   【冲突裁决：依 README 章节】
              ├── 逐分支核对：本 README 的每个分支是否都有对应规则/用例要求
              ├── 输出**覆盖矩阵 + 缺口清单**；必须**全分支覆盖**，缺一个分支即判不通过
              ├── 不通过 → 回到第 1 步补写（缺什么补什么，不全盘重来）
              └── **补写后必须重新合并+评审**，直到通过为止（评审是可循环的，
                  不是做一次就完；每轮补写都产生一份新的合并稿与评审结论）

  第 3 步  两个子代理 ── 各写一套完整测试代码
              └── 合并/选优，能编译、能运行

  第 4 步  运行测试
              └── 预期结果：**全部失败**（功能尚未实现，这是红灯证据）

  第 5 步  两个子代理 ── 各写一套完整实现代码（同一需求，独立实现）

  第 6 步  独立子代理 ── 审核选优 + 自测
              ├── 一个子代理审核，选取可用的实现（其余作参考）
              ├── 一个子代理自测验证：运行测试（含矩阵测试）
              └── 不通过 → 回到第 5 步重写

  第 7 步  破坏性测试 + 全量测试
              ├── 破坏性测试（验证测试能发现问题）
              │   ├── 故意破坏代码（编译层面）：
              │   │   · 删掉关键函数/改错键码/删层定义/改层号
              │   │   · 至少 5 处独立破坏
              │   ├── 要求测试**全红**（每一处破坏都要被测试捕获）
              │   ├── 记录：破坏点 → 哪些测试红了 → 是否精确命中
              │   └── 任何一处破坏未被测试发现 → 打回第 3 步补测试
              │
              └── 全量测试（验证实现正确）
                  ├── 恢复所有破坏
                  ├── 跑全部测试（静态 + 主机 + 编译 + 真机清单）
                  ├── 要求 0 FAIL；矩阵测试例外，只要求对基线无 NEW-FAIL（§5.2）
                  └── 任何不达标 → 打回第 5 步修实现

  第 8 步  三个子代理 ── 回顾性评审（确保 100% 实现，各自独立）

              评审依据（只给文件范围，不给核对项）：
              │   · README.md（规格权威）
              │   · 实现代码 + 测试代码
              │   · 承接报告（如存在）

              ├── 评审者自己读文档/代码，自己推导应当核对什么、
              │   自己发现规格空白、自己写探针、自己定判定标准
              ├── **主代理不得向评审者发送：核对清单、历届问题列表、
              │   「重点核对项」、应测场景列表**
              │   （用户 2026-12-03 22:32 命令，硬约束）
              ├── 三个子代理各自独立评审；「互不参考」指不共享结论，
              │   不指共用同一份清单（共用清单 = 不独立）
              ├── 结论只有两种：
              │   ├── PASS ── 100% 实现，可交付
              │   └── FAIL ── 列出未达标的项，打回第 5 步重写
              └── 任一子代理 FAIL → 整体打回，不允许「部分通过」；
                  打回后重走 第 5 → 6 → 7 → 8 步，循环直到全部 PASS
```

**为什么多路而非一路**：

```
  同一需求多份独立实现，能暴露「单份理解的盲区」：
  两份不一致的地方，往往就是规格没说清的地方。
```

**红灯必须真实**：第 4 步的失败必须是「功能不存在」导致的编译/断言失败，
不能靠故意写错测试来制造红灯。

**2026-12-03 评审失效复盘**（为什么禁止发清单）：
三份「独立」评审都按主代理给的同一份「重点核对」清单审，全部 PASS；真机一刷
暴露 4 个问题——鼠标模式方向键、Caps=Ctrl Win 档、`dd` 同 scan、`Shift+J/K`
同 scan——**全部不在清单里**。清单式评审只能复核主代理已知的范围，
无法发现规格空白与未知缺陷。

## 5.5 键码预算

键码是**正确性资源**（不只是速度）：一条命令要发的键数是固定的，算错就会少发或多发。

```
  规则 1  每条命令的键数必须能算出来，写进测试断言
  规则 2  键数 = 固定段 + 重复段 × count；只有重复段乘 count
  规则 3  键数算错的表现是「少删一行」「少移一行」，不是报错，所以只能靠断言发现
```

`6dd` 预算示例（`§4.7` 多行 Shift 选择法）：
`Home ×2` + `Shift+Down × (n−1)` + `Shift+End` + `Shift+→` + `Ctrl+X`。
`Home ×2`、`Shift+End`、`Shift+→`、`Ctrl+X` 是固定段，只出现 1 次；只有 `Shift+Down` 重复 `n−1` 次。
把整条命令 ×count（例如 6dd 连发 3 遍）是错的。

## 5.6 键盘承接报告

每个键盘适配都要在 `keymaps/<键盘>/` 下放一份承接报告（`承接报告.md`），
说明本键盘承接了 README 的哪些功能、哪些没承接、哪些有偏离。

报告必须包含：

```
  ①  键盘型号与硬件事实
      矩阵尺寸、MCU、层数上限、底排布局、有无右 Alt、Fn 键类型（硬件/QMK）、
      LED 布局（几个灯区、有无独立灯条、单颗灯还是灯带）

  ②  承接清单（逐项对照 README）
      每章（一 VIM / 二 fn / 三 鼠标 / 四 技术设计）的功能
      承接 = 实现且验证过
      部分承接 = 实现但有偏差（写明偏差）
      不承接 = 明确不支持（写明原因）
      灯光落点 = 哪个 LED / 哪条灯带 / 亮度值（对应 README §1.3 的 8 色推荐规范）

  ③  硬件差异
      README 假设 vs 本键盘实际（比如「右 Alt 不可达」→ 底排 Alt 位替代）

  ④  未验证项
      需要真机验证但还没做的（列清单 + 怎么验）

  ⑤  已知偏差
      README 说 A、本键盘做成 B 的，逐条列出

  ⑥  与原厂功能的冲突
      README 要求改动的原厂键（比如底排右 Cmd 让位给鼠标入口）、原厂功能丢失清单
```

**硬性要求**：

- 报告与 keymap 同目录、**同一次提交**，不允许先合 keymap 后补报告
- 报告首部必须标注所依据的 **README commit + 行数**；README 变更后必须重新核对、
  更新标注，否则「逐项对照 README」实际对照的是旧版
- §5.2 验收基线把它列为必过项：缺报告视为**未适配完成**
- 当前仓库状态：承接报告为 untracked，且标注依据 `7d6d160`（2341 行）已过期
  （当前 HEAD 为 `ab76fd4`、README 2800 行），须更新并随 keymap 同一次提交

## 5.7 禁止使用 /tmp

用户明确要求（2026-12-03 06:56:38）：开发过程中**不得使用 /tmp 作为工作目录**。
所有工作文件（源码副本、编译产物、日志、报告）必须放在持久位置：

```
  ~/qmk-build/                       QMK 源码工作树：8 层方案、编译、未提交修改都在这里
                                     （本机没有 ~/qmk_firmware，旧文所称「qmk_firmware
                                     工作区」实指此目录）
  ~/project/myqmk/air75-vim-work/    历史审计/快照（final9 期产物，不承载当前修改）
  ~/nuphy-qmk/                       旧 12 层实现参考（clean，不用于当前构建）
  ~/fnos/home/project/myqmk/         NAS：交付与备份（唯一交付权威）
```

原因：/tmp 会在重启/清理后丢失，导致「固件在哪」「哪一版是最终版」再次失忆；
上一轮实现把产物放在 `/tmp/impl32-*` 已被用户明确禁止。

## 5.8 用户裁决索引（2026-12-03）

以下为用户已裁决事项，工程实现与评审以此为准（细则见对应章节）：

```
  1  操作符层（ST_OP）Esc        → 只发 1 个 Esc
  2  可视模式 Shift+D / Shift+C  → 只作用于选区
  3  Ctrl+数字                    → 直接发宿主 chord（不经引擎）
  4  Fn 层                        → 按 §二.3 规格
  5  右 Shift+数字                → F 区（任何模式）
  6  鼠标模式方向键               → 移动指针
  7  Caps                         → Ctrl 两档（Mac / Win 均映射 Ctrl）
  8  鼠标模式 Space               → 按下即按住（无 200ms 延迟）
  9  VISUAL / VISUAL_LINE 同 scan → 同 scan 兜底
```
