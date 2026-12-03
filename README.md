# 项目说明

本项目用于qmk开源键盘增加vim功能和规范fn层快捷键  

包含：①vim切换功能+多qmk层定义+计数器 ②fn层规范 ③模拟鼠标模式qmk层定义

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
                切层 = 整张表换掉。
  模式          层的使用者视角：现在是 Insert（打字）/ Normal（命令）/ Visual（选中）。
  TO(层)        切到那一层，其它层全关（模式层用）。
  LM(层,修饰)   按住时临时开层，并且真的按住那个修饰键；松手自动回去。
  KC_TRNS       这一格不接管，交给下一层（"透明"）。
  KC_NO         这一格吞掉，什么都不发（"空"）。
  吞掉          按键被固件吃掉，电脑收不到。
  透传          原样发给电脑。
  宿主          被键盘控制的那台电脑。
  宽限期        3 秒保护期：Normal 按 Esc 回到 Insert 后 3 秒内再按 Esc，仍然发真 Esc。
  影子          固件自己记的一份「物理上还按着哪些修饰键」的按压记录（兜底用）。
                本项目**不吞修饰键**、主判断一律用 get_mods()；影子只在异常路径与测试里读。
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
    ├── 2. 层定义 ───────── 32 层（层表见 §2.0.0）
    ├── 3. 执行层 ───────── 层映射专用键码 + glue 查表；数字直传
    └── 3.4 参考 ────────── 键盘层实现、状态指示、不提供的功能

  二、fn 层规范 ──────────── 底排约定 / 基础规则 / 硬件前提 / 键位 / 处理顺序
  三、鼠标模式 ──────────── 进出 / 键位 / 滚轮 / 退出规则
  四、内部原理 ──────────── 命令怎么变按键 / 消费栈 / 修饰影子 / 归一化 / 键码表 / 多行
  五、工程规范 ──────────── 文档先行 / 验收基线 / 测试规则 / 开发流程 / 发布与当前状态
```

## 功能分类（定义）

```plaintext
qmk-vim-fn
│
├── ① VIM
│    │
│    ├── 1. 模式切换
│    │    ├── ESC ──────── Insert ↔ Normal（6 个分支 + 3s 宽限）
│    │    ├── CAPS ─────── Caps = Ctrl
│    │    └── 灯光 ─────── RGB 状态指示（8 色）
│    │
│    ├── 2. 层定义（32 层，见 §2.0.0）
│    │    │
│    │    ├── 普通（NORMAL）
│    │    │    ├── 切层 ────── v→VISUAL、g→g_normal（V→VLINE 在 SHIFT 层）
│    │    │    ├── 移动键 ──── h/j/k/l→箭头、w/b/e→Ctrl+方向、0→VIM_0（Home，近似）
│    │    │    ├── 层键码 ──── i/a/o/p/u/s/x→VIM_*（x 见 VIM_X）
│    │    │    │             （J/X/W/B/E/P/I/A/O/D/C/Y/S/G/$/^/V/>/< 是 Shift 组合，
│    │    │    │               在 normal_shift 层，见 §2.2）
│    │    │    │             （d/c/y/>/< → 各进对应操作符层；1-9→glue 记录计数）
│    │    │    ├── 其他按键 ── 字母/符号吞掉；Esc→VIM_ESC（§1.1）；F 区/媒体键透传
│    │    │    └── 修饰符 ──── Shift→normal_shift 层、Ctrl→normal_ctrl 层、
│    │    │                   Alt/GUI→运行时读 get_mods()，后续按键发 BASE 值
│    │    │
│    │    ├── 可视 G（VISUAL_G）【目的：可视模式下的 g 前缀用层实现】
│    │    │    ├── g ────────→ gg（Ctrl+Shift+Home，扩选到文档首）
│    │    │    └── 回退 ───── 非 g 键立即回 VISUAL（无超时）
│    │    │
│    │    ├── 可视行 G（g_vline 层）【目的：可视行模式下的 g 前缀用层实现】
│    │    │    ├── g ────────→ gg（Ctrl+Shift+Home，扩选到文档首）
│    │    │    └── 回退 ───── 非 g 键立即回 VISUAL_LINE（无超时）
│    │    │
│    │    ├── 普通的 G（normal_g 层）【目的：g 前缀用层实现】
│    │    │    ├── g ────────→ VIM_GG（Ctrl+Home）
│    │    │    └── 回退 ───── 非 g 键立即回 NORMAL（无超时）
│    │    │
│    │    ├── 普通的 SHIFT（NORMAL_SHIFT 层 17/18）【目的：VIM 普通层的大写单字母指令】
│    │    │    ├── 白名单 ─── d/c/y/w/b/e/s/j/g/x/p/i/a/o + v/./, + 4/6（按物理位置）
│    │    │    ├── V ────────→ 进入可视行模式（VISUAL_LINE）
│    │    │    └── 回退 ───── 松开 Shift 回 NORMAL
│    │    │
│    │    ├── 普通的 CTRL（NORMAL_CTRL 层 19）【目的：VIM 的 Ctrl 单字母指令】
│    │    │    ├── 特殊 ───── f → VIM_CTRL_F、b → VIM_CTRL_B（glue 清 Ctrl 后发 PgDn/PgUp）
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
│    │    ├── 可视 SHIFT（VISUAL_SHIFT 层 26）【目的：可视模式下的大写单字母指令】
│    │    │    ├── 白名单 ─── d/c/y/g/v + 4/6（$ ^），其他键吞掉
│    │    │    └── 回退 ───── 松开 Shift 回 VISUAL
│    │    │
│    │    └── 行选 SHIFT（VLINE_SHIFT 层 29）【目的：行选的大写命令】
│    │         ├── 白名单 ─── d/c/y/g/v，其他键吞掉
│    │         └── 回退 ───── 松开 Shift 回 VISUAL_LINE
│    │
│    ├── 3. 执行层（层 + glue）
│    │    ├── operator ── d/c/y + 目标
│    │    ├── count ──── 计数
│    │
│    └── 4. 做不到的功能（键盘看不见屏幕，凡需读文本的都不行）
│         ├── 文本对象 ───── iw / aw / i"（需读文本）
│         ├── 搜索/查找 ─── ? n N f t * # %（`/` 只发 Ctrl+F，不做搜索）
│         ├── 宏/寄存器 ─── @ / " / Ctrl+R
│         ├── 替换模式 ──── R
│         ├── 跳转 ──────── NG
│         ├── 段落移动 ──── {}
│         └── 屏幕行 ────── gj / gk / gJ
│
├── ② fn 层规范【前提：键盘自身无占用】
│    ├── F1-F12 ─────── Fn+1..0 = F1-F10；Fn+- / = = F11 / F12
│    ├── 音量 ───────── Fn+← / → = 音量【强制覆盖】
│    ├── 亮度 ───────── Fn+↑ / ↓ = 亮度【强制覆盖】
│    ├── 电量 ───────── Fn+Space = 电量
│    ├── 蓝牙/无线 ───── Fn+Q/W/E/R = BLE1/2/3、2.4G
│    └── VIM_TOGGLE ─── Fn+Caps（vim 开关）
│
└── ③ 鼠标模式（MOUSE 层）
     ├── 方向 ───────── h/j/k/l、方向键 → KC_MS_* 指针；Shift+J/K → 滚轮上下
     ├── 按键 ───────── Space → 左键、Enter → 右键
     └── 进出 ───────── 底排 Alt 位短按进出
```

---

# 一、VIM

## 1. 模式切换

### 1.1 ESC

**判定表（四种基本 + 两个特殊场景）**：

```
  当前状态                      press→release 时长   结果（宿主 = 接收按键的电脑）
  ────────────────────────────────────────────────────────────────────────────
  Insert（宽限窗口外）          任意                 → Normal，宿主零帧
  Insert（宽限窗口内）          < 200ms              → 发真 Esc，留 Insert，重置窗口
  Insert（宽限窗口内）          ≥ 200ms              → Normal，宿主零帧，清窗口
  Normal（空闲）                任意                 → 发真 Esc，进 Insert，开 3s 窗
  Visual / Visual-Line          任意                 → 退选区回 Normal，补发恰好 1 个 Esc
  操作符/前缀层内（D_OP 等）     任意                 → 退出未完成的命令回原模式；
  　　　　　　　　　　　　　　　　　　　　　　　　　　　这个 Esc 不吞，原样发给电脑（电脑收到一次 Esc）
  　　　　　　　　　　　　　　　　　　　　　　　　　　　且**不再**进入 Normal 层的空闲 Esc 判定
```

**实现**：

```
  press   ──→ 吞掉，记下时间戳与「当时所处的模式/层」
  release ──→ 按上表决定发不发键（判定只看 press→release 的时长与当时状态）
  press/release 必须成对吞，不留孤儿 release
  全程在 release 事件里完成，不依赖任何周期钩子
```

**按住 Fn 时**：Esc 完全归键盘处理（短按无功能、长按 3s 触发 EEPROM reset），
**不进入本节的 Esc 判定**。

**Esc 宽限期（3 秒，grace period）**：

> 为什么要有它：Vim 用户频繁按 Esc，但很多软件 Esc 另有用途（关弹窗）。
> 插入模式按 Esc 只切模式不发键；普通模式按 Esc 发真 Esc。为「刚切回又想发真 Esc」留 3 秒宽限期。

```
  只由「Normal 空闲按 Esc 回 Insert」开启
  窗口内再按 Esc ──→ 真 Esc，并重置计时
  窗口过期后再按 ──→ 按 Insert 的规则处理（回 Normal）
  其余进 Insert 的路径（开机即 Insert、Caps 开、i/a/o）没有宽限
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

> 用 QMK 原生组合键码实现：Esc 位写 `S(KC_GRV)`（`~` 的键码 `KC_TILDE`），
> 由 QMK 合成修饰；右 Shift 的剥离按 QMK 原生的左右 Shift 位区分（`MOD_RSFT`）。
> 不做「按下时缓存 `get_mods()` 快照」那一层判定。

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
- **范围**：Insert 与 NORMAL 下成立（NORMAL 另加 19 层，让 Caps+f / Caps+b 走 Vim 翻页，见 §2.0.0）；
  Visual / VLINE 下模式层优先，字母仍按可视命令（此时 Caps+C 是「修改选区」，不是 Ctrl+C）

**Caps Lock 不保留**：Caps 位在本项目**一律**是 Ctrl（vim 关闭时也是 Ctrl）——这是承接报告 C-01
已确认的取舍，不是缺陷。

**实现约束（2026-12-03 真机）**：Caps 位在 **Mac/Win 两档 BASE 层（0/2）**都必须映射为 `KC_LCTL`，
**Win 档不得照抄原厂的 `KC_CAPS`**（Air75 原厂 Win 底排的 Caps 位就是 `KC_CAPS`）。
真机现象：Mac 档 Caps=Ctrl 正确，Win 档 Caps=原生 Caps Lock——根因是层 2 的 `[3,0]` 写了 `KC_CAPS`，
按下时 `get_mods()` 看不到 Ctrl，NORMAL 的 19 层也不会打开。规格不变：两档都必须 Caps=Ctrl。

**默认状态**：vim **默认开启**，开机即 Insert，不需要先按 Fn+Caps。

**Fn + Caps**：
- 开关 vim
- 开启 = 从 Insert 起
- 关闭 = 禁用 vim（恢复普通键盘）
- **按住 Fn 期间**只翻转 `vim_enabled`，不立即调 `layer_move`（§2.0.1 要求 Fn 期间 vim 不做 TO）；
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
同一时刻只有一个**模式层**生效；修饰层（Shift/Ctrl/Alt/GUI）可以叠在它上面。

```
  例：按 h
    Insert（BASE 层）   ──→ 打出字母 h
    Normal（普通模式层）──→ 发左箭头（Vim 的「左移」）
    按住 Shift          ──→ 进 normal_shift_l/r_layer（按左右选层，见 2.2）
```

### 2.0.0 唯一权威层表

**原厂层占 0-15，vim 占 16-31**。QMK 开 `LAYER_STATE_32BIT`（32 层，不改核心）。

**层号不写死**：每一层由 `vim_cfg` 的字段指定，换键盘只改配置。
Mac/Win 两档各有自己的 BASE/FN 层（Air75 V2 是 Mac 0/1、Win 2/3），
vim 代码按 `default_layer` 动态取，**不做 Win→Mac 映射**（§4.5a）。

```
  层号   字段                      名称            触发          内容
  ──────────────────────────────────────────────────────────────────────────────────────
  0-15   （原厂）                  原厂 16 层      键盘默认      NuPhy 原布局
                                                              Mac 档：BASE=0、FN=1（底排 Ctrl/Opt/Cmd）
                                                              Win 档：BASE=2、FN=3（底排 Ctrl/Win/Alt）
                                                              0-4 有内容，5-15 预留空层
  ──────────────────────────────────────────────────────────────────────────────────────
  16     normal_layer              NORMAL          TO(16)        普通：Vim 单键（2.1）
  17     normal_shift_l_layer      NORMAL_SHIFT_L  左 Shift 按住  普通：大写命令（2.2）
  18     normal_shift_r_layer      NORMAL_SHIFT_R  右 Shift 按住  普通：大写命令（2.2）
  19     normal_ctrl_layer         NORMAL_CTRL     左右 Ctrl/Caps 按住 普通：Ctrl+F/B（2.3）
  20     g_normal                  G               g 前缀        普通：g（2.8）
  21     delete_op_layer           D_OP            d             普通：d（2.10a）
  22     change_op_layer           C_OP            c             普通：c（2.10b）
  23     yank_op_layer             Y_OP            y             普通：y（2.10c）
  24     indent_layer              INDENT          > / <         普通：缩进（2.10d）
  ──────────────────────────────────────────────────────────────────────────────────────
  25     visual_layer              VISUAL          VIM_V         字符选（2.4）
  26     visual_shift_layer        VISUAL_SHIFT    Shift 按住（左右都算） 字符选：大写（2.6）
  27     g_visual                  VISUAL_G        g 前缀        字符选：g（2.8a）
  ──────────────────────────────────────────────────────────────────────────────────────
  28     visual_line_layer         VLINE           VIM_VLINE     行选（2.5）
  29     visual_line_shift_layer   VLINE_SHIFT     Shift 按住（左右都算） 行选：大写（2.7）
  30     g_vline                   VLINE_G         g 前缀        行选：g（2.8b）
  ──────────────────────────────────────────────────────────────────────────────────────
  31     mouse_layer               MOUSE           底排 Alt 位短按  鼠标（三章；方向键按物理位置解析，§三.2）
  ──────────────────────────────────────────────────────────────────────────────────────
  （16-31 全部占满，没有预留）
```

> 原厂层号按 **16 层（0-15）** 写：**0-4 有内容**
> （0 BASE(Mac) / 1 FN(Mac) / 2 BASE(Win) / 3 FN(Win) / 4 原厂侧灯层），
> **5-15 是预留空层**（原厂 12 层动态键图只存在 0-11，12-15 更是空层）。
> 原厂/VIA 固件用 `DYNAMIC_KEYMAP_LAYER_COUNT = 12`（0-11）；
> **vim 固件 `VIA_ENABLE=no` + `LAYER_STATE_32BIT`，32 层全部静态编入**，
> 不使用动态键图（EEPROM 放不下 32 层）。

**共 32 层**（原厂 0-15 + vim 16-31，vim 段 16-31 全部占满），QMK 开 `LAYER_STATE_32BIT`，不改核心。

**规则**：
- 模式层（`normal` / `visual` / `visual_line` / `mouse` / `g` / `d_op` / `c_op` / `y_op` / `indent`）
  用 `TO()`，**严格互斥**；`g`/操作符/缩进层由单键进入，非目标键回原模式重识别
- **修饰层用 `layer_on/off` 手动管理**：`LM()` 的层号只有 4 位（0-15），
  修饰层（17/18/19/26/29）用不了 `LM()`，改在 `process_record_user` 里检测修饰键按下/松开
- **Caps 按住**：Caps 位映射为左 Ctrl（`KC_LCTL`），另用 `caps_down` 记状态（按 `record->event.key`
  的物理位置识别 Caps 位）。**只有当前是 NORMAL 模式层（16）时**才 `layer_on(normal_ctrl_layer)`（19）；
  Insert / Visual / VLINE 下不叠 19 层，Caps 只发原生左 Ctrl。
  **19 层的开关 =（`caps_down` || 左右物理 Ctrl 任一按住）且当前是 NORMAL**，统一由 `update_ctrl_layer()` 刷新——
  不能各自无脑 layer_on/off，否则 Caps 与物理 Ctrl 同时按住时，后松的那个会把另一个还按着的 19 层关掉。
  这样 NORMAL 下 Caps+C 走 NORMAL_CTRL 的 Ctrl 语义（宿主收到 Ctrl+C），不会被当成 `c→C_OP`
  **两档一致（强制）**：Caps 位在 Mac BASE(0) 与 Win BASE(2) 都必须写 `KC_LCTL`；
  Win 档写 `KC_CAPS` 会让 Caps 变成原生 Caps Lock（`get_mods()` 看不到 Ctrl，19 层不打开）——
  2026-12-03 真机 Win 档就是这一现象，属实现偏差，不是规格变更。若用 `caps_down` 记录，
  也必须按 `record->event.key` 的物理位置识别，不能按层解析后的 keycode。
  **Caps Lock 不保留**：本项目 Caps 恒为 Ctrl（vim 关闭时也是），见 §1.2。
- 原厂层的层键（`MO` / `LT` / `TO` 等）全部指向原厂自己的层（0-4），
  与 vim 层（16-31）**零冲突**
- 前缀/操作符层由单键进入，非目标键**立即回原模式并重新识别**（见 §2.0.1）
- **同 scan 时序**：17/18/19 修饰层由 `matrix_scan_user` 在整次扫描之后才刷新；修饰键与目标键落在
  同一次 matrix scan 时，层位、`get_mods()` 与影子都可能还看不到（或还留着旧值）。凡会因此改变
  键码解析的判定（Shift 层重解析、Ctrl/Alt/GUI 和弦、鼠标 Shift+J/K），都必须按 §4.3a 读
  **物理 raw matrix**（去抖前）补判

**Esc 位统一约定**（所有 16-31 层都按这一条写 keymap）：

```
  模式层（16 / 20 / 21 / 22 / 23 / 24 / 25 / 27 / 28 / 30）的 Esc 位一律写 `VIM_ESC`；
  修饰层（17 / 18 / 19 / 26 / 29）的 Esc 位写 `KC_TRNS`，穿透到下面的模式层；
  不能写 KC_NO——否则 §1.1 的判定收不到 Esc 键码，Esc 会被无声吞掉。
  收到 VIM_ESC 后按 §1.1 的判定表处理：
    NORMAL 空闲      → press 吞、release 发真 Esc 并进 Insert + 开 3s 宽限期
    Visual / VLINE   → 退选区回 NORMAL，补发恰好 1 个 Esc
    操作符 / 前缀层   → 退出未完成命令回原模式，原样发 1 次 Esc（不再进 Normal 的空闲判定）
  31 MOUSE 不在此列：Esc 与其它非鼠标键一样，按第三章的退出规则处理。
```

**层写法三条铁律（vim 各层 16-31 通用，漏一条就有键不可达）**：

```
  1. Fn 键的位置写 `KC_TRNS`
     → 否则 KC_NO 会把 BASE 的 MO(fn_layer) 挡住，Fn 组合在 vim 模式下全失效
  2. Esc 位按上面的「Esc 位统一约定」写
     → 模式层写 VIM_ESC、修饰层写 KC_TRNS；都不能写 KC_NO（否则 §1.1 收不到 Esc）
  3. 要透传的键写 `KC_TRNS`，明确要吞的才写 `KC_NO`
     → 透传：F 区 / 媒体键 / 原厂层键（MO / LT / TO）落到 BASE；
       吞掉：白名单外的字母与符号（§2.1「吞掉」清单）

  例外（这些格是真实映射，既不是透传也不是吞）：
    1-9 计数位（VIM_1..VIM_9）、4/6 位的 $ ^、SHIFT 层白名单内的键、
    以及 §3.4.2 在 Normal 下直接绑定的那几个键
```

> 记忆法：`KC_TRNS` = 这格不接管（继续往原厂层找）；`KC_NO` = 这格吞掉。
> 写错这两者不会报错，只会表现成「某个键在某个模式下没反应」。

**Fn 激活时按物理位置重解析 fn 层**（否则 Fn 组合全失效）：

```
  Fn 层 = cfg_fn_layer()（Mac 档 1 / Win 档 3），vim 层 = 16-31
  下文的 base_layer / fn_layer 都是 cfg_base_layer() / cfg_fn_layer() 的简写，
  按 default_layer 动态取（§4.5a）；Win 档不得落到 Mac 的 0/1
  QMK 按层号从高到低解析，vim 层永远压住 Fn 层
  单靠「Fn 键写 KC_TRNS」不够——vim 层的 1-9 写的是 VIM_1..9（计数），
  Fn+1 会被层 16 的数字位挡住，到不了 Fn 层

  ❌ 旧伪代码不能直接用：
     - 没判 record->event.pressed → process_record_user 在按下、松开都会进来，tap 两次 = 双击
     - tap_code16() 只走 register_code 的 HID 路径，绕开 process_record：
       VIM_TOGGLE、厂商 BLE/2.4G、RGB_MOD、QK_BOOT 这些自定义/量子键码不会执行
     - 代码里的 key 未定义（应为 record->event.key）
     - 按下吞掉、松开没进消费栈 → 先松 Fn 再松该键时会出现「无按下的松开」

  ✅ 修法（process_record_user 最前面，bootloader 判断之后；见 §二.4 优先级 0）：

    static bool fn_redispatch = false;   // 防止 process_record_quantum 递归回到本段

    static void fn_redispatch_key(uint16_t kc, keyrecord_t *record) {
        keyrecord_t fn_record = *record;                 // 复制一份，把 keycode 换成 Fn 层的
        fn_record.keycode = kc;
        fn_redispatch = true;
        process_record_quantum(&fn_record);              // 自定义/量子码走 QMK 原生处理器
        fn_redispatch = false;
    }

    // ① 松开成对：按下被 Fn 段吞掉的键，不管松手时 Fn 是否还按着，松开一律吞
    //    栈项里带「按下时的键码/类型」，出栈时执行对应的释放
    if (!record->event.pressed) {
        consumed_t e;
        if (consume_pop(record->event.key, &e)) {
            if (e.kind == CONSUMED_LAYER)  fn_layer_key(e.kc, record);       // MO/LT：执行释放
            if (e.kind == CONSUMED_CUSTOM) fn_redispatch_key(e.kc, record);  // 自定义码：转发 release
            return false;
        }
    }

    // ② 只在按下事件、且 Fn 层生效时按物理位置重解析
    if (!fn_redispatch && record->event.pressed && layer_state_is(fn_layer)) {
        uint16_t kc = keymap_key_to_keycode(fn_layer, record->event.key);  // 按物理位置查 Fn 层
        if (kc == KC_TRNS) {                                 // Fn 层不接管 → 回落到 BASE，
            kc = keymap_key_to_keycode(base_layer, record->event.key);   // **不落 vim 层**
            if (IS_MODIFIER_KEYCODE(kc) || kc == KC_TRNS) return true;   // 修饰键/空位按原生走，别 tap
        }

        if (kc == KC_NO) {                                   // 原厂显式空位：吞掉，不泄漏到 BASE
            consume_push(record->event.key, KC_NO, CONSUMED_PLAIN);
            return false;
        }
        if (kc == VIM_TOGGLE) {                              // 自定义码显式分支
            consume_push(record->event.key, VIM_TOGGLE, CONSUMED_PLAIN);
            vim_toggle();
            return false;
        }
        if (IS_QK_LAYER_TAP(kc) || IS_QK_TO(kc) || IS_QK_MOMENTARY(kc) || IS_QK_TOGGLE_LAYER(kc)) {
            consume_push(record->event.key, kc, CONSUMED_LAYER);  // 层键：松开时配对释放
            fn_layer_key(kc, record);                        // 按下：layer_on / TO
            return false;
        }
        if (IS_BASIC_KEYCODE(kc) || IS_CONSUMER_KEYCODE(kc)) {   // F 区、音量、亮度
            consume_push(record->event.key, kc, CONSUMED_PLAIN);
            tap_code16(kc);                                  // 保留用户按着的修饰（等效原厂），一次完整按下+松开
        } else {                                             // 量子/厂商自定义码：交回 QMK 原生处理器
            consume_push(record->event.key, kc, CONSUMED_CUSTOM);
            fn_redispatch_key(kc, record);                   // 按下转发；松开时同样转发 release
        }
        return false;
    }

  要点：
    - Fn 层的 KC_TRNS 回落到 **BASE**，不经过 vim 层 → 按住 Fn 期间不会触发任何 TO()，
      也就不会把 Fn 层清掉（§2.0.1 的「Fn 期间 vim 不做 TO」由此落地）
    - Fn 层的 KC_NO 一律吞掉（原厂空位不泄漏到 BASE）
    - BASE 里是修饰键（Shift/Ctrl/Alt/GUI）时 `return true` 按原生处理——否则 tap_code16
      会把「按住 Shift」变成「点一下 Shift」
    - 层键（MO/LT/TO…）不能只吞按下：栈项带 `CONSUMED_LAYER` 与键码，松开出栈时执行释放
    - 自定义/量子码也可能需要 release（如长按复位的键）：栈项记 `CONSUMED_CUSTOM`，
      松开出栈时把 release 转发给 `process_record_quantum`
    - 基础/消费者键用 `tap_code16` 已自带按下+松开，栈项记 `CONSUMED_PLAIN`（松开只吞）
    - 原厂 Fn 层通常只有一次性的媒体/RGB/BLE 键；若确有 LT/MO，按 QMK 原生语义在
      `fn_layer_key` 内实现（按下/松开分别调用对应 layer 函数）
    - 松开事件在 ① 处统一出栈，不需要知道松手时 Fn 是否还按着
    - `consume_push` / `consume_pop` 就是 §4.2 消费栈的压栈/出栈（栈项可带释放动作）
    - 这样 Fn+1 / Fn+← / Fn+Caps 在任何 vim 模式下都能用，也不需要把 vim 层的数字位改成 KC_TRNS
```

**修饰层的进入方式**（修饰层 17/18/19/26/29 不能用 `LM()`，改手动 layer_on/off）：

> **Fn 按住期间不管理修饰层**：Fn 段已把解析权接管（§2.0.0 伪代码），
> 修饰键按下/松开时只做原生处理，不要再 `layer_on` 17/18/19/26/29——
> 否则修饰层会压在 Fn 层（1）上面，Fn 组合又要多一层特判。

```
  修饰键按下时                动作                              行为
  ────────────────────────────────────────────────────────────────────────────
  Shift 按住（当前 NORMAL）   layer_on(normal_shift_l/r_layer)  大写命令（2.2）
  Shift 按住（当前 VISUAL）   layer_on(visual_shift_layer)      可视大写（2.6）
  Shift 按住（当前 VLINE）    layer_on(visual_line_shift_layer) 行选大写（2.7）
  Ctrl 按住（当前 NORMAL）    layer_on(normal_ctrl_layer)       Ctrl+F/B（2.3）
  上面任一松开                layer_off(对应层)                 回原模式
  Caps 按住                  caps_down = true；NORMAL 下同时刷新 19 层   Ctrl 语义（§1.2）
```

**修饰层的三个时机**（实现时必须写清）：

```
  ①  修饰键正常发给宿主（**不吞**）
      vim 开启时，Shift/Ctrl/Alt/GUI 照常发给电脑（QMK 原生处理），同时用来切层；
      单独按修饰键不产生字符，宿主收到也无害。
      **这是 get_mods() 能读到修饰状态的前提**——如果吞掉，get_mods() 永远是 0，
      d$/dG、Ctrl+F、大写 D、鼠标滚轮全部失效。
      唯一刻意例外：鼠标模式的底排 Alt 位由 §三.1 延迟 200ms 判定短按/长按，按下时先不发键。

  ②  TO() 会清掉所有层位，修饰层不会自动恢复
      比如 NORMAL 按 d 进 D_OP 时，如果 Shift 还按着，
      D_OP 层内要用 get_mods() 重新判断 Shift（不是靠层位）

  ③  松开时只关自己那层
      修饰键松开时执行 layer_off(自己那层)，不能碰别的层；
      否则会把刚切进去的模式层误关
```

**Shift 归属总规则**（适用于 NORMAL/VISUAL/VLINE 这些模式层）：

```
  需要 Shift 才能敲出的字符（^ $ J S V G 等），**只在对应的 *_SHIFT 层里映射**；
  非 SHIFT 层的同一物理位置映射它自己的**小写命令**（j/k/s/v/g 在 NORMAL 照常是移动/命令），
  **不是**把物理位置写成 KC_NO——那样会把 j/s/v/g 这些正常命令一起废掉。
  计数 1-9 与这些符号**不得在同一层共用物理位置**：非 SHIFT 层 4/6 位给计数，
  SHIFT 层 4/6 位给 $ ^——同一颗物理键在不同层各放一个码是正常的，同层一格里放两个码才不行
  （`z` 与其它白名单外字母一样吞掉：本项目没有 Z/ZZ 命令，也没有 Z 层）

  例外：操作符层（D_OP/C_OP/Y_OP）**不设 SHIFT 层**，而是用「物理 4 位 + get_mods()」
  区分 d$（Shift）与数字（无 Shift）；物理 g 位同样用 get_mods 区分 dG 与 dgg。
  原因：操作符层已经是「等下一个键」的临时层，再拆 SHIFT 层会多出 6 个层。
```

### 2.0.1 层互斥与切层丢弃

**层互斥（QMK 原生 `TO()`）**：

```
  TO(layer) = QMK ACT_LAYER 动作
       │
       ├── 清 layer_state 所有位
       ├── 只设目标层
       └── → 天然互斥（不嵌套）

  模式层：NORMAL / VISUAL / VLINE / MOUSE
    ├── 不嵌套
    ├── 无「回退老层」概念——**鼠标模式是唯一例外**：
    │     它记住进入前的模式，退出时 layer_move 切回去（见第三章）
    └── 切到新层 = 旧层完全退出（鼠标退出也要显式切回，不能靠 TO 的副作用）
```

**修饰层（手动 `layer_on/off`）**：

```
  layer_on(修饰层)   = 修饰键按下时开启
  layer_off(修饰层)  = 修饰键松开时关闭

  LM() 用不了：它的层号只有 4 位（0-15），而修饰层在 17/18/19/26/29
  MO() 也用不了：修饰键（Shift/Ctrl）本身不是层键
  所以由 process_record_user 检测修饰键的按下/松开，手动 layer_on/off
```

**pending = 已记录但还没被消费的计数**。操作符（d/c/y）、缩进（>/<）、前缀（g）
都是**层**，层一旦被切走就自然消失，不算 pending。

```
  pending  −─→ glue 里记录的 count（VIM_1..VIM_9 而来，后按覆盖不累加）
  黄灯     −─→ Normal 且 count 已记录（RGB 见 §3.4.3）
  清零     −─→ 命令执行完 / Esc / 切模式（Normal↔Visual↔VLINE↔鼠标）/ vim 关闭
              **例外：进操作符层（D_OP/C_OP/Y_OP/INDENT）不清**——3dd/3dw/3>> 靠这个
```

**Fn 层特殊**：`TO()` 会清掉所有层，包括 Fn 层。所以规则是：

```
  按住 Fn 期间  ──→ vim 不做任何 TO()；Fn 层按键全部由键盘自己处理
                   实现：Fn 段重解析时，Fn 层的 KC_TRNS 回落到 BASE（§2.0.0 伪代码），
                   不经过 vim 层，所以不会触发 vim 的 TO()/layer_move；
                   Fn+Caps 的 VIM_TOGGLE 也只翻转开关，松开 Fn 后才切层（§1.2）
  松开 Fn 之后 ──→ 恢复正常 vim 行为
  也就是说：Fn 优先级高于 vim，两者不叠加
```

**切层时 count 保不保留**：

```
  保留（不清零）  进操作符层（D_OP / C_OP / Y_OP / INDENT）
                  —— 3dd / 3dw / 3>> 都要求 count 跨过这一步
  清零           切到 Normal / Visual / Visual-Line / 鼠标、Esc、vim 关闭
```

**切层丢弃其它状态**：模式切换（`TO()`）会丢弃未完成状态：

```
  计数（按 3 后切模式）──────→ 清零
  操作符（进了 D_OP 再切模式）→ 层被切走，等于丢弃（w 不会变 dw）
  前缀（进 normal_g 再切模式）→ 层被切走，等于丢弃
```

例：`d` → 切模式 → 回 NORMAL 按 `w`，只执行 `w`，不残留 `dw`。

**「非目标键重新识别」怎么做**（操作符/前缀层必须靠这个才能回退）：

```
  问题     QMK 交给回调的已经是「按当前层解析后的键码」，
           非目标格写 KC_NO 后，回调只拿到 KC_NO，拿不回原键是什么
  做法     非目标格不写 KC_NO，统一写一个标记键码 VIM_PASSTHRU
           glue 收到它时：
             ① 用 record->event.key 取物理位置（row/col）
             ② 切回原模式层
             ③ keymap_key_to_keycode(原模式层, 位置) 重新解析这个键
             ④ 把解析结果再走一遍按键处理
  例外     数字键在**模式层**保持原有映射（VIM_1..9 → 记录 count）；
           进操作符层后按数字**吞掉**（不支持 d3w，要写 3dw）
```

**可视选区的状态**（VISUAL / VISUAL_LINE 共用）：

```
  anchor   选区固定端（进入时 = 光标位置）
  cursor   活动端（随移动键变化）
  dir      方向：R（向右/向下扩）、L（向左/向上扩）
  off      行选偏移：VISUAL_LINE 时记录活动端相对 anchor 的行数

  进入     anchor = cursor = 光标位置；dir = R
  h/l      字符级：cursor 左右移一格
  j/k      行级：cursor 上下移一行
  w/b/e    按词移动（字符级）/ 按行移动（行级）
  0/$/^    到行首/行尾/首个非空白
  G/gg     到文档末/首（之后 off 失效，不许反向）
  动作键   先按 anchor↔cursor 把选区补齐，再执行动作，然后退出
```




### 2.1 普通（NORMAL）

**本层只放「不需要 Shift」的键**；需要 Shift 的（^ $ > < J S V G）全在 2.2。
（`z` 与其它白名单外字母一样在本层吞掉：本项目没有 Z/ZZ 命令。）

```
  NORMAL 层
   │
   ├── 1. 切层
   │    ├── v ────────→ VIM_V（glue 先发「Shift+→」预选 1 字符，再切到 VISUAL 层）
   │    └── g ────────→ TO(g_normal)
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
   │    │    └── w/b/e → VIM_W/B/E（单键发 Ctrl+箭头；有计数/操作符时交 glue 当目标）
   │    │
   │    └── 3b. 前缀与计数
   │         ├── 操作符 ── d → TO(delete_op_layer)   c → TO(change_op_layer)   y → TO(yank_op_layer)
   │         └── 计数 ───── 数字 1-9 → VIM_1..VIM_9（glue 只记 count）
   │                        （右 Shift 按着时例外：数字位发 F 区，见 §2.9）
   │
   ├── 4. 其他按键
   │    ├── 其他字母 ──→ 吞掉（不发宿主）
   │    ├── 其他符号 ──→ 吞掉；但 §3.4.2 里 Normal 直接绑定的那些键（Backspace / Space / - / Shift+= / `/`）例外
   │    ├── Esc ───────→ VIM_ESC（press 吞、release 按 §1.1 判定，见 §2.0.0 Esc 约定）
   │    ├── 非 vim 键（F 区 / 媒体键 / 功能键）──→ 透传
   │    └── Fn 位 ─────→ KC_TRNS（穿透到 BASE 的 MO(fn_layer)；写 KC_NO 会把 Fn 组合挡住）
   │
   └── 5. 修饰符情况
        ├── Shift ────→ 左 Shift 进 normal_shift_l_layer，右 Shift 进 normal_shift_r_layer
        ├── Ctrl ─────→ 进 normal_ctrl_layer（f/b 走 Vim 翻页；h/j/k/l 仅无方向键键盘作方向；其余字母发 BASE 值；见 §2.3）
        ├── Alt ──────→ 运行时读 get_mods()：按住 Alt 时该键直接发 BASE 值
        ├── GUI ──────→ 运行时读 get_mods()：按住 GUI 时该键直接发 BASE 值
        └── h/j/k/l 例外（仅无方向键键盘）：按住 Ctrl/Alt/GUI 时仍作方向键
                        （Ctrl+h = Ctrl+←、Win+h = Win+←；见 §2.3 / §3.4.2）
                        有方向键的键盘（如 Air75）h/j/k/l 按上面的规则发 BASE 值，
                        方向键组合直接用键盘自己的物理方向键
```

> **「吞掉」与「回原模式重识别」的区别**（两种都是不发宿主，但语义不同）：
>
> ```
>   吞掉          只发生在模式层内部（NORMAL 的 q/z、SHIFT 层的白名单外）
>                 含义：这个键在该模式下没有功能，直接丢弃
>   回原模式重识别  只发生在 g / 操作符 / 缩进层（它们是「等下一个键」的临时层）
>                 含义：先 layer_move(原模式)，再把该键当新命令重新识别
>                 不能简单吞掉，否则 d 后面按个错的键会把后续输入也吃掉
> ```

> **需要 Shift 的键不在这里**：`> < J S V G $ ^` 全部在 2.2 的 SHIFT 层（17/18）处理，
> 本层对应物理位置（. / , / j / s / v / g / 4 / 6）按 2.2 的写法处理，不重复列。
> `z` 没有对应的 SHIFT 命令，本层直接吞掉（没有 Z 层）。

> **Fn 位必须写 `KC_TRNS`**：本层里 BASE 的 `MO(fn_layer)` 所在那颗物理键，
> 若按「白名单外吞掉」写成 `KC_NO`，Fn 键在 Normal 下就再也到不了 BASE 层，
> Fn 组合（音量 / 亮度等）全部失效——这就是 §2.0.0「层写法三条铁律」第 1 条。

**触发**：`TO(normal_layer)`

### 2.2 普通的 SHIFT（NORMAL_SHIFT）【目的：大写与需 Shift 的符号】

**本层按「物理位置」列，不按字符列**（`Shift+4` 就是位置 4）。

```
  NORMAL_SHIFT 层（Shift 已按住）
   │
   ├── 1. 切层
   │    ├── v ────────→ VIM_VLINE（先发 Home、Shift+End 选中整行，再切到 VISUAL_LINE 层）
   │    ├── . ────────→ VIM_INDENT_GT（记 vim_indent_dir = +1，再 TO(indent_layer)）  （> = Shift+.）
   │    └── , ────────→ VIM_INDENT_LT（记 vim_indent_dir = −1，再 TO(indent_layer)）  （< = Shift+,）
   │
   ├── 2. 字母成单个键
   │    └── x → VIM_X_UPPER ──→ X（删前一字符；不能直接映射 KC_BSPC，
   │                              否则带 Shift 变前进删除）
   │
   ├── 3. 字母成单个层键码
   │    ├── d → VIM_D_UPPER ──→ D（删到行尾）
   │    ├── c → VIM_C_UPPER ──→ C（改到行尾）
   │    ├── y → VIM_Y_UPPER ──→ Y（复制行，行级）
   │    ├── s → VIM_S_UPPER ──→ S（改整行 ≡ cc）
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
   │    └── 右 Shift + 数字/符号 → F 区，优先于上面的映射（见 §2.9）
   │
   ├── 5. 其他字母
   │    └── 白名单外一律吞掉（不发宿主；含 z → Z，本项目不提供）
   │
   └── 6. 修饰符情况
        └── 回退：松开 Shift 回 NORMAL
```

> **H/K/L 不提供**（H 需读视口、K/L 无对应命令）；`J`、`S` 提供，映射见上。

**触发**：左 Shift 按下 `layer_on(normal_shift_l_layer)`，右 Shift 按下 `layer_on(normal_shift_r_layer)`；松开对应 `layer_off`。
左 Shift 与右 Shift 都算，行为完全一致（见 §2.9）。

**Esc 位例外**：本层的 Esc 位置写 `KC_TRNS`（穿透到 NORMAL 层的 `VIM_ESC`），
按 Esc 后走 §1.1 的 Normal 空闲判定（真 Esc + 进 Insert + 开 3s 宽限期）——
「白名单外吞掉」不适用于 Esc。所有 vim 层的 Esc 写法见 §2.0.0「Esc 位统一约定」。

**重要**：本层所有键码都必须在 glue 发键前清掉物理 Shift，否则 `D` 会变成 `Ctrl+Shift+X`。

### 2.3 普通的 CTRL（NORMAL_CTRL）【目的：VIM 的 Ctrl 单字母指令】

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
   ├── 4. 其他字母
   │    ├── h/j/k/l ──→ 仅无方向键键盘：KC_LEFT/DOWN/UP/RIGHT（Ctrl+h = Ctrl+←）
   │    │                 有方向键的键盘（如 Air75）：透传 BASE 值，不作方向键
   │    └── 其余字母/符号 → 透传（显式写 BASE 值，不能用 KC_TRNS——NORMAL 的 KC_NO 会挡住穿透）
   │
   ├── 5. Esc
   │    └── KC_TRNS（穿透到 NORMAL 的 VIM_ESC，见 §2.0.0 Esc 约定）
   │
   └── 6. 修饰符情况
        └── 回退：松开 Ctrl 回 NORMAL
```

**触发**：19 层由 `update_ctrl_layer()` 统一开关（条件见 §2.0.0：`caps_down || 左右物理 Ctrl`，
且当前是 NORMAL）；左右 Ctrl 与 Caps 都算，不能各自直接 layer_on/off。

### 2.4 可视模式（VISUAL）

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
   │    ├── y ────────→ VIM_VIS_Y（glue 发 Ctrl+C + Esc，回 NORMAL）
   │    ├── c s ──────→ VIM_VIS_C / VIM_VIS_S（glue 发 Ctrl+X，进 INSERT）
   │    └── p ────────→ VIM_VIS_P（glue 发 Ctrl+V + Esc，回 NORMAL）
   │
   │    > g ──→ TO(g_visual)（可视 g 前缀，等 gg；见 2.8a）
   │
   ├── 4. 其他字母
   │    └── 吞掉（非法键，留在 VISUAL，不产生 pending）
   │
   └── 5. 修饰符情况
        ├── Shift ────→ 进 VISUAL_SHIFT 层（2.6）
        └── 动作后回退：d/x/y/p → NORMAL；c/s → INSERT
```

**进入**：`v`（NORMAL 层）。进入时先发一个 `Shift+→` **预选光标下 1 个字符**（Vim 的 `v` 立即可见选区），
glue 据此记 `lo=0, hi=1, 方向=R`。

### 2.5 可视行模式（VISUAL_LINE）

```
  VISUAL_LINE 层
   │
   ├── 1. 切层
   │    ├── v ────────→ 切回 VISUAL
   │    └── Esc ──────→ VIM_ESC（退选区回 NORMAL，补发 1 个 Esc；见 §1.1）
   │
   ├── 2. 字母成单个键
   │    ├── h l 0 ──────→ 不发键（行范围不变，吞）
   │    │   （^ $ 需要 Shift，在 VLINE_SHIFT 层处理，见 2.7；G 同理）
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
   │    > g ──→ TO(g_vline)（行选 g 前缀，等 gg；见 2.8b）
   │
   ├── 4. 其他字母
   │    └── 吞掉（非法键，留在 VISUAL_LINE）
   │
   └── 5. 修饰符情况
        ├── Shift ────→ 进 VLINE_SHIFT 层（2.7）
        └── 动作后回退：d/x/y/p → NORMAL；c/s → INSERT
```

**进入**：`V`（NORMAL_SHIFT 层，见 2.2）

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
- **DOWN 态（向下扩选）先 `Shift+→`** 把行尾换行纳入，再 Ctrl+X/C；UP 态不补（会多选一行）
  ——具体序列见 §4.5b 的 `VIM_VIS_D/X/Y/C/S` 与 `VIM_D_UPPER/C_UPPER` 行

### 2.6 可视 SHIFT（VISUAL_SHIFT）【目的：可视模式的大写命令与 Shift 符号】

**按物理位置列**（同 2.2）。

```
  VISUAL_SHIFT 层（Shift 已按住）
   │
   ├── 1. 切层
   │    └── v ────────→ TO(visual_line_layer)（V = 切行选）
   │
   ├── 2. 字母成单个键
   │    └── （无）
   │
   ├── 3. 字母成单个层键码
   │    ├── d → VIM_D_UPPER ──→ D（删选区到行尾）
   │    ├── c → VIM_C_UPPER ──→ C（改到行尾）
   │    ├── y → VIM_VIS_Y ──→ Ctrl+C + Esc（复制选区，回 NORMAL）
   │    └── g → VIM_VIS_G ──→ G（扩选到文档末 Ctrl+Shift+End）
   │
   ├── 4. 数字与符号位
   │    ├── 4 → VIM_VIS_DOL   ──→ $（扩选到行尾，不含换行）
   │    ├── 6 → VIM_VIS_CARET ──→ ^（扩选到行首）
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

### 2.7 行选模式的 SHIFT（VLINE_SHIFT）

**行选和字符选各有独立的 Shift 层（左右 Shift 共用）**：`visual_shift_layer` 与 `visual_line_shift_layer`，
按当前模式（VISUAL 还是 VISUAL_LINE）决定动作语义。本层只服务行选（VISUAL_LINE），
`VIM_D_UPPER` / `VIM_C_UPPER` 的字符选分支属于 VISUAL_SHIFT（2.6），不在这里。

```
  VLINE_SHIFT 层（Shift 已按住）
   │
   ├── 1. 切层
   │    └── v ────────→ 在 VISUAL ↔ VISUAL_LINE 之间切换
   │
   ├── 2. 字母成单个键
   │    └── （无）
   │
   ├── 3. 字母成单个层键码
   │    ├── d → VIM_D_UPPER ──→ D（删整行：DOWN 态先 Shift+→ 再 Ctrl+X；UP 态直接 Ctrl+X；
   │    │                          不要先 Home，否则会把多行选区塌成一行；UP 态是未验证假设，见 §4.5b）
   │    ├── c → VIM_C_UPPER ──→ C（同上，改；删完整行后补空行、进 INSERT）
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

### 2.8 普通的 G（normal_g 层）【目的：g 前缀用层实现】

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

**进入**：NORMAL 层按 `g` → `TO(g_normal)`

**退出与回退**（`TO(g_normal)` 会清掉 NORMAL 层的位，必须显式切回）：

```
  g → g ────→ 发 Ctrl+Home，然后 TO(normal_layer) 回 NORMAL
  非 g 键 ──→ 先 TO(normal_layer)，再把该键当新命令重新识别
              （是 vim 键就按 NORMAL 层的语义执行；非 vim 键原样透传）
  Esc ─────→ TO(normal_layer)，不消费；发 1 次 Esc 给宿主，
              不再进入 Normal 层的空闲 Esc 判定（不会进 Insert）
```

**为什么不能靠键表固定切走**：按 `g` 之后如果按的不是 `g`，要先切回普通模式、
把这个键当新命令重新处理。「看完下一个键再回头改判」静态键表做不到，只能在按键运行时做。
——因为「被吞的键要重新识别」必须在运行时做。


### 2.8a 可视 G 前缀（VISUAL_G）【目的：可视模式下 gg 扩选到文档首】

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

**进入**：VISUAL 层按 `g` → `TO(g_visual)`

**退出**：

```
  g → g ────→ Ctrl+Shift+Home（扩选到首），然后 TO(visual_layer) 回 VISUAL
  非 g 键 ──→ 先 TO(visual_layer)，再把该键当新命令重新识别
  Esc ─────→ 回 VISUAL 后再按 VISUAL 的 Esc 规则处理
```

### 2.8b 行选 G 前缀（VLINE_G）【目的：行选模式下 gg 扩选到文档首】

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

**进入**：VISUAL_LINE 层按 `g` → `TO(g_vline)`

**退出**：

```
  g → g ────→ Ctrl+Shift+Home（扩选到首），然后 TO(visual_line_layer) 回 VISUAL_LINE
  非 g 键 ──→ 先 TO(visual_line_layer)，再把该键当新命令重新识别
  Esc ─────→ 回 VISUAL_LINE 后再按 VISUAL_LINE 的 Esc 规则处理
```

### 2.9 右 Shift

**左右 Shift 在 SHIFT 层上行为一致**：vim 开启时都进对应模式的 SHIFT 层；vim 关闭时都是普通修饰键。

```
  vim 开启
    左 Shift 按住 ──→ 进 SHIFT 层（按当前模式选 normal/visual/visual_line 的 SHIFT 层）
    右 Shift 按住 ──→ 同上，SHIFT 层行为完全一致
    松开           ──→ layer_off，回原模式

  vim 关闭
    左右 Shift ───→ 普通修饰键（原厂行为，不做任何拦截）
```

**右 Shift + 数字 → F 区（任何模式都生效）**：

```
  右 Shift + 1..9 ──→ F1..F9
  右 Shift + 0 ────→ F10
  右 Shift + - ────→ F11
  右 Shift + = ────→ F12

  与层无关：Insert / Normal / Visual / Visual-Line / 鼠标模式都成立，
            不依赖 normal_shift / visual_shift / vline_shift 任何一层；
            右 Shift 按着时，层里 1-9/0/-/= 位的映射（计数、$ ^、吞掉）一律让位给 F 区。
  实现：在 process_record_user 最前面按「物理右 Shift 按着 + 数字位」判定，
        改发裸 F 键（不带 Shift 修饰），原数字键吞掉；松开同样吞掉，避免漏出数字。
        右 Shift 本身照常发给宿主（修饰键不吞，见 §2.0.0 时机①）。
```

### 2.10a 删除操作符（D_OP）【目的：d 之后的单键目标用层实现】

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
   │    ├── 物理 4 位（$/4 同格）→ VIM_OP_DDOL（glue 读 get_mods：有 Shift → d$；无 Shift → 吞掉）
   │    └── 物理 g 位（G/g 同格）→ VIM_OP_DG_OR_GG（glue 读 get_mods：有 Shift → dG；
   │                                无 Shift → 记「第一次 g」，再按 g = dgg）
   │
   ├── 4. 其他字母
   │    └── 非目标键：先回 NORMAL，再把该键当新命令重新识别
   │
   └── 5. 修饰符情况（**操作符层里 Shift 用 get_mods() 运行时判断**）
        ├── 物理 4 位：无 Shift → 数字（吞掉，count 已在 NORMAL 层记过）
        │               因此**操作符之后不能再给计数**：`d3j` / `c2w` 这类写法打不出来，
        │               计数只能放在操作符之前（`3dj` / `2cw`）。原文遗留偏差，见 §3.3.7
        │               有 Shift → $ → 按 VIM_OP_DDOL 序列执行（d$）
        ├── 物理 g 位：无 Shift → VIM_OP_DG_OR_GG（等第二个 g = dgg）
        │               有 Shift → 按 VIM_OP_DG 序列执行（dG）
        └── Esc → VIM_ESC：回 NORMAL，发 1 次给宿主，不进 Insert；
            非目标键 → 回 NORMAL 后重新识别
```

**进入**：NORMAL 层按 `d` → `TO(delete_op_layer)`
**计数**：数字在 NORMAL 层已记进 glue 的 count，层里按目标后由 glue 按 count 执行

### 2.10b 修改操作符（C_OP）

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
**回退**：Esc → VIM_ESC（回 NORMAL，发 1 次给宿主，不进 Insert）；
非目标键 → 回 NORMAL 后重新识别
**执行后**：c 类执行完回 **BASE（Insert）**，不是回 NORMAL

### 2.10c 复制操作符（Y_OP）

与 D_OP 同一套目标键，动作换成「复制」（只写剪贴板，不改内容）：

```
  yy → VIM_OP_YY（复制 N 行）    yw → VIM_OP_YW    yb → VIM_OP_YB
  ye → VIM_OP_YE                yj → VIM_OP_YJ    yk → VIM_OP_YK
  yl → VIM_OP_YL                y0 → VIM_OP_Y0    y$ → VIM_OP_YDOL
  yG → VIM_OP_YG                g  → VIM_OP_YG_OR_GG（第二次 g = ygg）
```

> 物理格处理同 §2.10a：4 位放 `VIM_OP_YDOL`、g 位放 `VIM_OP_YG_OR_GG`，Shift 由 glue 读 get_mods()。

**进入**：NORMAL 层按 `y` → `TO(yank_op_layer)`
**回退**：Esc → VIM_ESC（回 NORMAL，发 1 次给宿主，不进 Insert）；
非目标键 → 回 NORMAL 后重新识别
**执行后**：回 NORMAL（复制不进入 Insert）

### 2.10d 缩进操作符（INDENT）

```
  INDENT 层（方向已存在 vim_indent_dir 里）
   │
   ├── 1. 切层
   │    └── （无）
   │
   ├── 2. 字母成单个键
   │    └── （无）
   │
   ├── 3. 字母成单个层键码（目标）
   │    ├── 物理 . 位（>）──→ VIM_OP_GT（缩进：发 Tab；N 行则 N 行）
   │    ├── 物理 , 位（<）──→ VIM_OP_LT（反缩进：发 Shift+Tab；N 行同理）
   │    ├── w/b/e/j/k ──→ VIM_OP_IND_W / IND_B / IND_E / IND_J / IND_K
   │    │                  （**方向派发码**：每个 motion 位置只放这一个码，避免 QMK 一格两码；
   │    │                    glue 按 `vim_indent_dir` 选 GT_*（Tab）或 LT_*（Shift+Tab）的序列）
   │
   ├── 4. 其他字母
   │    └── 非目标键：先回 NORMAL，再把该键当新命令重新识别
   │
   └── 5. 回退
        ├── Esc → VIM_ESC：回 NORMAL，发 1 次给宿主，不进 Insert
        └── 执行完（>>/<< 或 >motion）→ 回 NORMAL
```

**进入**：**NORMAL_SHIFT 层**按 `>`（Shift+.）或 `<`（Shift+,），由入口键码 `VIM_INDENT_GT` / `VIM_INDENT_LT`
把方向存进**模块级变量 `vim_indent_dir`（+1 / −1）**，再 `TO(indent_layer)`。

> `TO()` 不记方向，`get_mods()` 也判不出来——进层后 > 与 < 的 Shift 状态完全相同（都按过 Shift）。
> 所以方向只能由入口键码存变量；层里每个 motion 位置只放一个 `VIM_OP_IND_*` 派发码。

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
           c 系列（cw/cc/C/s/S）→ 删完补空行后进 BASE（Insert）
  自叠 ──→ 层里再按 d / c / y（dd / cc / yy）
  回退 ──→ Esc 或非目标键：回 NORMAL 并重新识别
  注意 ──→ 任何路径都必须有明确的层归还：不能只写「执行完回 NORMAL」，
           c 类（cw/cc/C/s/S）执行完回 BASE（Insert），不是回 NORMAL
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
  gg ───────→ Ctrl+Home（文档首，经 normal_g 层）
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
> 每次 dd/yy/Y/行选/dj 置行级，s/dw/yl 置字符级；
> 用户从别处复制的内容无法判断，**默认按字符级**处理。


```
  整行来自      dd / yy / Y / 行选 / dj
  几个字符来自  s / dw / yl
  x / X 不写剪贴板：所以 x 之后按 p，粘的是别处复制的内容，不是刚删的字
```

```
  字符级 p ──→ 光标字符之后（先 →）
  字符级 P ──→ 光标字符之前（直接粘）
  行级   p ──→ 下一行新建一行（先 End,→）
  行级   P ──→ 当前位置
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

- `dd` **能删最后一行，也不在开头留空行**。做法：选到行尾后，再多选一个字符，把行尾那个换行一起选中。
- 整条 `dd` 只产生**一次删除**（一个 `Ctrl+X`），所以按一次 `u` 就能全部还原，和真 Vim 一样。
  例外：**文档最后一行没有换行时，删完会留一个空行**（`Shift+→` 无处可去），这是已知偏差。
- `cc`/`S` 与 `dd` **不同**：按 Vim 语义**留一个空行**（`Ctrl+X` 后补 `Shift+Enter,←`），三种行位置都正确，无名寄存器是**行级**（含换行）。

#### 3.3.5 缩进

```
  > / < + 移动 ──→ 缩进 / 反缩进（到移动范围）
  >> / << ──────→ 当前（或 N 行）缩进 / 反缩进

  缩进字符用 Tab：缩进发 Tab，反缩进发 Shift+Tab（不使用空格缩进）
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
```

**记不住就不会重复（上限 64 键）**：`3i` 这类命令要先把你打的字**记下来再重放**，
最多记 64 个**字符键**（不含入口与数字）。超过 64 个字符键就**只插一遍**，不会插一半；
此时上面那条「补一个左方向键」**仍要做**（保证光标位置对）。
——补偿是光标语义，与录制是否溢出无关。

#### 3.3.7 计数（**本项目为单数字，见 §3.2**）

> 注意：本项目采用**单数字**计数（1-9，后按覆盖，不累积、不乘积）；
> 不是多位计数，也不支持 `2d3w` 这种前后相乘。

```
  作用于 ──→ 移动、行操作（3dd / 3yy / 3cc）、缩进（3>>）、单键编辑、3C / 3D / 3Y
  插入入口 ─→ N 加在 i/a/I/A/o/O = 键入的文本重复 N 次（平铺，不嵌套）
              ├── i/a/I/A ── 只重复文本，不重发入口（宿主无模态，重发 a/A 会多移一列）
              └── o/O ───── 每次重复都重发入口（Vim 的计数开行 = 每行一次）
  范围   ──→ s/S/c/cc/C 的计数是范围（删几个字符/几行），文本只插一次
  丢弃   ──→ G gg v V
  不支持 ─→ **操作符之后的计数**（d3j / c2w / y2w）：操作符层把 4 位数字吞掉了，
            计数只能写在操作符之前（3dj / 2cw）；原文遗留偏差（见 §2.10a）
```

#### 3.3.8 前缀键

```
  g + g ──→ gg（文档首，经 normal_g 层）
```

g 前缀只认唯一的后续键 `g`；按到其它键则**回原模式并把该键当新命令重新识别**（非 vim 键则原样透传）。

#### 3.3.9 Visual / Visual-Line

```
  v ──→ 进入 Visual（字符级）
  V ──→ 进入 Visual-Line（行选）：进入即选中整行（Home → Shift+End），移动按整行扩展
  移动键（可带计数，如 3l）──→ 扩展选区；两模式输出不同，见 §2.5「关键差异」
  d / x ──→ 删除选区（VIM_VIS_D / VIM_VIS_X：glue 发 Ctrl+X，直接作用于当前选区）
  y ──────→ 复制选区（VIM_VIS_Y：Ctrl+C，随后补 Esc 取消宿主残留选区）
  c / s ──→ 修改选区（VIM_VIS_C / VIM_VIS_S：Ctrl+X，进入 Insert）
  p ──────→ 粘贴覆盖选区（VIM_VIS_P：Ctrl+V + Esc）
  Esc ────→ 退出选区回 Normal
```

**动作按行、与方向无关**：`y`/`d`/`x`/`c`/`s` 先保证字符选区覆盖**整行**（DOWN 态补一次 `Shift+Right` 把行尾换行纳入），因此 `V y` 得到 **linewise 寄存器**（含 `\n`），`V j y` / `V k y` / `V gg y` 都复制**完整多行**；`V d` 真正**删掉整行**；`V c` 与 `V s` **完全等价**。

**已知偏差**：

```
  词动作 ──→ w/e/b 按整行近似（Vim 是词动作）
  光标  ──→ 动作后停在活动端（Vim 停在选区首行）
  末行  ──→ 无换行时 V d 留一个空行、V y 的寄存器少一个换行
  反向  ──→ 用 G/gg 扩过选区后再往反方向移动容易出错（程序记不住起点在哪行）；
            要反向选请退出重选，不要接着移动
            （v 路径的重锚尚未接入，vbd 会得到空选区→Ctrl+X 可能切整行）
  V y p ─→ V y 得行级寄存器，p 按行级规则在下一行新建粘贴
  软上限 ──→ 一条命令最多发 256 个按键动作（防失控的保护值，不是队列）；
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
  Space ────→ 左键：短按单击、长按（≥200ms）拖动
  Enter ────→ 右键
  左/右 Shift ──→ 不退出鼠标模式（正常发给宿主；get_mods() 能读到，同 scan 时按 §4.3a 补判，供 Shift+J/K）
  Ctrl/Alt/Gui ──→ 按下即退出，自动松开所有鼠标键/指针/滚轮，回原模式并重新识别该修饰键
  方向键 = 指针移动，不是「其它键」：按住持续移动，松开停止（不退出鼠标模式）
  其它非修饰键 ──→ 立即退出，自动松开所有按下的鼠标键/指针/滚轮，回原模式并重新识别该键码
```

#### 3.4.2 键盘层实现（Normal 下）

```
  Backspace ──→ 左移（←）
  Space ──────→ 右移（→）
  - ──────────→ 上一行行首（Up + Home）
  Shift+= ────→ 下一行行首（Down + Home）
  Ctrl+F/B ───→ 下翻页 / 上翻页（PgDn / PgUp）
  / ──────────→ 调用宿主查找（Ctrl+F）
  Enter / Tab → 透传真实按键
```

**Shift+Esc（仅 Insert）**：左 `Shift` = `~`、右 `Shift` = `` ` ``（右 Shift 剥离，不发 Shift）；用 QMK 原生组合键码发出，不做按键快照。

**Esc（Insert ↔ Normal 切换）**：`Insert` 按 `Esc` → 吞键进 `Normal`（不发 Esc）；`Normal` 空闲按 `Esc` → 发真实 `Esc` 回 `Insert`，并开启 **3s 宽限窗口**（窗口内再按 `Esc` 仍是真实 `Esc`，不切回 Normal；窗口过期后恢复切换语义）。

- **Normal 下按住 `Ctrl`/`Alt`/`GUI`**：普通键组合原样透传宿主（如 `Ctrl+C`）。实现分两路：Ctrl 由 `normal_ctrl_layer`（19）显式写 BASE 值；Alt/GUI 没有层，运行时读 `get_mods()` 判断后把该键按 BASE 值发出（修饰键不吞，见 §2.0.0 时机①）。**`h/j/k/l` 只对没有方向键的键盘例外**——那种键盘没有物理方向键，按住 Ctrl/Alt/GUI 时仍作方向键（`Ctrl+h` 发 `Ctrl+←`、`Win+h` 发 `Win+←`，见 §2.3）；有方向键的键盘（如 Air75）直接透传 BASE 值。
- **Shift+Esc** 改发的 `~`/`` ` `` 用 QMK 原生组合键码成对发出（自带按下+松开）。
> §2.9 的右 Shift 规则：SHIFT 层上与左 Shift 完全一致（都进 SHIFT 层）；另有右 Shift + 数字 → F 区（任何模式）。

- **右 `Shift`**（仅 vim 开启）：在 SHIFT 层上与左 Shift 行为完全一致——左 Shift 进 `normal_shift_l_layer`、右 Shift 进 `normal_shift_r_layer`，字符选/行选用共用的 `visual_shift_layer`/`visual_line_shift_layer`。另外右 Shift + 数字在任何模式下都发 F 区（§2.9）。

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
> 未在表里的层（操作符/前缀/Shift 修饰层）沿用其所属模式的颜色。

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
  点重复 ───→ `.`（需录制整条修改命令，层化方案不提供）
  其它 ─────→ 替换模式 R、段落移动 {}、屏幕行 gj/gk/gJ
              （`gJ` 不保证不误触：它按 Shift+j 会先激活 SHIFT 层，见 §2.2）
```

原因：键盘只能发键码，无法读取编辑器缓冲区；上述命令要么需读文本，要么依赖具体编辑器行为。

其余**非 vim 键码**一律原样透传——但 **NORMAL 层吞掉的字母与符号是例外**（见 §2.1 第 4 类），
它们不会到达这一条规则。

> 注：执行层**禁用阻塞式 `wait_ms`**（发键是成对的，不需要等待）；仅键盘层的保命流程（如 bootloader 组合键）可例外使用 `wait_ms`。


# 二、fn 层规范

> **前提**：这些键位依赖键盘自身的硬件与固件能力；键盘没有的能力，本规范不要求实现。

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
    Mac/Win 是机身侧面**物理拨动开关**（SYS_MODE_PIN = C1，ansi.c:305-316），
    不是右 Cmd；本项目保留该开关，两档各一套层，**不做 Win→Mac 映射**：
      Mac 档：BASE=0、FN=1（底排 Ctrl / Opt / Cmd）
      Win 档：BASE=2、FN=3（底排 Ctrl / Win / Alt）
    Caps 位 [3,0]：原厂两档都是 KC_CAPS；本项目两档 BASE 都写 KC_LCTL
    （Caps=Ctrl，Caps Lock 不保留，见 §1.2 / §2.0.0）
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
  规则 1 ──→ FN 层直接沿用原厂 keymap：本项目不重新定义、不拦截原厂已有的键
  规则 2 ──→ 只有【强制覆盖】的 3 组键（音量/亮度/VIM_TOGGLE）由本项目接管
  规则 3 ──→ 原厂没有、本项目也做不到的，不做也不假装做
```

## 二.2 硬件前提

```
  项            需要键盘具备
  ────────────────────────────────────────────────────────────────
  Fn 层          有 Fn 键，且固件支持对应层
  F1-F12         无特殊要求（标准键码）
  音量/亮度      键盘能发媒体键（KC_VOLD/VOLU/BRIU/BRID）
  电量           无线键盘，能读电池电量
  蓝牙/无线      三模键盘，由厂商固件处理
  初始化         QMK 的 EEPROM reset 可用
  bootloader     键盘原厂固件自带 bootloader 键位（本规范不修改、不覆盖）
  休眠/唤醒      无物理开关、非 USB 有线时才有意义；唤醒键由布局决定
  Fn+T 有线      三模键盘，支持切换到 USB 有线
  RGB            键盘有 RGB 灯
```

> 底排布局不满足 §二.0 的键盘，先对齐逻辑键位；鼠标模式的入口就是该 **Alt 位**（§三.1）。

## 二.3 键位

**FN 层直接沿用原厂 keymap，只有下面几条强制覆盖。**

```
  【强制覆盖】由本项目定义
    Fn+← / Fn+→   音量- / 音量+
    Fn+↑ / Fn+↓   亮度+ / 亮度-
    Fn+Caps       开关 vim（VIM_TOGGLE）

  【沿用原厂】本项目不改，照抄键盘原 keymap
    F 区 1..0 / - / =     F1..F12
    电量、蓝牙/无线、休眠/唤醒、有线模式、初始化、Ctrl+Alt+Del
    bootloader 组合键
    RGB 键
    → 具体键位以原厂 keymap 为准；本项目只要求这些功能仍然可用
```

> 【强制覆盖】表示：即使键盘原厂另有映射，也以本项目为准；
> 未标注的键位一律沿用原厂，本项目不重新定义、也不拦截。
> 实现方式：在**原厂 Fn 层**的对应物理位置写本项目的键码（音量/亮度媒体键、Caps 位写 `VIM_TOGGLE`），
> 由 §2.0.0 的 Fn 重解析按物理位置读到；不改动原厂层的其余格子。
> Fn+Caps 在 Air75 上**可用**（真机验证过）：Fn 是固件层的普通键，Caps 位能正常解析到
> `VIM_TOGGLE`，不依赖任何硬件特殊组合。

## 二.4 处理顺序

**FN 层沿用原厂，本规范只在两处介入**：

```
  按键按下后按这个顺序判断（QMK 的 process_record_user 钩子）
    │
    ├── 0. bootloader 键位（最高优先级，本规范完全不介入）
    │
    ├── 1. 强制覆盖（本项目接管，见 二.3）
    │        ├── Fn+← / Fn+→ → 音量- / 音量+
    │        ├── Fn+↑ / Fn+↓ → 亮度+ / 亮度-
    │        └── Fn+Caps → VIM_TOGGLE（开关 vim）
    │
    ├── 2. 原厂 keymap 的其余键（F 区、电量、蓝牙、休眠、初始化、RGB…）
    │        └── 本项目不拦截、不重新定义，照原厂行为走
    │
    └── 3. vim 逻辑（只在 vim 开启时接管模式内的键）
```

> **第 1、2 步由 §2.0.0 的「Fn 按住重解析」统一实现**：Fn 层有定义就按 Fn 层发，
> 透明回 BASE、空位吞掉；VIM_TOGGLE 走显式分支。这一段必须排在第 3 步（vim 逻辑）之前，
> 且排在 bootloader 判断之后（优先级 0 不归本规范管）。

> 原厂 keymap 里没有、本项目也确实做不到的键，不做也不假装做——这是 §二.1 规则 3 的落地。

## 二.5 与其他模块的关系

```
  vim 执行层 ─→ Fn 层按键不经过 vim 执行层
  Caps ──────→ Fn+Caps = VIM_TOGGLE
  RGB ───────→ Fn 层的 RGB 键（RGB_MOD 等）由键盘定义
  鼠标 ──────→ Fn 层无鼠标键
```

> **bootloader 键位强制保留，高于一切功能实现**：
>
> ```
>   是什么   键盘原厂固件自带的「刷机模式」组合键（各家键盘不同，由键盘自己定义）
>   要求     本规范**不修改、不覆盖、不拦截**这个组合
>   优先级   高于一切 vim 功能与自定义功能；它不归本规范的任何规则管
>   原因     进了刷机模式才能重新烧固件；若被 vim 拦掉，键盘就再也刷不回来
>   Fn+Esc 3s 的 EEPROM reset 是另一件事，两者不要混淆
> ```

# 三、鼠标模式

鼠标模式是**独立模式层**（`mouse_layer`），与 Insert / Normal / Visual 并列。
进入前记下当前模式，退出时切回去——这是全文唯一不按「切层就彻底切走」处理的地方
（因为别的模式切换不需要知道「从哪来」，只有鼠标模式要）。

## 三.1 进出

> **200ms 判定怎么做**：底排 Alt 位按下时先不发键，只记时间戳与「已按下」；
> 在 `matrix_scan_user`（或 `defer_exec`）里检查是否已超过 200ms：
> 超过则补发该修饰键按下（Win: RAlt / Mac: RCmd）；未超过就抬起时判定为「短按」，切换鼠标模式。
> 这是全文唯一需要周期检查的地方，原因：短按/长按必须在按住期间区分。
> （鼠标 Space 的「长按拖动」不需要周期检查：按下即按左键、松开即释放，按住期间天然是拖动。）

```
  底排 Alt 位 短按（< 200ms） ──→ 进/出鼠标模式（不输出键）
  底排 Alt 位 长按（≥ 200ms） ──→ 当修饰键（Win: RAlt / Mac: RCmd）
  退出                        ──→ layer_move(进入前记录的层)（底排 Alt 位短按或其它键的退出规则触发）
```

> 底排 Alt 位的 press 不参与「修饰键按下即退出」的规则，否则永远等不到 200ms 判定。

## 三.2 键位（`mouse_layer`）

```
  h j k l ──→ 指针 左/下/上/右（KC_MS_*）
  方向键 ← ↓ ↑ → ──→ 指针 左/下/上/右（与 h j k l 等价，不退出鼠标模式）
  Shift+J ──→ 滚轮向下（运行时读 get_mods()：按住 Shift 时 J 发滚轮下）
  Shift+K ──→ 滚轮向上（同理）
  Space ────→ 左键：短按单击、长按（≥200ms）拖动
  Enter ────→ 右键
```

> **方向键解析（必须按物理位置，不可只看 keycode）**：物理方向键在 MOUSE 层里可能落到
> `KC_TRNS`（穿透到 BASE 的 `KC_LEFT/…`），也可能被 MOUSE 层映射成 `MS_WHL*`
> （本键盘层 31 把物理 ↑/↓ 位写成滚轮旧映射）。所以 press 与 release 都要**先按物理位置**
> 查 BASE 层得到 `KC_LEFT/DOWN/UP/RGHT`，再映射为 `MS_LEFT/DOWN/UP/RGHT`，并用同一物理位置配对；
> 这一步必须排在 `is_mouse_key()` 之前，否则方向键会被当成「其它键」退出鼠标模式、或被当成滚轮。
> `h/j/k/l` 仍由 MOUSE 层映射为指针；只有 `Shift+J/K` 是滚轮（§三.3）。
> 真机（2026-12-03）：方向键按下无指针移动并退出鼠标模式——旧实现未做物理位置解析。

## 三.3 滚轮（运行时判断）

```
  按住 Shift（读 get_mods()）时：
   ├── J ──→ 滚轮向下
   └── K ──→ 滚轮向上
```

> **鼠标 Shift 态用运行时判断**：
> 在 `mouse_layer` 里收到 J/K 时，读 `get_mods() & MOD_MASK_SFT`——有 Shift 就发滚轮，没有就发指针。
> 修饰键不吞（见 §2.0.0 三个时机①），所以 get_mods() 能读到；不需要影子。
> 影子只在 vim 关闭/异常路径兜底（§4.3）。

> **同 scan 竞态（§4.3a 的具体场景）**：Shift 与 J/K 在同一个 matrix scan 内按下时
> （手速快），QMK 按行序处理，J/K 所在行先于 Shift 行，get_mods() 与修饰键影子
> 都还看不到 Shift，去抖后的 matrix 也可能尚未确认。实现必须先读**物理 raw
> matrix**（去抖前）的 Shift 位补判；顺序路径仍由 get_mods() 判定，行为不变。
> 真机（2026-12-03）：Shift+J/K 偶发不滚轮——旧实现缺 raw matrix 补判。

## 三.4 退出规则

```
  左/右 Shift ──→ 不退出（正常发给宿主，get_mods() 用来区分 J/K 与 Shift+J/K）
  Ctrl/Alt/Gui ─→ 按下即退出：松开所有鼠标键/指针/滚轮，回原模式，并重新识别该修饰键
  方向键 ← ↓ ↑ → ─→ 指针移动，不是「其它键」：按住持续移动，松开停止
  其它任意键 ───→ 立即退出：松开所有鼠标键/指针/滚轮，回原模式，并重新识别该键码
```

> 「重新识别该键码」必须在退出动作里做：否则为退出而吃掉的那个键会丢失。

# 四、技术设计

## 4.1 成对发键（无队列）

```
  一条命令 = 一串按键动作
  每个动作成对发出：press 立即 → release 紧跟
  被消费的 press 进消费栈；release 到来时在栈里找同键，找到就抵消（不发给宿主）
```

- **没有队列**：不积压、不延迟、不需要后台任务排空
- **命令只在 press 执行一次**：所有 VIM_* 模式/命令键码在按下时处理并压入消费栈；
  松开只做出栈匹配，绝不重复执行——否则 `>` 按下瞬间 TO 进 INDENT 层后，
  `>` 的松开会被新层解析成 `VIM_OP_GT`，多缩进一次
  （物理修饰键不在此列：它们不吞、按下/松开都交给 QMK，见 §2.0.0 时机①）
- **不依赖周期钩子**：所有发键都在按键事件里同步完成；唯一例外是鼠标底排 Alt 位的
  200ms 短按/长按判定（§三.1）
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
  （修饰键不吞，见 §2.0.0 时机①；消费栈管的是被吞的 vim 键与层键。）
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
- 栈项可带**释放动作**：Fn 重解析遇到的层键（MO/LT/TO）在出栈时执行对应 layer_off/恢复；
  需要 release 的自定义码在出栈时把 release 转发给 `process_record_quantum`；
  普通被吞键与基础键的释放动作为空（§2.0.0 的 Fn 伪代码）
- 松开时用**按下时缓存的层**解析（QMK 的 source-layer 机制）；
  因此不能开启 `STRICT_LAYER_RELEASE`，也不要用 `process_record_nocache`
- 深度按「同时按住的键数」定（8 足够；实战很少超过 4）
- 清单满时**不再压入**——宁可多放行一个松开，也不能把有效项挤掉
- 用栈而不是查表：栈天然对应「后按先松」的常见顺序

## 4.3 修饰影子（兜底记录）

**影子是什么**：固件自己记的一份「现在物理上还按着哪些修饰键」的副本
（**物理按压记录**，与系统 mod 状态无关）。

**为什么还需要它**：

```
  本项目**不吞修饰键**（§2.0.0 时机①），主判断一律用 get_mods()：
  d$/dG、Ctrl+F、大写 D、鼠标 Shift+J/K 都直接读 get_mods()。
  影子只在两类兜底路径使用：
    ① vim 关闭 / 异常路径：get_mods() 可能已被前一条命令清掉，用影子还原真实按压
    ② 调试与测试：断言「物理上按着什么」时读影子
  —— 不要反过来让影子当主判断，更不要假设「修饰键被吞」
```

**更新时机**：在 `process_record_user` 入口，按 `record->event.key` 判断
「这个物理位置是不是修饰键」——是就置位/清位，在 QMK 注册 mod 之前或之后都无所谓，
因为影子记的是「物理按着」，与系统 mod 状态无关。

**怎么记**：

```
  物理修饰键（左/右 Ctrl、Shift、Alt、GUI）──→ 按下置位、松开清位
  LM 层修饰（LM(层, 修饰)）───────────────→ 同样置位，因为它真的按住了修饰键
  **修饰键不吞**：按下/松开都原样发给宿主，get_mods() 与影子应当一致；
  若两者不一致，以 get_mods() 为准（影子只做兜底）
```

**用于哪些判断**：

```
  Caps 组合——用 caps_down（§1.2 / §2.0.0），不用影子
  Alt/GUI 按住时透传 BASE 值——运行时读 get_mods()
  Shift+Esc——走 QMK 原生组合键码（§1.1），不读影子、不做快照
```

## 4.3a 同 scan 修饰键可见性（raw matrix 兜底，强制）

```
  问题    QMK 一次 matrix scan 是「自顶向下、逐行」处理的；17/18/19 修饰层由
          matrix_scan_user（整次扫描之后）才刷新。修饰键的按下/松开若与目标键
          落在同一次 scan：层位与 get_mods() 可能还是旧值；影子也要等
          process_record 才更新，同样来不及；去抖后的 matrix 还可能晚一拍。
  后果    dd：松开 Shift 与第一次 d 同 scan → d 仍按 SHIFT 层解析成 D，
          进不了 D_OP，dd 偶发失效（2026-12-03 真机）。
          Shift+J/K：Shift 与 J/K 同 scan → 仍按指针移动，偶发不滚轮（同日真机）。
  规则    1) 凡是「同一次 scan 内的修饰状态会改变键码解析」的判定，必须在
             get_mods()/层位之外，额外读物理 raw matrix（去抖前）的修饰键位补判；
          2) raw matrix 只补判：顺序路径（修饰已按住/已松开，跨 scan）仍以
             get_mods() 为准，行为不变；
          3) raw matrix 读取必须封装成可替换钩子（如 vim_raw_matrix_is_on /
             vim_raw_matrix_modeled）；主机测试夹具没有矩阵几何时退回顺序语义，
             不能假装 raw 存在；
          4) 至少覆盖三类：NORMAL 的 Shift 层重解析（dd）、鼠标 Shift+J/K、
             NORMAL 的 Ctrl/Alt/GUI 同 scan 和弦（3+Ctrl/Alt+Shift+J）；
          5) raw matrix 只用于「按键事件」路径，不要在周期任务里当状态机输入。
  为什么影子不够
          影子记的是「已进入 process_record 的物理按压」，同 scan 的修饰事件
          可能还没进回调；所以影子不能替代 raw matrix（§4.3）。
```

## 4.4 无队列（两个上限，不是队列）

- 没有 emit 队列，因此**没有队列容量、没有溢出策略**
- 一条命令的键数由命令本身决定（`9dd` 约 30 键），同步发完即止
- 上限只有**两个**：
  - **REC_MAX = 64**：计数插入（`3i` 等）要记住键入的文本再重放，
    超过 64 个字符键就放弃重放（只插一次），避免占满内存
  - **256 个按键动作**：单条命令的软上限（防失控的保护值，见 §3.3.9），
    到达后同向移动不再扩展，而不是丢键错乱
- 两个上限互不替代：REC_MAX 管「录制文本的长度」，256 管「一条命令一次发多少动作」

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
  每个函数内部先 clear_mods、发完 restore，调用方不用管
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
    uint8_t normal_layer;                  /* 16 普通 */
    uint8_t normal_shift_l_layer;          /* 17 普通 + 左 Shift */
    uint8_t normal_shift_r_layer;          /* 18 普通 + 右 Shift */
    uint8_t normal_ctrl_layer;             /* 19 普通 + Ctrl（左右都算） */
    uint8_t g_normal;                      /* 20 普通 g 前缀 */
    uint8_t delete_op_layer;               /* 21 d */
    uint8_t change_op_layer;               /* 22 c */
    uint8_t yank_op_layer;                 /* 23 y */
    uint8_t indent_layer;                  /* 24 > < */
    uint8_t visual_layer;                  /* 25 字符选 */
    uint8_t visual_shift_layer;            /* 26 字符选 + Shift（左右都算） */
    uint8_t g_visual;                      /* 27 字符选 g 前缀 */
    uint8_t visual_line_layer;             /* 28 行选 */
    uint8_t visual_line_shift_layer;       /* 29 行选 + Shift（左右都算） */
    uint8_t g_vline;                       /* 30 行选 g 前缀 */
    uint8_t mouse_layer;                   /* 31 鼠标 */
} vim_cfg_t;
```

**约束**：
- 所有字段值必须两两不同（编译期 `_Static_assert` 或运行期启动检查）
- **BASE/FN 按 `default_layer` 动态取**：`cfg_base_layer()` 在
  `layer_state_cmp(default_layer_state, win_base_layer)` 为真时返回 `win_base_layer`，否则返回 `base_layer`；
  `cfg_fn_layer()` 同理（见 2.0.0 的 Fn 重解析）。**不得在 `default_layer_state_set_user`
  里把 Win 默认层映射回 Mac**——否则拨到 Win 档仍用 Mac 键位，Win/Alt 物理位置错乱
  （2026-12-03 实机返工的根因）
- 修饰层用 `layer_on/off` 手动管理（`LM()` 层号只有 4 位，装不下 17/18/19/26/29）
- 层号范围 0-31（`LAYER_STATE_32BIT`，`layer_state_t` 为 32 位）
- 鼠标 Shift 滚轮不走层：在 `mouse_layer` 内读 `get_mods()`（详见三.3）
- 运行期状态（不在配置头里）：`vim_enabled`、`caps_down`、`count`、`last_yank_kind`、
  `vim_indent_dir`、消费栈；层号与它们无关

## 4.5b 执行表（键码 → 要发的按键序列）

**两条总规则**：

```
  规则 1  **优先**拆成两个键码（如 VIM_DOLLAR / VIM_VIS_DOL）；
          但操作符（VIM_D_UPPER/C_UPPER/Y_UPPER）**允许按模式分支**——
          它们本来就同时服务字符选与行选，拆开会长出 6 个新码，得不偿失
  规则 2  可视模式的移动一律用 VIM_VIS_* 专用键码，不用静态层映射
          ——否则 glue 收不到，count 无法生效
```



**这是给实现者的核心表**：每个键码收到后，glue 要按这里的序列发键。
`N` = 计数（默认 1）；`↓/↑` 表示按下/松开；发键前一律先清物理修饰（见 §4.1；
例外：归一化方向键保留 Ctrl/Alt/GUI，见 §4.5）。
`Home,Home` 连写两次：第一次到「首个非空白」，第二次到列 0（宿主 Home 的两种语义）；
所有需要绝对行首的序列统一写两次，避免不同宿主的 Home 行为差异。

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
  VIM_DOLLAR  End ↓↑
  VIM_CARET   Home ↓↑（到行首第一个非空白）
  VIM_ESC     不发固定序列：按 §1.1 判定（press 吞、release 决定；Visual 下补发 1 个 Esc）
  VIM_PASSTHRU 不发键：切回原模式层，按物理位置重新解析该键（§2.0.1）

  大写命令
  ──────────────────────────────────────────────────────────────
  VIM_D_UPPER
    字符级 / 无计数（NORMAL 的 D、VISUAL_SHIFT 的 D）：Shift+End ↓↑, Ctrl+X ↓↑   （D = 删到行尾）
    行选（VLINE_SHIFT，选区已存在）：
        **不要先 Home**（会把多行选区塌成一行）；
        DOWN 态（dir=R）：先 Shift+→ ↓↑ 把行尾换行纳入，再 Ctrl+X ↓↑
        UP 态（dir=L）  ：直接 Ctrl+X ↓↑（假设顶部已含上一行换行，补 Shift+→ 会多选一行；见下注）
    行选带 count N：先 Shift+Down ↓↑×(N−1) 把选区扩到 N 行（保持 DOWN 态），再 Shift+→、Ctrl+X
    NORMAL 下带 count N>1（D 的多行形态）：
        Home,Home, Shift+Down ↓↑×(N−1), Shift+End ↓↑, Shift+→ ↓↑, Ctrl+X ↓↑（一次）
        —— 只有这条「NORMAL 无选区」路径需要先 Home；行选路径绝不先 Home
  VIM_C_UPPER
    字符级 / 无计数（NORMAL 的 C、VISUAL_SHIFT 的 C）：Shift+End ↓↑, Ctrl+X ↓↑ → 进 Insert
    行选（VLINE_SHIFT，选区已存在）：
        **不要先 Home**；DOWN 态先 Shift+→ ↓↑，再 Ctrl+X ↓↑；UP 态直接 Ctrl+X ↓↑；
        然后 Shift+Enter ↓↑, ← ↓↑ → 进 Insert（留空行）
    行选带 count N：先 Shift+Down ↓↑×(N−1)（不用 Home），再按上面的行选序列
    NORMAL 下带 count N>1：
        Home,Home, Shift+Down ↓↑×(N−1), Shift+End ↓↑, Shift+→ ↓↑, Ctrl+X ↓↑,
        Shift+Enter ↓↑, ← ↓↑ → 进 Insert（留空行）

    ⚠️ 上面 D/C 的「UP 态直接 Ctrl+X」是一个**未真机验证的宿主假设**：
       假定向上扩选时，宿主已把选区顶端的「上一行行尾换行」算进选区（等价于整行 linewise），
       所以不再补 Shift+→；若实测删完多留/少留一行，改成「UP 态也先 Shift+→ ↓↑ 再 Ctrl+X」，
       并把结论补进真机验收清单——单靠本表定不了，只能真机确认
  VIM_Y_UPPER 只用于 Shift+Y：Home,Home,Shift+Down×1,Ctrl+C ↓↑, Esc ↓↑, Up ↓↑（Y ≡ yy）
              带 count N 时：Shift+Down 展开为 N（一次 Ctrl+C）
              （可视模式的 y 用 VIM_VIS_Y，不共用本码）
  VIM_S_UPPER Home,Home,Shift+End,Shift+→,Ctrl+X ↓↑,Shift+Enter,← → 进 Insert（S ≡ cc）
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
  VIM_VLINE_GG Ctrl+Shift+Home ↓↑      （行选 g→g，g_vline）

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
  VIM_OP_D0   Shift+Home ↓↑, Ctrl+X ↓↑
  VIM_OP_DDOL Shift+End ↓↑, Ctrl+X ↓↑
  VIM_OP_DG   Ctrl+Shift+End ↓↑, Ctrl+X ↓↑
  VIM_OP_DG_OR_GG  物理 g 位（层里只放这一个码）：读 get_mods()
              有 Shift → 按 VIM_OP_DG 执行（dG，立即发，不等第二个 g）
              无 Shift → 第一次 g 不发键，只置 g_pending；
                         第二次 g → 按 VIM_OP_DGG 执行（dgg）；
                         Esc / 非目标键 → 清 g_pending，回 NORMAL 重新识别
  VIM_OP_DGG  Ctrl+Shift+Home ↓↑, Ctrl+X ↓↑          （**glue 内部码**：由 OR_GG 第二次 g 派生，层不直接产出）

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
  VIM_VIS_D   字符选：Ctrl+X ↓↑；行选（**DOWN 态**）：Shift+→ ↓↑, Ctrl+X ↓↑（先把换行纳入）→ 回 NORMAL
  VIM_VIS_X   字符选：Ctrl+X ↓↑；行选（**DOWN 态**）：Shift+→ ↓↑, Ctrl+X ↓↑ → 回 NORMAL
  VIM_VIS_Y   字符选：Ctrl+C ↓↑, Esc ↓↑；行选（**DOWN 态**）：Shift+→ ↓↑, Ctrl+C ↓↑, Esc ↓↑ → 回 NORMAL
  （行选的 Shift+→ **只在 DOWN 态（向下扩选）必须**：向上扩选时选区顶部已含上一行的换行，
    再发 Shift+→ 会多选一行——见 §3.3.9 与 X-0120）
  VIM_VIS_C   字符选：Ctrl+X ↓↑ → 进 Insert；行选（DOWN 态）：Shift+→ ↓↑, Ctrl+X ↓↑, Shift+Enter ↓↑, ← ↓↑ → 进 Insert（留空行）
  VIM_VIS_S   字符选：Ctrl+X ↓↑ → 进 Insert；行选（DOWN 态）：Shift+→ ↓↑, Ctrl+X ↓↑, Shift+Enter ↓↑, ← ↓↑ → 进 Insert（留空行）
  VIM_VIS_P   Ctrl+V ↓↑, Esc ↓↑ → 回 NORMAL
  VIM_VIS_DOL   字符选：Shift+End ↓↑（不含 Shift+→）；行选：不发键
  VIM_VIS_CARET 字符选：Shift+Home ↓↑；行选：不发键

  缩进
  ──────────────────────────────────────────────────────────────
  VIM_INDENT_GT  进入缩进层：vim_indent_dir = +1，TO(indent_layer)（不发键）
  VIM_INDENT_LT  进入缩进层：vim_indent_dir = −1，TO(indent_layer)（不发键）
  VIM_OP_GT      >>：Home,Home, Shift+Down ↓↑ × N, Tab ↓↑（N 行；选区存在时宿主按行缩进）
  VIM_OP_LT      <<：同上，Tab 换成 Shift+Tab ↓↑
  VIM_OP_IND_W   方向派发码：glue 按 vim_indent_dir 选 GT_W 或 LT_W 的序列（下同 B/E/J/K）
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
  （GT_*/LT_* 是 glue 内部执行码；层里只产出 IND_* 派发码，见 §4.6）

  保存与开关
  ──────────────────────────────────────────────────────────────
  VIM_TOGGLE  切 vim 开关（见 §1.2）

  计数
  ──────────────────────────────────────────────────────────────
  VIM_1..9    只记 count，不发任何键（后按覆盖）

  修饰相关
  ──────────────────────────────────────────────────────────────
  VIM_CTRL_F  del_mods(全部) → PageDown ↓↑ → restore
  VIM_CTRL_B  del_mods(全部) → PageUp ↓↑ → restore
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

  计数（NORMAL / Visual 通用）
  ─────────────────────────────────────────────────────
  VIM_1 .. VIM_9              数字计数，glue 只记 count（零帧、不切层）

  大写与符号（SHIFT 层 17/18/26/29）
  ─────────────────────────────────────────────────────
  VIM_D_UPPER / VIM_C_UPPER / VIM_Y_UPPER          D / C / Y
  VIM_W_UPPER / VIM_B_UPPER / VIM_E_UPPER          W / B / E
  VIM_J_UPPER / VIM_S_UPPER / VIM_G_UPPER          J / S / G
  VIM_P_UPPER / VIM_I_UPPER / VIM_A_UPPER / VIM_O_UPPER   P / I / A / O
  VIM_X_UPPER                        X（删前一字符）
  VIM_DOLLAR / VIM_CARET             $ / ^

  前缀子层用
  ─────────────────────────────────────────────────────
  VIM_GG                 g→g（Ctrl+Home，normal_g）
  VIM_VIS_GG             g→g（Ctrl+Shift+Home，g_visual）
  VIM_VLINE_GG           g→g（Ctrl+Shift+Home，g_vline）

  操作符层用（D / C / Y 三套同构，逐条列全）
  ─────────────────────────────────────────────────────
  VIM_OP_DD / DW / DB / DE    dd / dw / db / de
  VIM_OP_DJ / DK / DL         dj / dk / dl
  VIM_OP_D0 / DDOL            d0 / d$
  VIM_OP_DG                   dG（**glue 内部码**：OR_GG 读 get_mods 有 Shift 时派发，层里只产出 OR_GG）
  VIM_OP_CC / CW / CB / CE    cc / cw / cb / ce
  VIM_OP_CJ / CK / CL         cj / ck / cl
  VIM_OP_C0 / CDOL            c0 / c$
  VIM_OP_CG                   cG（**glue 内部码**，同 DG）
  VIM_OP_YY / YW / YB / YE    yy / yw / yb / ye
  VIM_OP_YJ / YK / YL         yj / yk / yl
  VIM_OP_Y0 / YDOL            y0 / y$
  VIM_OP_YG                   yG（**glue 内部码**，同 DG）
  VIM_OP_DG_OR_GG / CG_OR_GG / YG_OR_GG
                              操作符层物理 g 位的唯一格：读 get_mods()
                              有 Shift → DG/CG/YG；无 Shift → 等第二个 g = DGG/CGG/YGG
  VIM_OP_DGG / CGG / YGG      **glue 内部码**：由 OR_GG 第二次 g 派生，层不直接产出
  （物理 4 位同理：唯一格是 `*_DOL`，glue 读 Shift 决定 `d$`/`c$`/`y$` 还是吞掉；
    操作符后不支持计数，见 §2.10a）

  缩进层用
  ─────────────────────────────────────────────────────
  VIM_INDENT_GT / VIM_INDENT_LT
                              NORMAL_SHIFT 的 . / , 位：记 vim_indent_dir（+1 / −1）后 TO(indent_layer)
  VIM_OP_GT / VIM_OP_LT       >> / <<（当前行或 N 行）
  VIM_OP_IND_W / B / E / J / K
                              缩进层 motion 格唯一派发码；glue 按 vim_indent_dir 选 GT_* 或 LT_*
  VIM_OP_GT_W / GT_B / GT_E / GT_J / GT_K
                              glue 内部码：缩进到 motion 范围（Tab）
  VIM_OP_LT_W / LT_B / LT_E / LT_J / LT_K
                              glue 内部码：反缩进到 motion 范围（Shift+Tab）

  归一化（glue 内部用，不由层产出）
  ─────────────────────────────────────────────────────
  VIM_H / VIM_J / VIM_K / VIM_L   层映射的 KC_LEFT/DOWN/UP/RGHT 归一化而来

  模式开关与入口
  ─────────────────────────────────────────────────────
  VIM_V                  进入字符选（先发 Shift+→ 预选 1 字符）
  VIM_VLINE              进入行选（先发 Home、Shift+End 选中整行）
  VIM_TOGGLE             Fn+Caps 开关 vim（见 §1.2）
  VIM_ESC                模式层（16/20…30）的 Esc 位：按 §1.1 判定，不发固定序列
                         （修饰层 17/18/19/26/29 写 KC_TRNS 穿透，见 §2.0.0 Esc 约定）
  VIM_CTRL_F / VIM_CTRL_B   Ctrl 层的 f/b：清修饰后发 PageDown / PageUp
  VIM_PASSTHRU              操作符/前缀/缩进层非目标格的标记码：回原模式重识别

  可视模式动作（层映射到这里，由 glue 发序列并切层）
  ─────────────────────────────────────────────────────
  VIM_VIS_D / VIM_VIS_X  删选区（Ctrl+X），回 NORMAL
  VIM_VIS_Y              复制选区（Ctrl+C + Esc），回 NORMAL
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
  VIM_VIS_0              Shift+Home
  VIM_VIS_CARET          Shift+Home（行首非空白做不到，用行首近似）
  VIM_VIS_DOL            Shift+End（字符级，不含换行）
  VIM_VIS_G              Ctrl+Shift+End
  VIM_VIS_GG             Ctrl+Shift+Home
  VIM_DOWN_HOME          下一行行首（= ↓, Home）
```

> `x`/`X` 用 `VIM_X` / `VIM_X_UPPER` 交 glue（这样 `3x` 才能按次数删）；
> glue 发键前会清掉物理修饰，所以带 Shift 也不会变成前进删除。
> **分组规则**：`VIM_X` / `VIM_X_UPPER` 属于「单键/大写命令」，不是「计数」或「可视移动」；
> `VIM_1..9` 属于计数（Normal 与可视内通用）；`VIM_OP_IND_*` 是层产出码，`VIM_OP_GT_*` / `LT_*` 是 glue 内部码。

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

## 5.0 主代理禁止写文件

主代理（协调会话本身）**不得直接写任何仓库文件**，包括 README.md、src/、test/、Makefile。

所有文件修改必须交给子代理执行：

- 子代理在指定副本或仓库上改
- 主代理只读（grep/read 可以）、只协调、只验收
- 违反此条视为流程错误，改动作废并回退

原因：主代理直接改文档时容易「修一处漏一处」，且改完自己验收缺乏独立性
（已有实例：多轮评审不收敛、审核者越权改文档后自审 PASS）。

## 5.1 文档先行

改代码前先改文档（硬性顺序）。

**任何对本 README 的修改，必须先经人工确认；确认后修改完立即 `git commit`，
不得把改动留在工作区。**

## 5.2 验收基线

**只约定「跑什么、必须是什么结果」；测试框架与用例清单不写在这里。**

```
  目标              必须的结果
  ────────────────────────────────────────
  make test         全绿
  make glue-test    全绿
  功能套件          全绿
  矩阵测试          无 NEW-FAIL（不得有新增失败）
  承接报告          每个键盘必须有（§5.6），缺报告视为未适配完成
```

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
              ├── 一个子代理合并/选优（同一键盘只留一份）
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
                  ├── 要求**全绿**（0 FAIL）
                  └── 任何 FAIL → 打回第 5 步修实现

  第 8 步  三个子代理 ── 回顾性评审（确保 100% 实现，互不参考）
              ├── 对照承接报告逐项核对：承接清单是否 100% 兑现
              ├── 对照测试规则逐条核对：是否有规则未覆盖/未通过
              ├── 对照真机清单逐项核对：是否可验收
              ├── 三个子代理各自独立评审，互不参考
              ├── 结论只有两种：
              │   ├── PASS ── 100% 实现，可交付
              │   └── FAIL ── 列出未达标的项，打回第 5 步重写
              ├── 任一子代理 FAIL → 整体打回，不允许「部分通过」
              ├── 打回后重新执行：第 5 步 → 第 6 步 → 第 7 步 → 第 8 步
              └── 循环直到三个子代理全部 PASS
```

**为什么多路而非一路**：

```
  同一需求多份独立实现，能暴露「单份理解的盲区」：
  两份不一致的地方，往往就是规格没说清的地方。
```

**红灯必须真实**：第 4 步的失败必须是「功能不存在」导致的编译/断言失败，
不能靠故意写错测试来制造红灯。

## 5.5 键码预算

键码是**正确性资源**（不只是速度）：一条命令要发的键数是固定的，算错就会少发或多发。

```
  规则 1  每条命令的键数必须能算出来，写进测试断言
  规则 2  需要按 count 重复的命令，键数 = 单次键数 × count
  规则 3  键数算错的表现是「少删一行」「少移一行」，不是报错，所以只能靠断言发现
```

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

- 报告与 keymap 同目录、同一次提交，不允许先合 keymap 后补报告
- §5.2 验收基线把它列为必过项：缺报告视为**未适配完成**

## 5.7 禁止使用 /tmp

用户明确要求（2026-12-03 06:56:38）：开发过程中**不得使用 /tmp 作为工作目录**。
所有工作文件（源码副本、编译产物、日志、报告）必须放在持久位置：

```
  ~/project/myqmk/air75-vim-work/（工作区：源码副本、日志、报告）
  ~/qmk-build/（编译树）
  ~/fnos/home/project/myqmk/（NAS：交付与备份）
```

原因：/tmp 会在重启/清理后丢失，导致「固件在哪」「哪一版是最终版」再次失忆；
上一轮实现把产物放在 `/tmp/impl32-*` 已被用户明确禁止。

## 5.8 固件产物与发布记录

**产物路径**（交付以 NAS 为准，唯一权威）：

```
  ~/fnos/home/project/myqmk/air75-v2-firmware/nuphy_air75_v2_ansi_vim.bin
```

注意：`~/project/myqmk/air75-v2-firmware/` 是旧的 staging 副本（84,192 B），
**不是交付物**，别拿错。

**每次发布必须记录**：大小 + sha256 + ELF 的 text/data/bss。

```
  当前（2026-12-03 22:23 final10，已放入交付路径）
    大小      84,552 B
    sha256    d28f6414a646ea9e8245fa7a72869bbe1afea608bbab65509d794cd4f1d24eba
    ELF       text 82958 / data 1576 / bss 10976
```

## 5.9 当前状态（2026-12-03）

```
  固件版本    d28f6414（84,552 B，final10）
             P1 dd / P2 鼠标方向键 / P3 Shift+J/K 的修复代码在 qmk_firmware
             工作区（vim_keymap_common.c，未提交）
  验证状态    子代理自报「主机探针 17/17 + 全量门禁 PASS」，主代理未独立复核
             （该子代理在执行中被停止，验证脚本未归档）
  未验证      真机 0/25（U-01..U-25 全部未执行）
  待修        Caps=Ctrl（Win 档）：层 2 `[3,0]` 仍为 `KC_CAPS`，应为 `KC_LCTL`
             修复代码提交 git
             主代理独立复核 P1/P2/P3（探针 + 门禁）
             真机验证 U-01..U-25
```
