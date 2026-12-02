# qmk-vim-fn 测试规范（v3 · 32 层规格）

> **规格权威**：`README.md` @ `53b7491`（32 层方案；§2.0.0 唯一权威层表，§5.4 开发流程 0-8 步；基线 `45c8680` 为 0-7 步）。
> **测试规则来源**：`/tmp/rules-merged/adapt-test-rules.md`（三份测试规则合并稿，2358 条，评审 PASS）。
> 本文件在其基础上按 README 章节重组、合并同义重复、剔除键盘特定内容；来源映射见附录 A。
> **适用范围**：qmk-vim-fn 的**通用**测试规范，针对 README 规格，不针对任何具体键盘。
> 键盘的硬件事实、承接取舍、灯光落点、已知偏差写入各键盘的承接报告（§5.6），不写进本文件。
> **旧版**：基于 16 层旧规格的 v2（3477 条）已备份为 `TESTING-v2-old.md`，不再维护；两者冲突时以本文件 + README 为准。

---

## 目录

```
  零、总则 ────────────────── 用法 / 规格边界 / 术语 / 类型 / 记号 / 纪律
                              测试基础设施 T0 / 全局不变式 INV / 变异门禁 MUT
  一、VIM
    ├── 1.1 模式切换 ──────── ESC（六分支 + Shift+Esc + 3s 宽限）/ CAPS / 灯光
    ├── 1.2 层定义（32 层） ── 权威层表 LAY / 层互斥 MUX / NORMAL / SHIFT / CTRL
    │                          VISUAL / VLINE / 两个 SHIFT / G 前缀 / 右 Shift
    │                          操作符 D/C/Y / 缩进
    └── 1.3 执行层 ────────── 总则 / operator / 数字 / 移动 / 编辑 / 操作符+动作
                               行操作 / 缩进 / 插入 / 计数 / 前缀 / Visual 动作
                               键盘层 / 鼠标速查 / 不提供
  二、fn 层规范 ───────────── 底排约定 / 基础规则 / 硬件前提 / 键位 / 处理顺序 / 关系
  三、鼠标模式 ───────────── 进出 / 键位 / 滚轮 / 退出
  四、技术设计 ───────────── 成对发键 / 消费栈 / 影子 / 无队列 / 归一化
                               接口与配置 / 执行表 / 键码表 / 多行 Shift 选择
  五、工程规范 ───────────── 主代理 / 文档先行 / 验收基线 / 测试规则
                               §5.4 开发流程 0-8 步（测试流程）/ 键码预算 / §5.6 承接报告
  六、真机验收（通用）────── 环境 / 真机项清单 / 破坏性项
  七、覆盖与统计 ─────────── 覆盖矩阵 / 统计口径 / 已知偏差·未验证·规格空白
  附录 A 规则来源映射（三稿 2358 条 → 本文）
  附录 B 与旧版 v2 的差异（16 层 → 32 层）
  附录 C 自查清单与统计
```

---

# 零、总则

## 0.1 这份文档怎么用

```
  要测什么      → 按 README 章节查「一」～「五」的规则表；每节先给「本节覆盖 README 哪些分支」
  怎么搭测试    → §0.3～§0.7（类型 / 记号 / 帧断言 / 纪律 / T0）
  怎么判通过    → 每条规则的「期望」列；失败定位看「失败表现」列
  工程流程      → 五（验收基线、TDD、§5.4 流程 0-8 步、键码预算、承接报告）
  真机验收      → 六（通用方法，不写某键盘的具体键位）
  已知做不到的  → 七.3（已知偏差 / 未验证假设 / 规格空白）
```

**阅读顺序建议**：实现者先读 §0 与 §5.4；写测试者按章节读规则表；评审者用 §7.1 的覆盖矩阵逐分支核对。

## 0.2 规格边界（本文件只测 README 定义的行为）

```
  只测 README 写了的     每条规则的「依据」必须能指到 README 章节；README 没写的键位/时序/颜色不测
  不测编辑器差异         宿主行为用固定假设（见 §0.5）；具体编辑器差异不进入断言
  不测硬件差异           同一物理键在不同键盘的位置差异，由承接报告映射到「逻辑键位」后再测
  已知偏差单独管理       README 自认的偏差（如 d3w 不支持）按「期望的偏差行为」测，不按 Vim 原教旨判失败
```

## 0.3 术语与角色

```
  规格         README.md @ 53b7491（32 层；基线 45c8680）
  层号         0-15 原厂（12-15 为预留空层），16-31 vim；层号不写死，由 vim_cfg 字段指定
  模式层       NORMAL(16) / VISUAL(25) / VLINE(28) / MOUSE(31)，用 TO() 严格互斥
  修饰层       17/18/19/26/29，用 layer_on/off 手动管理（LM() 4 位装不下）
  临时层       20/21/22/23/24/27/30（g / d / c / y / 缩进 / 可视 g / 行选 g），单键进入、非目标键回原模式
  glue         把一条 Vim 命令翻译成一串宿主按键的执行层（本项目自造词）
  执行表       glue 里「VIM_* 键码 → 宿主按键序列」的表（README §4.5b）
  消费栈       记录「哪些键的按下被吞」，松开时成对消费（README §4.2）
  影子         固件自己记的物理修饰按压副本，仅兜底（README §4.3）
  pending      已记录但未消费的计数（count）；操作符/前缀/缩进是层，不算 pending
  零帧         一个 HID 报告都不发（空报告也不算）
  宽限期       3s 窗口：Normal 空闲 Esc 回 Insert 后开启（README §1.1）
```

## 0.4 测试类型（每条规则必须标类型）

| 代号 | 名称 | 怎么做 | 通过物 |
|---|---|---|---|
| **S** | 静态检查 | 脚本解析 `keymap.c` / `config.h` / glue 源码 / 构建产物；grep/AST 断言 | 脚本输出 PASS + 快照 |
| **B** | 编译检查 | 全量编译；负向编译在仓库副本里做 | 编译日志；负向用例必须失败且错误指向断言 |
| **H** | 主机模型（帧级） | `host_frame` 模型：注入 matrix 事件 + 虚拟时钟，断言 HID 报告序列 | 报告序列 + 虚拟时间线 |
| **D** | 真机 | 实机 + 宿主电脑，人眼/系统 UI/HID 监视器观察 | 录屏/照片/HID 日志 |
| **D†** | 破坏性真机 | 会清 EEPROM、进 bootloader、断蓝牙或需重刷；执行前确认可恢复 | 录屏 + 恢复步骤记录 |
| **P** | 流程审计 | 提交、评审、日志、签字 | 可追溯记录 |

**优先级**：P0 = 核心正确性 / 会砖 / 会丢键；P1 = 主要功能；P2 = 外观、边缘、流程审计。P0 全部通过才算可交付。

## 0.5 判定记号（H 类统一写法）

| 记号 | 含义 |
|---|---|
| `↓K` / `↑K` | 按下 / 抬起物理键 K |
| `[K]` | 一次完整按键：按下帧 + 抬起帧 |
| `[]` | **零帧**：报告数严格为 0（连空报告也没有） |
| `[Sft+K]` | 单报告和弦：同一份报告里同时有 Sft 修饰与 K |
| `[K ×N]` | 同一键完整按抬 N 次 |
| `t+3000ms` | 虚拟时钟推进 3000ms（禁止真实 sleep） |
| `L16` | 层 16（其余层号同义） |
| 吞 | 宿主收不到该键的任何事件（按下、抬起都没有） |
| 透传 | 按 BASE（或原厂 Fn 层）语义原样发给宿主 |
| 栈 | 四.2 消费栈；栈项按物理位置匹配 |

**帧断言五要素**（H 类必须全查，缺一即失败）：

```
  1  帧数 —— [] 必须真的是 0，不是「空报告」
  2  每帧的按键位图
  3  每帧的修饰位图
  4  顺序 —— 含同一帧内 mods+key 的合并（单报告和弦）
  5  无孤儿事件 —— 没有对应按下的抬起、没有对应抬起的按下
```

**失败定位**：必须记录「期望序列 vs 实际序列」的**首个分歧点**（第几帧、哪个键/修饰、虚拟时刻），不能只报「不通过」。

## 0.6 宿主的固定假设（测试环境基线）

H 类只用一套固定宿主模型，避免「编辑器差异」污染结论。以下假设同时是规则里期望序列的前提：

```
  Home 有两种语义：第一次到首个非空白、第二次到列 0 → 绝对行首一律发 Home,Home
  Shift+↓ 越过锚点后选区塌回本行（Chrome textarea 实测） → dk/>k 用 Up×N 再向下选
  向上扩选时选区顶部已含「上一行行尾换行」→ 行选 UP 态不再补 Shift+→（未真机验证，见 §7.3）
  Left 在列 0 会回绕到上一行行尾 → i/o/O 的空插入不补 Left
  Shift+Enter 是可靠换行（部分编辑器 Enter 行为不一致）
  单报告和弦可治「无线丢报告 / 多字符」
  宿主剪贴板：Ctrl+X/C/V 作用于当前选区；x/X 走 Delete/Backspace，不写剪贴板
```

> 真机项若与上述假设冲突，先记录宿主差异，再决定「改序列」还是「改假设」；不得静默放宽断言。

## 0.7 通用执行纪律

- **TDD**：每条 P0/P1 规则先有红灯（未实现时因功能缺失而失败），实现后转绿（§5.3、§5.4 第 4 步）。
- **帧感知**：键输出断言一律用 `host_frame`，不以「终端出现字符」代替。
- **虚拟时间**：200ms、3s、65.5s、3000ms 边界全部用假时钟；真机项才用秒表。
- **状态隔离**：每个 H 用例开始前重置层、修饰、count、`last_yank_kind`、`vim_indent_dir`、消费栈、RGB、影子、计时器。
- **零帧也是断言**：`[]` 用例必须显式断言报告数组为空。
- **失败可定位**：记录首个分歧点（见 §0.5）。
- **不许跳过冒充通过**：硬件不可达 / 规格待决的用例标 `BLOCKED` 或 `CONDITIONAL`，单列统计，不计 PASS。
- **可重复**：同一用例随机顺序跑 3 次，结果一致；单跑与全跑一致。

## 0.8 测试基础设施（T0）

> 这些规则先于所有功能规则执行；任何一条不成立，功能测试的结论不可信。
> 来源：三稿的 T0 / PRE / 通用纪律（A:T0-01..10、B:PRE-01..08、C 测试总则），合并去重。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| T0-01 | TDD 红灯真实 | P/S | 在未实现分支跑该功能测试；再在实现后跑 | 未实现时因功能缺失失败（断言不符/缺符号），实现后通过 | 未实现也通过（空转）；或故意写错期望制造红灯 |
| T0-02 | 帧感知 | S | 审查测试代码：键输出断言是否读 HID 报告模型 | 每条输出断言都能指出帧号/键/修饰 | 用终端文本/截图当断言依据 |
| T0-03 | 变异门禁 | P | 对每条 P0 规则至少 1 次变异（改键码/删 count 展开/翻转条件/去掉清修饰），跑测试 | 变异体必须被杀死 | 变异后仍全绿 = 断言空转 |
| T0-04 | 时间虚拟化 | S | 搜索测试代码的 `sleep`/真实延时 | 200ms/3s/65.5s 用例只用假时钟 | 真实 sleep 导致慢测或抖动 |
| T0-05 | 执行层禁用阻塞等待 | S | `grep -n "wait_ms"` 与 `grep -n "delay("` 于 glue 源码 | 发键路径 0 处；仅键盘层保命流程（bootloader）例外 | 发键路径出现 `wait_ms` |
| T0-06 | 用例可重复/无顺序依赖 | H | 随机顺序跑同一套用例 3 次 | 结果一致；单跑与全跑一致 | 依赖上一条用例的层/计数/栈残留 |
| T0-07 | 证据留存 | P | 每轮保存：构建哈希、完整报告序列、变异结果、真机录屏/照片 | 可追溯到规则号 | 只有「跑过了」的口头结论 |
| T0-08 | 覆盖门禁 | S | 用 §7.1 覆盖矩阵核对：README 每个分支至少 1 条规则 | 覆盖率 100%，无空节 | 任一章/分支无规则即整体不通过 |
| T0-09 | 构建可复现 | B | `make clean` 后重编两次，记录编译器版本与产物哈希 | 同环境两次哈希一致 | 增量构建掩盖错误、哈希不可复现 |
| T0-10 | 不测规格外行为 | S | 审查每条规则的「依据」 | 每条都能指到 README 章节/行 | 规则要求 README 没写的键位/时序/颜色 |
| T0-11 | 状态复位 | H | 每个用例前后读层/栈/count/灯/影子 | 用例 start 全零、end 无残留；断言前后快照 | 上一用例的 count/层残留进入下一用例 |
| T0-12 | 双构建（固件 + 测试） | B | 分别编译固件目标与测试目标，记录两者产物 | 两条构建均成功；负向用例只在不影响固件的副本 | 只编译测试目标、漏编固件 |
| T0-13 | 测试代码与实现分离 | S | 检查测试是否 import 实现内部变量（非 API） | 只通过 `vim_emit` / 层状态 / 报告序列断言 | 断言依赖内部变量名，重构即失败 |
| T0-14 | 失败信息可读 | S | 人为制造一次失败 | 输出含规则号、期望、实际、首分歧帧 | 只打印 assert 或崩溃栈 |
| T0-15 | 边界值成对 | H | 每个阈值（200/3000/64/256）测等值点两侧 | 等值点归属按 README 判；两侧行为不同 | 只测单侧、或等值点判反 |
| T0-16 | 计时器 32 位 | S | `grep "timer_read"` / `grep "timer_elapsed"`（无 32 后缀）于窗口/RGB 计时 | 只用 `timer_read32/timer_elapsed32` | 16 位 timer 导致 65.5s 回绕后窗口复活 |
| T0-17 | 灯/窗口状态可观测 | S | 提供灯色查询与窗口开启查询的测试钩子 | 测试可断言状态色与窗口而不依赖肉眼 | 只能看灯、无法自动断言 |
| T0-18 | 真机可恢复 | D | 每个 D† 用例前记录恢复步骤（短接复位 / 刷回原固件 / 重配蓝牙） | 失败也能恢复，不砖 | 没有恢复步骤就执行破坏性项 |
| T0-19 | 规则与用例分离 | P | 每条规则对应至少 1 个用例 ID，用例可含多条断言 | 规则→用例可双向索引 | 规则没有用例、或用例不对应规则 |
| T0-20 | 评审独立性 | P | 第 1 步/第 7 步的子代理互不参考（§5.4） | 评审者不参与被评审产出的编写 | 自己写自己审、互看后趋同 |

## 0.9 全局不变式（INV）

> 每个 H 用例运行期间顺带断言；任一违反即该用例失败，并在证据里记录违反的规则号。

| 规则号 | 测试点（不变式） | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| INV-01 | 不产生孤儿 release | H | 全程记录按下/抬起配对 | 该不变式恒成立（违反即失败） | 宿主收到只有抬起的键 |
| INV-02 | 被吞的按下必被成对吞松开 | H | 栈进出平衡；用例结束栈为空 | 该不变式恒成立（违反即失败） | 卡键、栈泄漏 |
| INV-03 | 模式层严格互斥 | H | 任意时刻 16/25/28/31 至多一层 | 该不变式恒成立（违反即失败） | 两层同时生效 |
| INV-04 | 修饰层不越模式叠加 | H | 17/18/19/26/29 只在对应模式叠加 | 该不变式恒成立（违反即失败） | 修饰层叠在错误模式上 |
| INV-05 | count 后按覆盖、不累积、不乘积 | H | 连按 3、5 → count=5；按 j 移 5 行 | 该不变式恒成立（违反即失败） | 8 行 / 15 行 |
| INV-06 | 透传键不清 count | H | 按 3 → Tab → 按 j | 该不变式恒成立（违反即失败） | j 只 1 行（count 被清） |
| INV-07 | 方向键不是透传键 | H | 按 3 → → | 该不变式恒成立（违反即失败） | 只右移 1 列（未消费 count） |
| INV-08 | 发键前清物理修饰（方向键例外） | H | 按住 Ctrl 时 dd，报告不含 Ctrl | 该不变式恒成立（违反即失败） | 宿主收到 Ctrl+X / Ctrl+Shift+X |
| INV-09 | 发完恢复用户仍按着的修饰 | H | 按住 Shift 时发 dd 后 Shift 仍生效 | 该不变式恒成立（违反即失败） | 后续大写丢失 |
| INV-10 | 层归还明确（每条命令都有归层） | H | 命令执行后层 ∈ 期望集合 | 该不变式恒成立（违反即失败） | 停在临时层/操作符层 |
| INV-11 | 临时层非目标键必须回原模式重识别 | H | 进 g 层按 j | 该不变式恒成立（违反即失败） | j 被吞、停在 g 层 |
| INV-12 | 零帧 = 报告数 0 | H | 断言数组长度 | 该不变式恒成立（违反即失败） | 有空报告仍算通过 |
| INV-13 | 计时不存在 16 位回绕 | H | 65.5s 持续输入后看窗口 | 该不变式恒成立（违反即失败） | 假橙、假窗口 |
| INV-14 | RGB 颜色唯一 | H | 8 色值两两不同（两种紫必须不同） | 该不变式恒成立（违反即失败） | 字符选/行选同色 |
| INV-15 | 状态切换立即刷新颜色 | H | 切层后下一帧灯色已变 | 该不变式恒成立（违反即失败） | 灯滞后一层 |
| INV-16 | vim 关闭时不拦截任何键 | H | 关 vim 后输入字母/Esc | 该不变式恒成立（违反即失败） | 字母被吞、Esc 切模式 |
| INV-17 | Fn 按住时 vim 不做 TO | H | Fn+任意 vim 键 | 该不变式恒成立（违反即失败） | vim 层被清、Fn 组合失效 |
| INV-18 | 执行表与键码表双向一致 | H | §7.1 脚本核对 | 该不变式恒成立（违反即失败） | 层产出表外码 / 表内码无执行 |

## 0.10 变异门禁（MUT）

> 关键断言的防空转检查。变异体必须被「指定用例」杀死；杀不死的变异说明该规则没被真正测到。

| 规则号 | 测试点（变异点） | 类型 | 变异方法 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| MUT-01 | Esc 200ms 边界 | P | 把 `<` 改成 `<=` | 变异体被 ESC-02/03 边界用例 杀死 | 变异后测试仍全绿（断言空转） |
| MUT-02 | Esc 3s 窗口 | P | 3000 改 2999/3001 | 变异体被 ESC-06 边界用例 杀死 | 变异后测试仍全绿（断言空转） |
| MUT-03 | 宽限只由 Normal 空闲开启 | P | 删掉唯一开窗调用，改成任意进 Insert 都开 | 变异体被 ESC-04/05 杀死 | 变异后测试仍全绿（断言空转） |
| MUT-04 | 层互斥 | P | 把某模式 `TO()` 改成 `layer_on` | 变异体被 INV-03 对应用例 杀死 | 变异后测试仍全绿（断言空转） |
| MUT-05 | 临时层回退 | P | 删掉「非目标键回原模式」分支 | 变异体被 GPR-05、DOP-16 杀死 | 变异后测试仍全绿（断言空转） |
| MUT-06 | count 后按覆盖 | P | 改成累加 | 变异体被 CNT-02 杀死 | 变异后测试仍全绿（断言空转） |
| MUT-07 | count 展开次数 | P | `N` 改成 `N+1` | 变异体被 NUM-01、LIN-02 杀死 | 变异后测试仍全绿（断言空转） |
| MUT-08 | 方向键清修饰 | P | 方向键也 `del_mods` 全部 | 变异体被 NM-04（Ctrl+← 变 ←） 杀死 | 变异后测试仍全绿（断言空转） |
| MUT-09 | 消费栈匹配 | P | 改成按键码匹配而非物理位置 | 变异体被 CS-05（切层后松键） 杀死 | 变异后测试仍全绿（断言空转） |
| MUT-10 | 发键清修饰 | P | 删掉 `del_mods` | 变异体被 INV-08、EM-05 杀死 | 变异后测试仍全绿（断言空转） |
| MUT-11 | 单报告和弦 | P | 拆成两份报告 | 变异体被 EM-08 杀死 | 变异后测试仍全绿（断言空转） |
| MUT-12 | RGB 色值 | P | 改任一色值/把两种紫合并 | 变异体被 RGB-01/02 杀死 | 变异后测试仍全绿（断言空转） |
| MUT-13 | 行选 DOWN 补 Shift+→ | P | 删掉该动作 | 变异体被 VSL-08 杀死 | 变异后测试仍全绿（断言空转） |
| MUT-14 | 行选 UP 不补 | P | 给 UP 态加上 Shift+→ | 变异体被 VSL-09 杀死 | 变异后测试仍全绿（断言空转） |
| MUT-15 | dk 的 Up×N | P | 改成直接 Shift+↑ | 变异体被 DOP-09 杀死 | 变异后测试仍全绿（断言空转） |
| MUT-16 | 多行 Shift 选择顺序 | P | 把 Shift+End 放到 Shift+Down 前 | 变异体被 ML-02 杀死 | 变异后测试仍全绿（断言空转） |
| MUT-17 | 64 字符上限 | P | 改成 32 或 65 | 变异体被 INS-15/16 杀死 | 变异后测试仍全绿（断言空转） |
| MUT-18 | 256 动作上限 | P | 改成 128 或删除 | 变异体被 VSL-18 杀死 | 变异后测试仍全绿（断言空转） |
| MUT-19 | 右 Shift+数字 | P | 只允许 Shift 层生效 | 变异体被 RSH-04（任何模式） 杀死 | 变异后测试仍全绿（断言空转） |
| MUT-20 | 修饰键不吞 | P | 吞掉 Shift 按下 | 变异体被 EM-09（get_mods 全失效） 杀死 | 变异后测试仍全绿（断言空转） |
| MUT-21 | Fn 重解析的 KC_TRNS 回落 BASE | P | 改成回落 vim 层 | 变异体被 LAY-20（Fn 期间不触发 TO） 杀死 | 变异后测试仍全绿（断言空转） |
| MUT-22 | 修饰层松开只关自己 | P | 改成清所有层 | 变异体被 INV-04、LAY-13 杀死 | 变异后测试仍全绿（断言空转） |
| MUT-23 | vim 关闭不拦截 | P | 删掉 `vim_enabled` 判断 | 变异体被 INV-16 杀死 | 变异后测试仍全绿（断言空转） |
| MUT-24 | 归层 c→Insert | P | 改成回 NORMAL | 变异体被 COP-06 杀死 | 变异后测试仍全绿（断言空转） |

---

# 一、VIM

## 1.1 模式切换

> 覆盖 README §1.1（ESC 六分支 + Shift+Esc + 宽限）、§1.2（CAPS）、§1.3（灯光）。
> 三个子节共用「模式层由 TO() 互斥」「修饰键不吞」两条底层前提（见一.2）。

### 1.1.1 ESC

**依据**：README §1.1（判定表四基本 + 两特殊）、§2.0.0「Esc 位统一约定」、§3.4.2（Shift+Esc 仅 Insert）。
**实现前提**：press 吞并记时间戳/当时状态；release 判定；press/release 成对吞；全程在事件内完成，不依赖周期钩子。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| ESC-01 | 分支 1：Insert（宽限外）任意时长 → Normal | H | 宽限外 `↓Esc`，50ms 后 `↑Esc`；长按 800ms 再测一次 | 两次都 `[]`；层=L16（NORMAL）；灯蓝；count=0 | 宿主收到 Esc/空报告；仍 Insert；灯绿 |
| ESC-02 | 分支 2：宽限内 <200ms → 真 Esc、留 Insert、重置窗口 | H | 先 Normal 空闲 Esc 开窗；100ms 后按 Esc 60ms | `[Esc]` 恰好 1 次；仍 Insert；灯橙；窗口从本次 release 重新计 3000ms | 切回 Normal；发 0/2 次 Esc；窗口未重置 |
| ESC-03 | 分支 3：宽限内 =200ms / >200ms → Normal、零帧、清窗 | H | 开窗后分别按住 199ms、200ms、201ms 松开 | 199ms：真 Esc 留 Insert；200/201ms：`[]`、NORMAL、清窗、灯蓝 | 边界判反；200ms 仍发 Esc；窗口残留 |
| ESC-04 | 分支 4：Normal 空闲 Esc → 真 Esc、进 Insert、开 3s 窗 | H | L16 空闲按 Esc 30ms | `[Esc]`；进 Insert；灯先橙后 3s 变绿；窗口开启 | 不发 Esc；留在 Normal；橙不亮 |
| ESC-05 | 分支 5：Visual Esc → 退选区回 Normal、补发恰好 1 个 Esc | H | `v` 进 VISUAL（已预选 1 字符）后按 Esc | 恰好 1 个完整 Esc；L16；灯蓝；无多余方向键/Shift | 0 或 2 次 Esc；仍 L25；多发 Shift/方向 |
| ESC-06 | 分支 5b：VISUAL_LINE Esc → 同上 | H | `V` 进 L28 后按 Esc | 恰好 1 个 Esc；L16；整行选区消失 | 同 ESC-05；或整行被删/改 |
| ESC-07 | 分支 6：操作符层 Esc → 退未完成命令回原模式、Esc 原样发 1 次、不进 Insert | H | 分别 `d→Esc`、`c→Esc`、`y→Esc`、`Shift+.→Esc` | 各 1 个 Esc；回 NORMAL（16），不进 Insert；无删除/修改/缩进 | Esc 被吞（0 次）；进 Insert；执行了命令 |
| ESC-08 | 前缀层 Esc：normal_g / visual_g / vline_g | H | `g→Esc`（Normal）；VISUAL `g→Esc`；VLINE `g→Esc` | normal_g：回 16 + 1 Esc、不进 Insert；可视两个：先回可视层再退选区 + 恰好 1 Esc → 16 | 进 Insert；0/2 次 Esc；停在前缀层 |
| ESC-09 | press 吞、release 判：press 阶段零帧 | H | 只 `↓Esc`，停 1s 不抬；再抬 | press 后 `[]`、模式不变；release 后按表判定 | press 就发键/切模式 |
| ESC-10 | 判定只用 press→release 时长与 press 时状态 | H | 按下时 Insert；抬起前注入别的路径切到 NORMAL；再抬 Esc | 用 press 时快照判（结果只由 press 状态与时长决定） | 用抬起时层/修饰判，结果漂移 |
| ESC-11 | press/release 成对吞、无孤儿 release | H | 各分支下抬 Esc；HID 监视器查无 `Esc↑` | 该发时才有完整 Esc↓+Esc↑；否则两者都无 | 宿主收到孤立 Esc↑（卡键） |
| ESC-12 | 不依赖周期钩子 | S/H | 只注入 press/release，不调用 `matrix_scan`，读输出 | 判定在 release 内完成；推进假时钟不产生帧 | 必须等下一次 scan 才动作 |
| ESC-13 | 长按期间按其它键不取消判定 | H | 宽限外 `↓Esc`@t0、按 `j`@t0+50ms、`↑Esc`@t0+250ms | j 正常输入 1 次；Esc 仍按 ≥200ms 判 → `[]`、NORMAL | 按 j 后判定被取消/重置；x 被吞 |
| ESC-14 | press 与 release 之间 vim 被关闭 → 丢弃判定、release 仍吞 | H | `↓Esc`（Insert）→ Fn+Caps 关 vim → `↑Esc` | `[]`；vim 关闭（红）；不发 Esc；栈清空 | release 泄漏 Esc；仍切模式 |
| ESC-15 | 按住 Fn 时 Esc 归键盘：短按无功能 | H/D | 按住 Fn（L1）再点 Esc（<3s） | `[]`；不进 Esc 判定；模式不变；松开 Fn 后原模式不变 | 触发 Insert↔Normal；Fn 组合失效 |
| ESC-16 | 按住 Fn 时 Esc 长按 3s = EEPROM reset（另一件事） | D† | 按住 Fn+Esc 3s，记录恢复步骤 | 触发 EEPROM reset（原厂表现）；不是 bootloader、不是 §1.1 分支 | 无复位；或误进 bootloader |
| ESC-17 | 修饰层 Esc 位是 `KC_TRNS`（穿透到模式层 VIM_ESC） | S/H | S：查 17/18/19/26/29 的 Esc 格；H：Shift+Esc、Ctrl+Esc 各一次 | 均到达 VIM_ESC 按 §1.1 判；无 Esc 被吞 | 修饰层 Esc 是 KC_NO（无声消失）或写了别的码 |
| ESC-18 | 宽限只由「Normal 空闲 Esc 回 Insert」开启 | S/H | S：查开窗调用点唯一；H：其余进 Insert 路径逐条测 | 只有该路径置窗口；其余路径窗口恒关、无橙 | 任意进 Insert 都开窗（橙到处亮） |
| ESC-19 | 其余进 Insert 路径无宽限（参数化） | H | 开机首次 Insert、`i/a/I/A/o/O`、`cc/S`、`c/s`、Visual c/s 各进 Insert 后立即按 Esc 50ms | 每一路都：不发 Esc、回 NORMAL、无橙 | 任一入口亮橙或发 Esc |
| ESC-20 | 宽限 3s 边界 + 窗口内重置 | H | 开窗后 2999ms、3001ms 各按 50ms；另开窗后 2s 按一次、再 2.5s 按一次 | 2999ms：真 Esc 留 Insert；3001ms：零帧回 Normal；重置后 2.5s 仍真 Esc | 边界判反；重置失效；第二次被吞 |
| ESC-21 | 窗口在模式切换时清除 | H | 开窗 → `v` 进 Visual → Esc 回 Normal → 按 Esc 50ms | 窗口已清：Insert 的 Esc → 零帧回 Normal | 旧窗口残留，Insert 里按 Esc 发真 Esc |
| ESC-22 | 开机默认开启 vim、进 Insert；关闭后不再进 Insert | H/D | 冷启动看灯/按键；Fn+Caps 关 vim 后冷启动 | 首次开机（开启）：Insert、绿；关闭后冷启动：红、字母正常打字、无 vim 拦截 | 开机即关闭；或关闭后仍拦截 |
| ESC-23 | Shift+Esc 仅 Insert：左 → `~`，右 → `` ` ``（右 Shift 剥离） | H/D | Insert 下左/右 Shift+Esc 各一次；逐帧看 mods | 左：`[Sft+~]`；右：只含 `` ` ``（无 Shift）；均留 Insert | 收到 Esc；右 Shift 发成 `~`/带 Shift；切模式 |
| ESC-24 | Shift+Esc 用按下时快照 | H | `↓LShift`→`↓Esc`→`↑LShift`→`↑Esc` | 仍发 `~`；不因先松 Shift 变普通 Esc | 先松 Shift 后判成普通 Esc |
| ESC-25 | Shift+Esc 只用 QMK 原生组合键码、不做快照层 | S | 查 Esc 位映射 = `S(KC_GRV)`；查无「缓存 get_mods 快照」的人为判定 | 左 Shift 由 QMK 合成 `~`；右 Shift 按 MOD_RSFT 原生区分 | 自己维护快照判定、或右 Shift 未剥离 |
| ESC-26 | 宽限窗口内 Shift+Esc 仍输出 `~`/`` ` ``，不切模式、不重置窗口 | H | 开窗 → 100ms 时左/右 Shift+Esc | 输出对应字符；仍 Insert；窗口时间不变 | 被当普通 Esc 判定（发 Esc/切模式） |
| ESC-27 | 操作符/前缀层里的 Esc 不进入 Normal 空闲判定 | H | `d→Esc`；`g→Esc` | 发 1 次 Esc、回 16、**不进 Insert**、不再走 Normal 空闲 Esc 判定 | 进 Insert；或发 2 次 Esc |
| ESC-28 | Esc 后 count 清零（所有路径） | H | 按 3 → Esc（Normal/宽限内/Visual/操作符各一遍） | 之后按 j 只移 1 行 | count 残留导致后续多倍移动/删除 |

**失败样例（必须能定位）**：期望 `[]` 实际收到 1 帧空报告 → 记 ESC-01 失败（零帧定义）；期望 `[Esc]` 实际 `[Esc,Esc]` → 记 ESC-05（多发）。

### 1.1.2 CAPS

**依据**：README §1.2、§2.0.0（19 层开关条件）、§2.3（NORMAL_CTRL）。
**要点**：Caps 单击 = 左 Ctrl（按住期间发 LCtrl）；只有 NORMAL 才叠 19 层；19 层开关唯一由 `update_ctrl_layer()` 刷新；Fn+Caps = VIM_TOGGLE（按住 Fn 时只翻转开关，松开 Fn 后 layer_move(BASE)）。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| CAP-01 | Caps 单击 = 左 Ctrl（按下发 LCtrl、松开释放） | H | Insert 下 `↓Caps`、100ms、`↑Caps` | 按下帧含 LCtrl、松开帧释放；不输出 CapsLock；不切模式 | 输出大写锁定；Ctrl 卡住/不发 |
| CAP-02 | Caps+字母 = Ctrl+字母（Insert） | H | Caps 按住 + `c` | 宿主收到 Ctrl+C（单报告和弦或等价） | 收到普通 c；或 Caps 被当 CapsLock |
| CAP-03 | Caps+C（NORMAL）走 NORMAL_CTRL 语义，不当作 `c→C_OP` | H | NORMAL 下 Caps+C | 宿主收到 Ctrl+C；层不进 22（C_OP）；不出现修改命令 | 进 C_OP；或收到普通 c |
| CAP-04 | Caps+f / Caps+b（NORMAL）= PgDn / PgUp（清 Ctrl 后发） | H | NORMAL 下 Caps+f、Caps+b | 宿主收到 PageDown / PageUp（无 Ctrl 修饰）；层回 16 | 收到 Ctrl+PgDn（切浏览器标签） |
| CAP-05 | Caps 只在 NORMAL 叠 19 层 | H | Insert / VISUAL / VLINE 下按 Caps 分别看层位 | 只有 NORMAL 叠 19；其余模式只发左 Ctrl、不叠 19 | 任意模式都叠 19 |
| CAP-06 | Visual/VLINE 下 Caps+C = 修改选区（模式层优先） | H | VISUAL 下 Caps+C | 执行 VIM_VIS_C（Ctrl+X 进 Insert），不是 Ctrl+C | 走 19 层发 Ctrl+C |
| CAP-07 | 19 层开关条件 =（caps_down 或左右物理 Ctrl）且当前 NORMAL | S/H | S：查 `update_ctrl_layer()` 条件；H：逐一改变量组合看层 19 | 条件完全一致；左右 Ctrl 都算 | 漏 Caps 或漏物理 Ctrl；左右只认一边 |
| CAP-08 | Caps 与物理 Ctrl 同按、后松者不误关 19 | H | `↓Caps`→`↓LCtrl`→`↑Caps`（Ctrl 仍按）；再反向 | 19 层保持到最后一个释放；宿主 Ctrl 不中断 | 后松的把 19 关了，Ctrl 语义丢失 |
| CAP-09 | Caps 位按物理位置识别（不按解析键码） | S/H | 换映射/改键后仍按 Caps 物理位触发 | `caps_down` 由 `record->event.key` 判定 | 改键后 Caps 失效 |
| CAP-10 | Fn+Caps = VIM_TOGGLE：开启从 Insert 起、关闭回普通键盘 | H | vim 关闭时 Fn+Caps；vim 开启时 Fn+Caps | 开：Insert、绿；关：BASE、红、字母正常 | 开在 Normal；关后仍拦截 |
| CAP-11 | 按住 Fn 期间只翻转 `vim_enabled`，不立即 layer_move | S/H | Fn 按住 + Caps，观察按住 Fn 期间的层；松开 Fn 再看 | Fn 期间层不变；松 Fn 后统一 `layer_move(BASE)` | Fn 期间就切层（Fn 组合失效） |
| CAP-12 | Fn+Caps 不产生左 Ctrl；每次按下只翻转一次（长按不连发） | H | Fn+Caps 按住 1s 再松；长按期间看帧 | 无 LCtrl；只翻转一次；松开 Fn 后层正确 | 发 Ctrl；长按连续翻转/连发 |
| CAP-13 | vim 关闭时 Caps 恢复原厂 CapsLock | H/D | 关 vim 后按 Caps + 字母 | CapsLock 行为（`a` 输出大写） | 仍发左 Ctrl（vim 关闭仍接管） |
| CAP-14 | 从 Visual/VLINE/鼠标关闭 vim：状态清理并回 BASE | H | 分别在各模式 Fn+Caps 关闭 | 层=BASE、红、count/pending/选区状态清、修饰层全关 | 停在旧层；灯仍紫/青；栈残留 |

### 1.1.3 灯光（RGB 状态指示）

**依据**：README §1.3（8 色）、§3.4.3（色值/接口/32 位计时）、§5.6（落点由承接报告写，不在本文件写死）。
**测试口径**：灯色用测试钩子读 `vim_rgb_state_color()` / `vim_insert_flash_color()`（README 8 色是**推荐规范**；落点/亮度属承接报告，不得用「灯没亮」判失败，除非该键盘承接报告声明了落点）。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| RGB-01 | 8 色值逐项精确 | S | 读状态色接口，逐状态断言 RGB | 绿 #00FF00 / 橙 #FF8000 / 蓝 #0000FF / 黄 #FFFF00 / 紫 #800080 / 洋红 #FF0080 / 青 #00FFFF / 红 #FF0000 | 任一色值偏差；两种紫合并 |
| RGB-02 | 状态映射：Insert 绿、Normal 蓝、Visual 紫、VLINE 洋红、鼠标青、vim 关闭红 | S/H | 逐模式切层读色 | 与 §1.3 表一一对应 | 模式与颜色错位 |
| RGB-03 | pending 黄 = Normal 且 count 已记录 | H | Normal 按 3（不按命令）读色；按 j 执行后读色 | 按下 3 后黄；命令执行后回蓝 | 按数字不黄；执行后仍黄 |
| RGB-04 | pending 黄不覆盖 Visual/VLINE | H | VISUAL 按 3 读色；VLINE 按 3 读色 | 仍紫/洋红，不黄 | 变黄 |
| RGB-05 | 橙只由「Normal 空闲 Esc 回 Insert」开启，3s 后自动回绿 | H | Normal 空闲 Esc → 读色；推进 3001ms → 读色 | 先橙；3s 后绿（无需按键） | 任意进 Insert 都橙；3s 不消失 |
| RGB-06 | 其余进 Insert 路径不亮橙（参数化） | H | `i/a/I/A/o/O`、`cc/S`、`c/s` 各进 Insert 读色 | 均绿，无橙 | 任一入口橙 |
| RGB-07 | 窗口内持续打字也保持橙，满 3s 才退 | H | 开窗后每 500ms 按一个字母（Insert），共 3s | 3s 内橙；满 3s 后绿 | 打字提前清橙；或永不退 |
| RGB-08 | 模式切换立即清橙 | H | 开窗 → 切 Visual → 读色 | 立即紫；不再橙 | 橙残留 |
| RGB-09 | 未列表层沿用所属模式色 | H | 依次停在 17/18/19/20/21/22/23/24/26/27/29/30 读色 | 普通修饰/操作符/前缀沿用 Normal 蓝（Visual 家族沿用紫/洋红）；鼠标青 | 出现未定义颜色/黑灯 |
| RGB-10 | 32 位计时：65.5s 回绕不产生假橙 | H | 持续输入跨 65536ms 后读窗口/色 | 无假橙；窗口不复活 | 65.5s 后出现橙/窗口重新开启 |
| RGB-11 | 覆盖色接口用 0 表示不覆盖 | S | 读 `vim_insert_flash_color()` 返回值约定 | 非覆盖态返回 0；橙只在窗口内非 0 | 非覆盖态返回非 0 色值 |
| RGB-12 | vim 关闭红且不再随层变化 | H | 关 vim 后依次按 vim 键/切模式 | 一直红 | 仍随模式变色 |

## 1.2 层定义（32 层）

> 覆盖 README §2.0.0（唯一权威层表）、§2.0.1（层互斥与切层丢弃）、§2.1～§2.10d（各层内容）。
> **通用性约束**：本文件按 README 的 16 个 vim 层（16-31）测试；原厂层数只断言「vim 不占 0-15」，
> 不要求原厂支持满 16 层（实现可只有 12 层，12-15 是否存在都不判失败）。

### 1.2.0 唯一权威层表与公共约定（LAY）

**依据**：README §2.0.0（层表、层号不写死、Esc 位约定、三条铁律、Fn 重解析、修饰层、Shift 归属）。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| LAY-01 | 共 32 层、开 `LAYER_STATE_32BIT`、vim 占 16-31 且全部占满 | S/B | 查 `config.h` / 构建产物；统计 vim 层定义 | `LAYER_STATE_32BIT` 生效；16-31 共 16 层全部有定义；0-15 无 vim 层 | 16-31 缺层；未开 32 位层状态；vim 层落在 0-15 |
| LAY-02 | 层号不写死：所有层判定走 `vim_cfg` 字段 | S | grep 源码中裸层号 `16..31`（除配置默认值与测试） | 业务代码用 `vim_cfg.xxx_layer`；无裸层号分支 | 代码写死 `layer_move(16)` 等 |
| LAY-03 | `vim_cfg` 18 字段齐全且默认值与层表一致 | S/B | 读配置头，逐字段对照 §2.0.0 表；编译期/启动检查 | base=0、fn=1、normal=16、normal_shift_l=17、normal_shift_r=18、normal_ctrl=19、g_normal=20、d=21、c=22、y=23、indent=24、visual=25、visual_shift=26、g_visual=27、vline=28、vline_shift=29、g_vline=30、mouse=31 | 字段缺/重复/错位 |
| LAY-04 | 所有字段值两两不同 | B/S | 负向编译：把两个字段改成相同值 | 编译失败（`_Static_assert`）或启动检查报错；负向用例只改副本 | 重复层号悄悄生效、层行为错乱 |
| LAY-05 | 每层 84 键完整（键位表与键盘布局同宽） | S | 解析 keymap，统计每层键数 | 16-31 每层键数 = 键盘布局键数（如 84），无截断 | 层数组短、越界读 |
| LAY-06 | 层号与名称/触发/内容对照 | S | 逐层核对 §2.0.0 表：16 NORMAL / 17-18 NORMAL_SHIFT_L/R / 19 NORMAL_CTRL / 20 g_normal / 21 D_OP / 22 C_OP / 23 Y_OP / 24 INDENT / 25 VISUAL / 26 VISUAL_SHIFT / 27 g_visual / 28 VLINE / 29 VLINE_SHIFT / 30 g_vline / 31 MOUSE | 层号、触发方式、内容一一对应 | 层号错位（如 25/28 互换） |
| LAY-07 | 原厂层键（TO/LT/MO/TT/OSL）全部指向 0-15 | S | 解析 0-15 层所有层键目标 | 目标 ∈ 0-15；不指向 16-31 | 原厂层键指向 vim 层（互相抢层） |
| LAY-08 | 16 以下不得出现 VIM_*、不得被 vim 的层键引用 | S | 扫 0-15 层键码；扫 vim 层键目标 | 0-15 无 `VIM_*`；vim 的 TO/LT/MO 不指向 0-15 | 原厂层混入 vim 码；vim 抢原厂层 |
| LAY-09 | 模式层用 `TO()`、严格互斥 | S/H | S：查 16/25/28/31 的进入方式；H：任意时刻读层位 | 任意时刻 16/25/28/31 至多一层 | 两层同时生效、嵌套 |
| LAY-10 | 修饰层用 `layer_on/off` 手动管理，禁止 `LM()` | S | grep `LM(` 用于 17/18/19/26/29；查层进入/退出实现 | 修饰层无 `LM()`；由 `process_record_user` 检测修饰键按下/松开 | 对修饰层用 `LM()`（层号 4 位装不下） |
| LAY-11 | Caps 位 = 左 Ctrl + `caps_down` 物理状态；只有 NORMAL 叠 19 | S/H | 查 Caps 位键码与 `caps_down` 更新点；H 逐模式看层 19 | Caps 位映射 KC_LCTL；`caps_down` 按物理位置；19 只在 NORMAL | Caps 位映射成 CapsLock；任意模式叠 19 |
| LAY-12 | 19 层开关唯一由 `update_ctrl_layer()` 刷新 | S | grep `layer_on(.*normal_ctrl` 与 `layer_off(.*normal_ctrl` | 只有 `update_ctrl_layer()` 内开关 19；条件 =（caps_down 或左右物理 Ctrl）且 NORMAL | 各处直接 layer_on/off（Caps 与 Ctrl 竞态互关） |
| LAY-13 | 修饰键松开只关自己那层 | S/H | 双 Shift 同按后先松一个；看层位 | 只关对应层，另一个修饰层保持；不碰模式层 | 把刚切进去的模式层误关 |
| LAY-14 | Esc 位约定：10 个模式层写 `VIM_ESC` | S | 扫 16/20/21/22/23/24/25/27/28/30 的 Esc 格 | 全部 = `VIM_ESC` | 某模式层 Esc 写 KC_NO/其它码 |
| LAY-15 | Esc 位约定：5 个修饰层写 `KC_TRNS` | S | 扫 17/18/19/26/29 的 Esc 格 | 全部 = `KC_TRNS`（穿透到模式层 VIM_ESC） | 写 KC_NO（Esc 无声消失）或写 VIM_ESC 以外的码 |
| LAY-16 | 16-31 任何层 Esc 位都不得是 `KC_NO` | S | 遍历 16-31 的 Esc 格 | 无 KC_NO | Esc 在某个模式/修饰层被无声吞掉 |
| LAY-17 | 31 MOUSE 不套用 Esc 约定 | S/H | 查 31 层 Esc 格；鼠标内按 Esc | 走第三章退出规则（先退鼠标、再重识别 Esc），不是 VIM_ESC 三分支 | 鼠标内 Esc 直接按 §1.1 判定 |
| LAY-18 | 铁律 1：Fn 物理位在 16-31 全部 `KC_TRNS` | S | 按键盘 Fn 物理位置逐层扫 16-31 | 全部 KC_TRNS（穿透 BASE 的 MO(fn)） | 某层 Fn 位 KC_NO → Fn 组合在该模式全失效 |
| LAY-19 | 铁律 3：要透传写 `KC_TRNS`，明确要吞才 `KC_NO` | S | 按白名单核对 16-31 的字母/符号格 | 透传：F 区/媒体键/原厂层键；吞：白名单外字母与符号；例外格按 LAY-20 | 该透传的被吞、该吞的漏出字符 |
| LAY-20 | 例外格是真实映射：1-9、4/6 的 $^、SHIFT 白名单、§3.4.2 绑定 | S | 按 §2.1/§2.2 清单核对 | 例外格既不是 TRNS 也不是 NO，而是 VIM_*/BASE 绑定码 | 例外格被当吞/透传处理 |
| LAY-21 | Fn 重解析：只在按下事件、按物理位置查 Fn 层 | S | 读 `process_record_user` Fn 段 | 只在 `record->event.pressed`、`layer_state_is(fn_layer)` 时按 `record->event.key` 查 Fn 层 | 按下/松开都重解析（tap 两次）；按解析后键码查 |
| LAY-22 | Fn 重解析：`KC_TRNS` 回落 BASE、不经过 vim 层 | S/H | Fn+任意 vim 键；查层位 | 回落 BASE；不触发任何 TO/layer_move；vim 状态不变 | 经 vim 层触发 TO → Fn 层被清、组合失效 |
| LAY-23 | Fn 重解析：`KC_NO` 吞掉且压栈，不泄漏到 BASE | S/H | Fn 层设空位后按键 | 吞掉；松开成对吞；BASE 同位置键不触发 | 空位漏出 BASE 字符/动作 |
| LAY-24 | Fn 重解析：BASE 是修饰键/TRNS 时 `return true` 原生处理 | S | Fn+Shift/Ctrl 等 | 原生处理；不 tap（否则按住变点一下） | tap_code16 把按住 Shift 变成点按 |
| LAY-25 | Fn 重解析：`VIM_TOGGLE` 显式分支 | S/H | Fn+Caps | 走显式分支；只翻转开关；松开 Fn 后 layer_move(BASE) | 被 tap_code16 吞掉（自定义码不执行） |
| LAY-26 | Fn 重解析：层键按下/松开配对释放 | S/H | 原厂 Fn 层若有 MO/LT/TO：按下再松开 | 栈项带 CONSUMED_LAYER；松开执行 layer_off/恢复 | 只吞按下、松开泄漏 |
| LAY-27 | Fn 重解析：基础/消费者键用 `tap_code16` 一次完整按抬 | H | Fn+1（F1）、Fn+←（音量） | 宿主收到一次完整按抬；保留用户按着的修饰 | 只按不抬/只抬不按；修饰丢失 |
| LAY-28 | Fn 重解析：自定义/量子码转发 press+release、防递归 | S/H | Fn 层的 RGB_MOD/BLE/2.4G/BOOT 类码按下+松开 | `fn_redispatch` 防递归；按下转发、松开转发 release；不双击 | 递归回本段（双击）；松开不响应 |
| LAY-29 | Fn 重解析的松开统一出栈，不依赖 Fn 是否还按着 | H | Fn+键后先松 Fn 再松该键；反向 | 两种顺序都成对吞；无「无按下的松开」 | 先松 Fn 时出现孤儿 release |
| LAY-30 | Fn+1 / Fn+← / Fn+Caps 在任何 vim 模式都可用 | H/D | 分别在 Insert/Normal/Visual/VLINE/鼠标下按 Fn 组合 | 均生效；不因 vim 层数字位挡住 Fn 层 | 只在 Insert 可用 |
| LAY-31 | Fn 期间 vim 不做任何 TO/layer_move；不管理修饰层 | S/H | Fn 按住时按 vim 键/按 Shift；看层位 | vim 层不变；17/18/19/26/29 不被 layer_on | Fn 期间切模式；Fn 组合多层特判 |
| LAY-32 | 修饰键三个时机：①不吞、照常发宿主 | S/H | 单按 Shift/Ctrl 看报告；按住 Shift 时 dd | 修饰键发宿主；`get_mods()` 能读到 | 吞掉修饰键 → get_mods 永远 0，d$/dG/大写 D/滚轮全失效 |
| LAY-33 | 时机②：`TO()` 清层位后修饰层不自动恢复 | S/H | NORMAL 按住 Shift 按 d 进 D_OP；看 17 层 | 17 层已清；操作符层用 `get_mods()` 重判 Shift | 操作符层里 Shift 状态丢失（d$ 变数字/吞） |
| LAY-34 | Shift 归属：左 Shift→17、右 Shift→18；VISUAL→26、VLINE→29 | S | 查修饰层进入条件 | 完全一致；左右都算 | 左右 Shift 行为不同/只认一边 |
| LAY-35 | 需 Shift 的字符只在 `*_SHIFT` 层映射；非 SHIFT 层同位置映射小写命令 | S | 对照 §2.1/§2.2 白名单 | `^ $ > < J S V G` 只在 17/18/26/29；16/25/28 同位置是小写命令或吞 | 把 L16（NORMAL）同一位置写成 KC_NO，j/s/v/g 一起废掉 |
| LAY-36 | 计数 1-9 与 $^ 不得同层同格共用 | S | 核对 16（数字位）vs 17/18（4/6→$^） | 非 SHIFT 层 4/6 位=计数；SHIFT 层 4/6 位=$^；同层一格只有一个码 | 一格两码（QMK 只认一个） |
| LAY-37 | `z` 在 NORMAL 吞掉；无 Z/ZZ 命令、无 Z 层 | S/H | NORMAL 按 z；查层表 | 吞掉、零帧、留在 16；无 Z 层 | 漏出 z/ZZ；多出 Z 层 |
| LAY-38 | 操作符层不设 SHIFT 层：物理 4 位/g 位用 `get_mods()` 区分 | S | 查 21/22/23 无 SHIFT 子层；4 位=`*_DOL`、g 位=`*_OR_GG` | 每格唯一码；Shift 由 glue 运行时读 | 操作符层拆出 SHIFT 层/一格两码 |

### 1.2.1 层互斥与切层丢弃（MUX）

**依据**：README §2.0.1。**通用规则**：`TO(layer)` 清所有层位；模式层不嵌套；鼠标是唯一记住来源的模式；count 在进操作符/缩进层时保留、其余切模式清零；非目标键必须回原模式重识别。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| MUX-01 | `TO()` 清所有层位、只设目标层（天然互斥） | S/H | 从任意模式切到另一模式；读层位 | 旧层全关、只目标层开 | 旧层残留（嵌套） |
| MUX-02 | 模式层不嵌套、无「回退老层」概念（鼠标例外） | H | NORMAL→VISUAL→NORMAL 往复；读层 | 每次只一层；不累积 | 回退到中间层 |
| MUX-03 | 鼠标模式记住进入前模式、退出显式 `layer_move` 切回 | H | 从 Insert/Normal/Visual/VLINE 进鼠标再退出 | 回原模式（不是靠 TO 副作用） | 退出回 BASE/不回去 |
| MUX-04 | 修饰层不受 TO 互斥影响，但 TO 会清掉它们 | H | NORMAL 按住 Shift 按 d | 17 层清、21 层开；释放 Shift 不打扰 21 | 修饰层压住操作符层 |
| MUX-05 | pending 只指 glue 的 count；操作符/缩进/前缀是层 | S | 读状态结构 | pending 只有 count 一个来源；层状态不叫 pending | 把操作符层当 pending（黄灯、多键状态） |
| MUX-06 | 黄灯条件 = Normal 且 count 已记录 | H | 见 RGB-03 | 仅在 L16 且 count>0 | 其它模式/无 count 亮黄 |
| MUX-07 | count 清零时机：命令执行完 / Esc / 切模式 / vim 关闭 | H | 各路径后按 j 验证 | 每次只剩 1 行/1 次 | count 残留 |
| MUX-08 | count 例外：进 D_OP/C_OP/Y_OP/INDENT 不清 | H | 3→d→w、3→>→> | 3dw/3>> 按 3 执行 | 进操作符层清 count（3dd 变 1dd） |
| MUX-09 | Fn 期间 vim 不做 TO；Fn 优先级高于 vim、不叠加 | H | Fn 按住 + vim 键 | vim 层不变、Fn 层生效；松开 Fn 恢复 | 两层叠加/Fn 被清 |
| MUX-10 | 切模式丢弃 count（Normal↔Visual↔VLINE↔鼠标） | H | 按 3 后切模式再按 j | 只移 1 行 | 残留 3 行 |
| MUX-11 | 切模式丢弃操作符/前缀层 | H | `d`→切模式→`w`；`g`→切模式→`j` | 只执行 `w`/`j`；不变成 dw/ggj | 命令残留、后续键被吃 |
| MUX-12 | 非目标键重新识别四步 | S/H | 进 g/操作符/缩进层按非目标键 j | ①取物理位置 ②切回原模式 ③用原模式重新解析 ④再走处理；j 按原模式语义执行 | 简单吞掉（后续输入被吃）或留在临时层 |
| MUX-13 | 非目标格写 `VIM_PASSTHRU`，不写 `KC_NO` | S | 查 20/21/22/23/24/27/30 的非目标格 | 全部 `VIM_PASSTHRU`（或真实映射） | 写 KC_NO → 拿不回原键，无法重识别 |
| MUX-14 | 数字例外：模式层 `VIM_1..9` 记 count；操作符层数字吞掉 | H | NORMAL 按 3；`d` 后按 3 | NORMAL：count=3；操作符层：吞掉（不支持 d3w） | 操作符后数字被记 count/漏出 |
| MUX-15 | 可视选区状态：anchor/cursor/dir/off 语义与初始化 | S/H | `v` 进入后读状态；移动后看 dir/off | 进入 anchor=cursor=光标、dir=R；VLINE 有 off；v 预选 1 字符 | 状态字段缺失/无方向 |
| MUX-16 | 可视动作：先按 anchor↔cursor 补齐选区、再执行、再退出 | H | Visual 移动后 d/y/c/p | 动作前选区已补齐（全覆盖）；动作后按表退出 | 只选到活动端/漏选 |
| MUX-17 | `G/gg` 扩选后 off 失效、不许反向 | H | Visual 中 `G` 后再按 k | 不产生反向错误选区（README 允许已知偏差）；不丢键错乱 | 选区塌陷到单行/切整行 |
| MUX-18 | count 跨操作符层的保留只对 d/c/y/indent | H | 3→d/y/c/> 各按目标 | 3dd/3yy/3cc/3>> 都按 3 | 任一丢失 |

### 1.2.2 普通（NORMAL）

**依据**：README §2.1。**本层只放不需要 Shift 的键**；`^ $ > < J S V G` 全在 SHIFT 层（见 NSH）。
**层内容**：切层 `v`（预选 1 字符 → VISUAL）、`g`（→ g_normal）；`d/c/y`→操作符层；单键 `i/a/o/p/u/s/x/w/b/e`；
移动 `h/j/k/l`→方向、`0`→VIM_0；计数 `1-9`→VIM_1..9；白名单外字母/符号吞；Esc→VIM_ESC；Fn 位 TRNS；修饰键分派。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| NRM-01 | 触发 `TO(16)`（进入 Normal） | H | 从 Insert 按 Esc / 从 Visual 退选区后读层 | 层=L16 | 停在 BASE 或旧层 |
| NRM-02 | `v` → 先 `Shift+→` 预选 1 字符、再切 VISUAL(25) | H | NORMAL 按 v；看帧与层 | 发 `Shift+→` 一次（选中 1 字符）；层=25；灯紫 | 只切层不预选；发多次方向；层错 |
| NRM-03 | `g` → `TO(20)`，本身零帧 | H | NORMAL 按 g；看帧与层 | `[]`；层=20；count 不变 | 发键；停 L16 |
| NRM-04 | `h/j/k/l` → `←/↓/↑/→`（层映射、可按住连发） | S/H | 查 L16 四位键码；按住 h 500ms | 键码 = 方向键；按住连发（宿主原生重复）；无 count 时只发 1 帧按住 | 映射成 VIM_H 等私有码（宿主收不到）；按住不动 |
| NRM-05 | `0` → `VIM_0` → `Home,Home`（列 0） | H | NORMAL 按 0；逐帧看 | `[Home, Home]`；不产生计数 | 只发一次 Home；被当数字 0 记 count |
| NRM-06 | 单键命令 `i/a/o/p/u/s` 的键码与序列 | S/H | 逐键按；对照 §4.5b | i=不发键进 Insert；a=→后进 Insert；o=End,Shift+Enter；p=按 last_yank_kind；u=Ctrl+Z×N；s=Shift+→×N,Ctrl+X 进 Insert | 直接发原字母；序列错/少键 |
| NRM-07 | `x` 用 `VIM_X`、不得直接映射 `KC_DEL`；`3x` 按 count 重复 Delete | S/H | 查 L16 的 x 位；按 3x | 键码 = VIM_X；宿主收到 Delete 恰好 3 次 | 映射成 KC_DEL（3x 变 1 次）；X 出现在 NORMAL |
| NRM-08 | `w/b/e` → `VIM_W/B/E`：单键发 Ctrl+箭头、有 count 按 count 重复 | S/H | 查键码；按 w、3w | 键码 = VIM_W/B/E；宿主收到 Ctrl+→/← 相应次数 | 映射成原生码；count 不生效 |
| NRM-09 | `d/c/y` → `TO(21/22/23)`，本身零帧 | H | NORMAL 分别按 d/c/y | 进入对应层、零帧、count 保留 | 发键；层错；count 被清 |
| NRM-10 | 计数 `1-9` → `VIM_1..VIM_9`：只记 count、零帧、不切层 | H | 按 3；看帧/层/count | `[]`；层仍 16；count=3；黄灯 | 漏出字符；切层；count 不记 |
| NRM-11 | 白名单外字母吞掉（q/r/t/z 等），零帧留在 16 | H | 逐个按白名单外字母 | `[]`；层不变；后续键正常 | 漏出字符；或吞完后续键被吃 |
| NRM-12 | 白名单外符号吞掉；但 `.`/`,` 位不产出 `>`/`<` | H | 逐个按符号；按 Shift+. / Shift+, | 无 Shift 的 . / , 吞掉；Shift 时走 17/18 | 漏出符号；或在 L16 产出缩进 |
| NRM-13 | §3.4.2 Normal 绑定：Backspace→←、Space→→、`-`→Up+Home、Shift+=→Down+Home、`/`→Ctrl+F | S/H | 逐键按 | 与绑定表一致；按键顺序正确 | 漏键/发错方向/漏 Home |
| NRM-14 | Enter / Tab 透传真实按键 | H | NORMAL 按 Enter/Tab | 宿主收到 Enter/Tab（无修饰、无额外键） | 被吞/被替换 |
| NRM-15 | Esc 位 = `VIM_ESC`（走 §1.1） | S/H | 查键码；按 Esc | 键码 VIM_ESC；零帧回 Normal（§1.1） | KC_NO/原生 Esc 直发 |
| NRM-16 | F 区 / 媒体键透传 | H | NORMAL 按 F5、音量键 | 原样发给宿主 | 被吞 |
| NRM-17 | Fn 位 `KC_TRNS`（穿透 BASE 的 MO(fn)） | S/H | 查 L16 的 Fn 位；按 Fn+1 | TRNS；Fn 组合可用 | KC_NO → Fn 组合全失效 |
| NRM-18 | 左 Shift→17、右 Shift→18；Ctrl→19（左右都算） | S/H | 按住左/右 Shift、左/右 Ctrl 看层 | 17/18/19 分别生效；左右都算 | 只认一边；层错 |
| NRM-19 | Alt/GUI 按住：普通键按 BASE 值发出 | H | 按住 Alt 按 c、按住 GUI 按 c | 宿主收到 Alt+c / GUI+c（BASE 值） | 收到 Vim 命令/被吞 |
| NRM-20 | `h/j/k/l` 修饰例外按「有无物理方向键」分支 | S/H | 按承接报告声明的键盘属性选分支：无方向键：Ctrl/Alt/GUI+h/j/k/l 仍作方向键且保留修饰；有方向键：透传 BASE 值 | 两个分支都与 README §2.1/§2.3 一致；承接报告写明走哪支 | 有方向键键盘仍把 h 当方向（或反之）；修饰丢失 |
| NRM-21 | 「吞掉」与「回原模式重识别」语义区分 | H | 按 q（吞）→ 再按 j；进 g 层按 j（重识别） | q 后 j 正常移动；g 层 j 按 NORMAL 移动 | g 层 j 被吞；q 吃掉后续键 |
| NRM-22 | L16 的 84 格分类与 §2.1 树一致 | S | 导出层矩阵对照 | 每格属于：切层/单键/前缀与计数/其他按键/修饰之一 | 出现未分类格/漏格 |

### 1.2.3 普通的 SHIFT（NORMAL_SHIFT_L / _R）

**依据**：README §2.2（按物理位置列，不按字符列）。
**触发**：左 Shift → `layer_on(17)`、右 Shift → `layer_on(18)`；松开各自 `layer_off`；两层内容完全相同。
**Esc 位**：`KC_TRNS`（穿透 NORMAL 的 VIM_ESC，走 Normal 空闲判定）。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| NSH-01 | 触发与松开：左→17、右→18，松开各自回 16 | H | 分别按左/右 Shift 看层；松开 | 17/18 生效；松开回 16；两层内容相同 | 左右行为不同；松开层残留 |
| NSH-02 | 按物理位置列：`Shift+4`=位置 4、`Shift+6`=位置 6、`Shift+.`=位置 . | S | 导出 17/18 层矩阵，按物理位置核对 | 4→VIM_DOLLAR、6→VIM_CARET、.→VIM_INDENT_GT、,→VIM_INDENT_LT | 按字符列（Shift+4 找不到） |
| NSH-03 | `v`（Shift+v）→ VIM_VLINE：先 Home、Shift+End 选整行，再切 28 | H | 按 Shift+v；看帧/层 | `[Home][Shift+End]`（选中整行）；层=28；灯洋红 | 进 VISUAL；不选整行；层错 |
| NSH-04 | `.` → VIM_INDENT_GT：记 `vim_indent_dir=+1` 后 TO(24)，零帧 | H | 按 Shift+.；看层/变量/帧 | `[]`；层=24；dir=+1 | 发缩进键；dir 未记 |
| NSH-05 | `,` → VIM_INDENT_LT：dir=-1 后 TO(24) | H | 按 Shift+, | `[]`；层=24；dir=-1 | dir 反/未记 |
| NSH-06 | `x` → VIM_X_UPPER → 清 Shift 后 Backspace；不得映射 KC_BSPC | S/H | 查键码；按 Shift+x | 键码 VIM_X_UPPER；宿主收到 Backspace（无 Shift）；删前一字符 | 发 Shift+Backspace（前进删除） |
| NSH-07 | 大写命令白名单：D/C/Y/S/W/B/E/J/G/P/I/A/O 逐键 | S/H | 逐键按 Shift+字母；对照 §4.5b 序列 | 每个键码正确、序列按执行表；发键前清物理 Shift | D 发成 Ctrl+Shift+X；某字母漏接 |
| NSH-08 | 4→$、6→^、=→下一行行首 | H | 逐个按 | $：End；^：Home；=：Down+Home（VIM_DOWN_HOME） | 发成数字/其他符号 |
| NSH-09 | 其余数字/符号 → KC_NO（吞掉，防漏出 !@#） | H | 逐个按 Shift+数字/符号 | 全部 `[]`、留在 17/18 | 漏出 !@#$%^ 等字符 |
| NSH-10 | 白名单外字母吞掉（含 z→Z）；H/K/L 不提供；J/S 提供 | H | 逐个按 Shift+字母 | 白名单外零帧；H/K/L 零帧；J/S 有功能 | H/K/L 误发；z 漏出 |
| NSH-11 | 发键前清物理 Shift（D 不得变 Ctrl+Shift+X） | H | 按住 Shift 按 D，看报告 mods | 报告无物理 Shift（发键时已清） | 宿主收到 Ctrl+Shift+X/大写 X |
| NSH-12 | Esc 位 KC_TRNS → 穿透 VIM_ESC，走 Normal 空闲判定 | S/H | 查 Esc 格；Shift+Esc 在 Normal | 真 Esc + 进 Insert + 开橙（不是 `~`） | 发 `~`/零帧/停在 16 |
| NSH-13 | 17/18 层 84 格矩阵与 §2.2 白名单一致 | S | 导出矩阵对照 | 每格符合白名单/吞/TRNS 分类 | 出现未列出的映射 |

### 1.2.4 普通的 CTRL（NORMAL_CTRL）

**依据**：README §2.3。**触发**：19 层由 `update_ctrl_layer()` 统一开关（`caps_down || 左右物理 Ctrl` 且 NORMAL）。
**内容**：`f→VIM_CTRL_F`（清 Ctrl 发 PgDn）、`b→VIM_CTRL_B`（清 Ctrl 发 PgUp）；`h/j/k/l` 按键盘有无方向键分支；其余字母/符号显式写 BASE 值（不能 KC_TRNS）；Esc=TRNS。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| NCT-01 | 触发：19 层由 `update_ctrl_layer()` 开关；左右 Ctrl 与 Caps 都算、且当前 NORMAL | S/H | 分别按左/右 Ctrl、Caps；在 Insert/Visual 重复 | 仅 NORMAL 且（Caps 或左右 Ctrl）时开；其余不开 | 任意模式开；只认一边 |
| NCT-02 | `f` → VIM_CTRL_F → 清全部 mods → PageDown → 恢复 | H | NORMAL 按 Ctrl+f | 宿主收到 PageDown（无 Ctrl）；层回 16；Ctrl 释放后无残留 | 收到 Ctrl+PageDown（浏览器切标签） |
| NCT-03 | `b` → VIM_CTRL_B → PageUp | H | Ctrl+b | 收到 PageUp（无 Ctrl） | 收到 Ctrl+PageUp |
| NCT-04 | 不能直接映射 KC_PGDN（Ctrl 还按着会变 Ctrl+PgDn） | S | 查 19 层 f/b 键码 | `VIM_CTRL_F/B`，不是 `KC_PGDN/PGUP` | 直接映射原生码 |
| NCT-05 | `h/j/k/l` 按方向键规则（有方向键键盘透传 BASE；无方向键仍作方向） | H | 按 Ctrl+h/j/k/l，按承接报告分支 | 与 NRM-20 分支一致；保留 Ctrl（Ctrl+←） | Ctrl 丢失/方向丢失 |
| NCT-06 | 其余字母/符号显式 BASE 值，不能 KC_TRNS | S/H | 查 19 层矩阵；按 Ctrl+c / Ctrl+v 等 | 键码 = BASE 值（显式）；宿主收到 Ctrl+对应键 | 用 TRNS（L16 的 KC_NO 挡住，键丢失） |
| NCT-07 | Esc 位 KC_TRNS → 穿透 NORMAL 的 VIM_ESC | S/H | 查 Esc 格；Ctrl+Esc | 走 §1.1 判定 | 被吞/直发 |
| NCT-08 | 松开 Ctrl 回 16；19 层是修饰层不改模式 | H | 松开 Ctrl 看层 | 回 16；仍算 NORMAL | 层 19 残留 |
| NCT-09 | Caps 与物理 Ctrl 同按，19 层不互关 | H | 见 CAP-08 | 保持 | 后松的关掉 |
| NCT-10 | 19 层 84 格矩阵 = f/b 特殊 + h/j/k/l 方向 + Esc TRNS + 其余 == BASE | S | 导出矩阵对照 | 完全一致 | 任一格偏差 |

### 1.2.5 可视模式（VISUAL）

**依据**：README §2.4。**进入**：`v`（先 Shift+→ 预选 1 字符）；**内容**：移动 `h/j/k/l/w/b/e/0`→`VIM_VIS_*`；动作 `d/x/y/c/s/p`→`VIM_VIS_*`；`g`→TO(27)；计数 1-9；非法键吞；Shift→26；Esc→退选区回 16 + 1 Esc。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| VIS-01 | 进入 `v`：先 `Shift+→` 预选 1 字符、再切 25；记 `lo=0,hi=1,dir=R` | H/S | NORMAL 按 v；看帧/层/选区状态 | 发 Shift+→ 一次；层=25；选区 1 字符；dir=R | 不预选；方向错；层错 |
| VIS-02 | `h/j/k/l` → VIM_VIS_H/J/K/L（Shift+方向，按 count 重复） | S/H | 查键码；按 3l | 键码专码；宿主收到 3 次 Shift+→ | 映射普通方向（无 Shift）；count 不生效 |
| VIS-03 | `w/e` → VIS_W/E（Ctrl+Shift+→）；`b` → VIS_B（Ctrl+Shift+←） | H | 逐键按 | 与执行表一致；扩选 | 发成 Ctrl+→（无 Shift，选区丢） |
| VIS-04 | `0` → VIS_0（Shift+Home） | H | 按 0 | 扩选到行首 | 发 Home（无 Shift） |
| VIS-05 | `1-9` → 只记 count；不产生多键 pending | H | 按 3 读状态 | count=3；pending 恒 false；不亮黄（Visual） | 黄灯；多键 pending |
| VIS-06 | `d/x` → Ctrl+X → 回 NORMAL；删当前选区 | H | 进入 Visual 后按 d/x | 宿主恰一个 Ctrl+X；层=16；灯蓝 | 删整行/不删/不回 16 |
| VIS-07 | `y` → Ctrl+C + Esc → 回 NORMAL；复制选区 | H | 按 y | Ctrl+C、Esc 各一次；层=16 | 少 Esc（残留选区）；不回 16 |
| VIS-08 | `c/s` → Ctrl+X → 进 INSERT | H | 按 c/s | Ctrl+X；层=BASE；灯绿 | 留 NORMAL/Visual |
| VIS-09 | `p` → Ctrl+V + Esc → 回 NORMAL | H | 按 p | Ctrl+V、Esc；层=16；寄存器类型按 p 规则 | 多/少键；不回 16 |
| VIS-10 | `g` → TO(27) | H | Visual 按 g | 层=27；零帧 | 停 25/发键 |
| VIS-11 | 非法键（i/a/`<`/`>` 等）吞掉、留 25、不产生 pending | H | 逐个按非法键 | `[]`；层=25；不插入、不退出 | 进 Insert/退出可视 |
| VIS-12 | `V` 在 25 不可达；`^ $ G` 在 26 | S/H | 25 层按 Shift+v；按 Shift+4/6/g | 25 层不处理 V；Shift 进 26 后处理 | 25 层直接进 VLINE |
| VIS-13 | Shift → 26；松开回 25 | H | Visual 中按/松 Shift | 26/25 切换 | 层残留/不进 26 |
| VIS-14 | 动作后去向：d/x/y/p→16；c/s→0 | H | 逐个动作后读层 | 与表一致 | 归层错 |
| VIS-15 | Esc → 退选区回 16 + 1 Esc | H | 见 ESC-05 | 与 ESC-05 一致 | 0/2 Esc |
| VIS-16 | 数字不算非法键；Esc 退出丢弃未消费 count | H | 按 3 后 Esc；再进 Visual 按 j | Esc 后再按 j 只 1 行；count 清 | count 残留 |
| VIS-17 | 25 层 84 格矩阵与 §2.4 树一致 | S | 导出对照 | 完全一致 | 有漏格/多键 |

### 1.2.6 可视行模式（VISUAL_LINE）

**依据**：README §2.5。**进入**：`V`（17/18 层，先 Home、Shift+End 选中整行，再切 28）。
**关键差异**：h/l/0 不发键；j/k→Shift+↓/↑；w/e→Shift+↓；b→Shift+↑；0/^/$ 行范围不变。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| VLN-01 | 进入 `V`：先 Home、Shift+End 选中整行，再切 28；初始 dir=R | H | SHIFT 层按 v；看帧/层 | Home、Shift+End 各一次；层=28；灯洋红 | 不选整行；层=25 |
| VLN-02 | `v` 切回 VISUAL(25) | H | VLINE 按 v | 层=25；不额外发键 | 停 28 |
| VLN-03 | Esc → 退选区回 16 + 1 Esc | H | 见 ESC-06 | 与 ESC-06 一致 | 0/2 Esc |
| VLN-04 | `h/l/0` 不发键（行范围不变，吞） | H | 逐个按 | `[]`；层=28；行选区不变 | 发方向/Home（选区被改） |
| VLN-05 | `j/k` → VIS_J/K（Shift+↓/↑，按 count 重复） | H | 按 j、3j | Shift+↓ 相应次数 | 普通 ↓（不扩选） |
| VLN-06 | `w/e` → VIS_J；`b` → VIS_K | H | 按 w/e/b | 同 VLN-05 的整行扩展 | 按词移动（破坏行选） |
| VLN-07 | `1-9` → count（只记） | H | 按 3 读状态 | count=3；无键输出 | 漏出数字 |
| VLN-08 | `d/x` → 删整行回 NORMAL（DOWN 态先 Shift+→） | H | 进 VLINE 按 d/x | 恰一个 Ctrl+X；层=16；整行删除 | 留空行/删半行/不回 16 |
| VLN-09 | `y` → 复制整行 + Esc 回 NORMAL（行级寄存器） | H | 按 y | Ctrl+C、Esc；层=16；p 得整行 | 复制少换行；残留选区 |
| VLN-10 | `c/s` → 删整行、留空行、进 INSERT | H | 按 c/s | Ctrl+X、Shift+Enter、←；层=0 | 不留空行/不回 Insert |
| VLN-11 | `p` → 粘贴覆盖 + Esc 回 NORMAL | H | 按 p | Ctrl+V + Esc；层=16 | 多/少键 |
| VLN-12 | `g` → TO(30) | H | 按 g | 层=30 | 停 28 |
| VLN-13 | 非法键吞掉、留 28 | H | 逐个按 | `[]`；层=28 | 退出/插入 |
| VLN-14 | Shift → 29；松开回 28 | H | 按/松 Shift | 29/28 | 层残留 |
| VLN-15 | 关键差异表逐行（VISUAL vs VLINE 7 行） | S/H | 按 §2.5 表逐行测两模式 | 每行输出符合差异表 | 两模式混淆 |
| VLN-16 | 行选动作方向：DOWN 态先 Shift+→ 纳入换行；UP 态不补 | H | 向下/向上扩选后 d/y/c | DOWN：Shift+→、Ctrl+X；UP：直接 Ctrl+X；不多选一行 | DOWN 少删一行/首行留空；UP 多删一行 |
| VLN-17 | `V y` 为 linewise（含 `\n`）；`V d` 真删整行；`V c` ≡ `V s` | H | 逐动作后粘贴/看内容 | 整行寄存器；整行删除；c/s 同序列 | 寄存器少换行；留空行 |
| VLN-18 | 动作计数 `3d`：按 N−1 扩到 3 行 | H | VLINE 按 3、d | 选区先扩 2 行再删（共 3 行） | 只删 1 行/多删 |
| VLN-19 | 28 层 84 格矩阵与 §2.5 树一致 | S | 导出对照 | 完全一致 | 漏格 |

### 1.2.7 可视 SHIFT（VISUAL_SHIFT）

**依据**：README §2.6。**触发**：VISUAL + Shift（左右都算）→ 26。
**内容**：`v`→切 VLINE；`d/c/y/g`→对应码；4→VIS_DOL；6→VIS_CARET；其余吞；Esc=TRNS。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| VSH-01 | 触发 26：VISUAL 下按 Shift（左右都算）、松开回 25 | H | 分别按左/右 Shift | 26 生效；松开回 25 | 只认一边；层残留 |
| VSH-02 | `v` → TO(28)（V 切行选，进入即整行） | H | 26 层按 v | 层=28；Home、Shift+End 一次 | 停 26/不选整行 |
| VSH-03 | `d` → VIM_D_UPPER 字符选分支：Shift+End、Ctrl+X | H | Visual 选区后 Shift+d | 序列按执行表；层=16 | 先 Home 塌选区；删错 |
| VSH-04 | `c` → VIM_C_UPPER 字符选分支 + 进 Insert | H | Shift+c | Ctrl+X 后进 BASE | 回 NORMAL；多删 |
| VSH-05 | `y` → VIM_VIS_Y（Ctrl+C + Esc，回 NORMAL），不用 Y_UPPER | H | Shift+y | 与 VIS-07 同；层=16 | 用错码（Y 行为） |
| VSH-06 | `g` → VIM_VIS_G（Ctrl+Shift+End 扩到文档末） | H | Shift+g | 扩选到末尾；层=26 | 发 Ctrl+End（不扩选） |
| VSH-07 | `4` → VIS_DOL（Shift+End，不含 Shift+→） | H | Shift+4 | 扩到行尾不含换行 | 含换行（多选一行） |
| VSH-08 | `6` → VIS_CARET（Shift+Home） | H | Shift+6 | 扩到行首 | 未扩选 |
| VSH-09 | 其余数字/符号 → KC_NO；白名单外字母吞掉（白名单=d/c/y/g/v+4/6） | H | 逐个按 | `[]`；层=26 | 漏字符/退出可视 |
| VSH-10 | Esc 位 KC_TRNS → 25 的 VIM_ESC：退选区 + 1 Esc | S/H | Shift+Esc（Visual） | 回 16 + 恰 1 Esc | 发 `~`/零帧 |
| VSH-11 | 发键前清物理 Shift（Ctrl+X 前 Shift 已松） | H | Shift+d，看 Ctrl+X 帧 mods | 无 Shift | 发 Ctrl+Shift+X |
| VSH-12 | 26 层 84 格矩阵与 §2.6 树一致 | S | 导出对照 | 完全一致 | 漏格 |

### 1.2.8 行选模式的 SHIFT（VLINE_SHIFT）

**依据**：README §2.7。**触发**：VLINE + Shift → 29。**内容**：`v` 在 VISUAL↔VLINE 切换；d/c 行选分支；y/g；4/6 不发键；其余吞；Esc=TRNS。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| VLS-01 | 触发 29：VLINE 下按 Shift（左右共用）、松开回 28 | H | 按/松左右 Shift | 29/28；左右一致 | 只认一边；回错层 |
| VLS-02 | `v` 在 VISUAL ↔ VLINE 之间切换 | H | 29 层按 v；25 层按 V | 28↔25 正确 | 停在 29 |
| VLS-03 | `d` 行选分支：DOWN 态先 Shift+→ 再 Ctrl+X；不先 Home | H | 向下扩选后 Shift+d | 无 Home；Shift+→ 一次；Ctrl+X 一次 | 先 Home 塌选区；多/少删 |
| VLS-04 | `c` 行选分支：删整行 + Shift+Enter、← 留空行 + 进 Insert | H | Shift+c | 序列按 §4.5b 行选 C；层=0 | 不回 Insert/不留空行 |
| VLS-05 | `y` → VIS_Y（Ctrl+C + Esc） | H | Shift+y | 整行复制；层=16 | 用 Y_UPPER |
| VLS-06 | `g` → VIS_G（物理 g 位 = Shift+g，Ctrl+Shift+End） | H | Shift+g | 扩到文档末 | 发 Ctrl+End |
| VLS-07 | `4/6` 行选不变、不发键 | H | Shift+4/6 | `[]`；行选区不变 | 扩到行首/尾（行选被改） |
| VLS-08 | 其余数字/符号 KC_NO；白名单外字母吞 | H | 逐个按 | `[]`；层=29 | 漏字符 |
| VLS-09 | 行选带 count N：先扩到 N 行再动作 | H | 29 层按 3、d | 共 3 行删除 | 只 1 行 |
| VLS-10 | 两模式 Shift 层独立；D/C_UPPER 按当前模式分支 | S/H | VISUAL_SHIFT 与 VLINE_SHIFT 各测 d/c | 25 走字符分支、28 走行分支；互不影响 | 两分支串 |
| VLS-11 | Esc 位 TRNS → 28 的 VIM_ESC：回 16 + 1 Esc | S/H | Shift+Esc（VLINE） | 回 16 + 恰 1 Esc | 发 `~`/零帧 |
| VLS-12 | 29 层 84 格矩阵与 §2.7 树一致 | S | 导出对照 | 完全一致 | 漏格 |

### 1.2.9 G 前缀三层（normal_g / g_visual / g_vline）

**依据**：README §2.8 / §2.8a / §2.8b。**共同点**：只认 `g`；非 g 键立即回原模式并重识别（无超时）；Esc 回原模式后按该模式规则；非 g 格写 VIM_PASSTHRU。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| GPR-01 | NORMAL 按 g → TO(20)；20 层 g→g 发 Ctrl+Home 后回 16 | H | 按 g、g | 层 20→发 Ctrl+Home→16 | 停 20/不发键 |
| GPR-02 | VISUAL 按 g → TO(27)；g→g 发 Ctrl+Shift+Home 后回 25 | H | Visual 按 g、g | 层 27→扩选到文档首→25 | 用 Ctrl+Home（不扩选） |
| GPR-03 | VLINE 按 g → TO(30)；g→g 发 Ctrl+Shift+Home 后回 28 | H | VLINE 按 g、g | 层 30→扩选→28 | 停 30 |
| GPR-04 | 非 g 键（normal_g）：先 TO(16) 再把该键当新命令重识别 | H | g→j（移动）、g→d（进操作符）、g→q（吞）、g→v（进 Visual）、g→3（计数） | j 按 NORMAL 移动；d 进 21；q 吞；v 进 25；3 记 count | 简单吞掉/停在 20 |
| GPR-05 | 非 g 键（g_visual）：回 25 后重识别（j 扩选、d 删选区、F1 透传） | H | Visual g→j/d/F1 | 与直接按同键一致 | 命令丢失/停在 27 |
| GPR-06 | 非 g 键（g_vline）：回 28 后重识别（j 整行扩选、d 删整行） | H | VLINE g→j/d | 与直接按一致 | 停 30 |
| GPR-07 | Esc（normal_g）：回 16、发 1 次 Esc、不进 Insert | H | g→Esc | 1 Esc；层=16；不进 Insert | 进 Insert/吞 Esc |
| GPR-08 | Esc（g_visual）：回 25 后按 Visual Esc 规则（退选区 + 1 Esc → 16） | H | Visual g→Esc | 1 Esc；层=16 | 2 次/停 27 |
| GPR-09 | Esc（g_vline）：回 28 后按 VLINE Esc 规则 | H | VLINE g→Esc | 1 Esc；层=16 | 同上 |
| GPR-10 | 无超时：等任意久再按 g/非 g 仍有效 | H | 进 g 层后推进 10s 再按 g | 仍执行 gg | 超时自动退出 |
| GPR-11 | `g` 前缀只认唯一后续键 `g`；`ggg` = gg 后再进 g 层 | H | 按 g、g、g | 第一次 gg 到文档首、第三次再进 20 | 把 ggg 当一条命令 |
| GPR-12 | 20/27/30 非 g 格 = VIM_PASSTHRU；只有 g 位是 GG 码 | S | 导出三层矩阵 | 完全一致 | 写 KC_NO（无法重识别） |
| GPR-13 | `G`/`gg` 丢计数 | H | 按 3、G；按 3、g、g | 只移 1 次到文档末/首 | 按 3 次移动/错误 |
| GPR-14 | 扩选到文档首后 dir/off 失效（g_visual/g_vline 已知偏差不恶化） | H | Visual 中 gg 后再按 k/d | 不产生更严重错乱（允许已知偏差，见 §7.3） | 选区塌陷后 Ctrl+X 切整行（新问题） |

### 1.2.10 右 Shift

**依据**：README §2.9。**规则**：SHIFT 层上与左 Shift 完全一致；**右 Shift + 数字/`-`/`=` → F 区（任何 vim 模式，切换层无关）**；右 Shift 本身照常发宿主（修饰键不吞）；vim 关闭时是普通修饰键。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| RSH-01 | vim 开启：右 Shift 与左 Shift 行为一致（NORMAL→18、VISUAL→26、VLINE→29） | S/H | 左右 Shift 各进对应模式测大写命令 | 行为完全一致（除层号 17/18） | 右 Shift 不进层/行为不同 |
| RSH-02 | 松开只关自己那层；双 Shift 同按后先松一个 | H | 见 LAY-13 | 只关对应层 | 把另一个也关掉 |
| RSH-03 | vim 关闭：左右 Shift 都是普通修饰键，不拦截、不进层 | H | 关 vim 后按 Shift | 原生修饰；无层变化 | 仍进 17/18 |
| RSH-04 | 右 Shift + 1..9/0 → F1..F10；+-/= → F11/F12（任何模式） | H | 分别在 Insert/Normal/Visual/VLINE/鼠标下按右 Shift+数字 | 宿主收到裸 F 键（无 Shift）；原数字吞掉；松开也吞 | 收到数字/Shift+F；只在某些模式生效 |
| RSH-05 | 右 Shift+数字优先于层映射（计数/$^/吞掉让位） | H | SHIFT 层按右 Shift+4（本应是 $）、NORMAL 按右 Shift+3（本应是计数） | 均发 F 键；不记 count、不执行 $ | 走 $/计数 |
| RSH-06 | 不是「懒发送/补左 Shift」：无临时补 Shift 逻辑 | S | grep 源码无「右 Shift 补左 Shift」 | 只走层；无补发 | 出现补左 Shift 导致 `~` 等异常 |
| RSH-07 | 右 Shift 单独按不产生字符；发宿主 | H | 单按右 Shift | 无字符；宿主收到 Shift 按下/抬起 | 产生字符/被吞 |
| RSH-08 | 右 Shift+Esc（仅 Insert）→ `` ` ``（右 Shift 剥离） | H | Insert 下右 Shift+Esc | 见 ESC-23 | 见 ESC-23 |

### 1.2.11 删除操作符（D_OP）

**依据**：README §2.10a。**进入**：NORMAL 按 `d` → `TO(21)`，零帧。
**目标表**：d→DD、w→DW、b→DB、e→DE、j→DJ、k→DK、l→DL、0→D0、物理 4 位→DDOL（Shift→d$，无 Shift 吞）、物理 g 位→DG_OR_GG（Shift→dG，无 Shift 等第二 g=dgg）。
**通用约束**：非目标键回 NORMAL 重识别；Esc 回 NORMAL + 1 Esc、不进 Insert；执行后回 NORMAL；count 从 NORMAL 带过来；操作符后数字吞（不支持 d3w）。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| DOP-01 | 进入：NORMAL 按 d → TO(21)，零帧 | H | 按 d 看层/帧 | `[]`；层=21；count 保留 | 发键；层错 |
| DOP-02 | `dd`：Home,Home,Shift+Down×(N−1),Shift+End,Shift+→,Ctrl+X | H | 按 2dd；逐帧比对 | 序列完全一致；一次 Ctrl+X；删 N 行 | 顺序错（漏末行）；循环 N 次 dd；首行留空行 |
| DOP-03 | `dw/db/de`：Ctrl+Shift+方向×N、Ctrl+X | H | 按 dw、3dw；逐帧 | 与执行表一致；删到词首/词尾 | 少删/多删；未清 Shift 发成 Ctrl+Shift+X |
| DOP-04 | `dj`：Home,Home,Shift+Down×(N+1)、Ctrl+X（含本行） | H | 按 dj、2dj | N+1 行删除（N=1 删 2 行） | 只删 1 行/多删 |
| DOP-05 | `dk`：Home,Home,↑×N,Home,Shift+↓×(N+1)、Ctrl+X | H | 按 dk、2dk；逐帧 | 先 Up×N 到上一 N 行行首，再向下选 N+1；含本行 | 用「Shift+↑×N」直接选 → 少删上一行 |
| DOP-06 | `dl`：Shift+→×N、Ctrl+X（删当前字符） | H | 按 dl、3dl | 删 N 个字符 | 删 1 个/删多 |
| DOP-07 | `d0`：Shift+Home、Ctrl+X（删到行首） | H | 按 d0 | 删到行首 | 方向错/漏删 |
| DOP-08 | 物理 4 位：无 Shift 吞掉、有 Shift → d$（Shift+End、Ctrl+X） | H | 操作符层按 4；按住 Shift 按 4 | 无 Shift：`[]`；有 Shift：d$ 序列 | 无 Shift 发数字/删错；有 Shift 未删到行尾 |
| DOP-09 | 物理 g 位：无 Shift 第一次 g 零帧只置 g_pending；第二次 g → dgg（Ctrl+Shift+Home、Ctrl+X） | H | 按 d、g（停 2s）、g | 第一次 `[]`、g_pending=true；第二次 dgg | 第一次就发 dG；或 g_pending 未置 |
| DOP-10 | 物理 g 位：有 Shift → 立即 dG（Ctrl+Shift+End、Ctrl+X） | H | 按 d、Shift+g | 立即 dG；不等第二 g | 等第二 g/发 dgg |
| DOP-11 | g_pending 清理：Esc / 非目标键 | H | d、g、Esc；d、g、w | Esc 回 16 发 1 Esc；w 回 16 重识别为移动 | g_pending 残留、下一步误执行 dgg |
| DOP-12 | 数字在操作符层吞掉（不支持 d3w） | H | 按 d、3、w | 3 零帧被吞；w 按 dw 执行（count 仍来自 d 前） | 3 被记 count/漏出 |
| DOP-13 | count 跨进入操作符层保留并展开：3dd/3dw/3dj | H | 按 3dd、3dw、3dj | 分别按 3 行/3 词/4 行执行 | 只执行 1 次 |
| DOP-14 | 非目标键：先回 NORMAL 再重识别（j/w/F1/q） | H | 按 d 后按 j/w/F1/q | j 移动、w 移动、F1 透传、q 吞；层=16 | 停 21/键丢失 |
| DOP-15 | Esc → VIM_ESC：回 16、1 Esc、不进 Insert | H | 按 d、Esc | 1 Esc；层=16；无删除 | 被吞/进 Insert/删除 |
| DOP-16 | 执行后回 NORMAL（d 系列所有路径） | H | 各目标执行后读层 | 层=16 | 停 21/回 BASE |
| DOP-17 | `dl` 与 `d→` 等价（归一化） | H | 按 d、→ | 与 dl 同序列 | 方向键不识别 |
| DOP-18 | 21 层非目标格 = VIM_PASSTHRU；84 格矩阵与 §2.10a 树一致 | S | 导出对照 | 完全一致 | 写 KC_NO/漏格 |
| DOP-19 | 单次按键不误触发：`d` 按下后松开不执行命令 | H | 只按 d 后松开 | 层=21；无删除/无键 | 松开时执行 dd |

### 1.2.12 修改操作符（C_OP）

**依据**：README §2.10b。**与 D_OP 同目标集**，动作换成「改」：删完进 Insert（BASE）；`cc/S` 留一个空行；字符级 `cw/cl` 不补空行。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| COP-01 | 进入：NORMAL 按 c → TO(22)，零帧 | H | 按 c | `[]`；层=22 | 发键/层错 |
| COP-02 | 目标集与 D_OP 同构：cc/cw/cb/ce/cj/ck/cl/c0/c$/cG/cgg | S/H | 逐个目标按；对照命令表 | 每个目标可达、映射正确 | 缺目标/映射错 |
| COP-03 | `cc`：删 N 行 + 留一个空行 + 进 Insert | H | 按 cc、2cc；逐帧 | Ctrl+X、Shift+Enter、←；层=0；留 1 空行 | 不留空行/留多行/回 NORMAL |
| COP-04 | 字符级 `cw/cl`：删到目标后进 Insert，不补空行 | H | 按 cw、cl | Ctrl+X 后直接进 BASE；无 Shift+Enter | 补空行（多一行） |
| COP-05 | `c0`：Shift+Home、Ctrl+X 进 Insert | H | 按 c0 | 与表一致 | 删错/不回 Insert |
| COP-06 | `c$`：物理 4 位有 Shift → CDOL；无 Shift 吞 | H | 操作符层按 4 / Shift+4 | 有 Shift：Shift+End、Ctrl+X；无 Shift：`[]` | 无 Shift 发数字；有 Shift 漏删 |
| COP-07 | `cG`/`cgg`：物理 g 位 Shift→cG；无 Shift→第二次 g=cgg | H | 按 c、Shift+g；按 c、g、g | cG 立即；cgg 第二次触发；g_pending 清理 | 两分支串/残留 |
| COP-08 | 执行后回 BASE（Insert），不是 NORMAL（所有 c 路径） | H | 各 c 目标执行后读层 | 层=0；灯绿 | 回 16/停 22 |
| COP-09 | Esc → 回 16、1 Esc、不进 Insert；非目标键回 16 重识别 | H | c、Esc；c、w | 1 Esc 回 16；w 移动 | 进 Insert/停 22 |
| COP-10 | 数字吞掉（不支持 c2w）；count 是范围：3cw 改 3 词、文本只插一次 | H | 按 c、2、w；按 3cw 后输入 | 2 被吞；3cw 范围 3 词、输入 1 遍 | d 式重复输入/范围错 |
| COP-11 | `cc` 与 `S` 等价；`cw` 与 `ce` 行为相近 | H | 逐对比较序列 | 序列相同/近似一致 | 行为不一致 |
| COP-12 | 22 层 84 格矩阵与 §2.10b 表一致 | S | 导出对照 | 完全一致 | 漏格 |

### 1.2.13 复制操作符（Y_OP）

**依据**：README §2.10c。**与 D_OP 同目标集**，动作换成复制（Ctrl+C，不改内容），末尾补 Esc 取消宿主残留选区；执行后回 NORMAL；不写内容。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| YOP-01 | 进入：NORMAL 按 y → TO(23)，零帧 | H | 按 y | `[]`；层=23 | 发键/层错 |
| YOP-02 | `yy`：Home,Home,Shift+Down×(N−1),Shift+End,Shift+→,Ctrl+C,Esc；复制 N 行 | H | 按 yy、3yy；逐帧 | 序列按 DD 模板换 Ctrl+C 并补 Esc；寄存器行级 | 循环 N 次；漏 Esc（残留选区） |
| YOP-03 | `yw/yb/ye`：Ctrl+Shift+方向×N、Ctrl+C、Esc | H | 逐目标按 | 与执行表一致 | 少/多复制；漏 Esc |
| YOP-04 | `yj/yk/yl/y0`：对应目标 + Ctrl+C + Esc | H | 逐目标按 | 与表一致 | 目标错 |
| YOP-05 | `y$`（物理 4 位 Shift→YDOL；无 Shift 吞） | H | 操作符层按 4 / Shift+4 | 有 Shift：Shift+End、Ctrl+C、Esc；无 Shift：`[]` | 无 Shift 发数字；有 Shift 漏 Esc |
| YOP-06 | `yG`/`ygg`：物理 g 位 Shift→yG（Ctrl+Shift+End、Ctrl+C、Esc）；无 Shift→第二次 g（Ctrl+Shift+Home、Ctrl+C、Esc） | H | 按 y、Shift+g；y、g、g | 两分支正确；g_pending 清理 | 串分支/残留；漏 Esc |
| YOP-07 | 执行后回 NORMAL（不进 Insert） | H | 各目标执行后读层 | 层=16 | 进 BASE/停 23 |
| YOP-08 | 只写剪贴板、不改内容 | H/D | 复制前后对比宿主内容 | 内容不变；剪贴板更新 | 内容被删/改 |
| YOP-09 | 复制后补 Esc 取消宿主残留选区 | H | 逐目标看末尾 | 每个 y 路径末尾有 Esc | 漏 Esc 导致下一键替换选中内容 |
| YOP-10 | Esc → 回 16 + 1 Esc、不进 Insert；非目标键重识别；数字吞 | H | y、Esc；y、w；y、2、w | 1 Esc 回 16；w 移动；2 吞 | 进 Insert/漏数字 |
| YOP-11 | count 保留：3yy 复制 3 行 | H | 按 3yy | 3 行 | 1 行 |
| YOP-12 | 23 层 84 格矩阵与 §2.10c 表一致 | S | 导出对照 | 完全一致 | 漏格 |

### 1.2.14 缩进操作符（INDENT）

**依据**：README §2.10d。**入口**：NORMAL_SHIFT 按 `>`（Shift+.）/`<`（Shift+,）→ 记 `vim_indent_dir=±1` 后 TO(24)，零帧。
**目标**：`.` 位→GT（Tab）、`,` 位→LT（Shift+Tab）；w/b/e/j/k→IND_* 方向派发码；glue 按 dir 选 GT_*/LT_*；执行完回 NORMAL。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| IND-01 | 入口 `>`：`vim_indent_dir=+1` 后 TO(24)，零帧 | H/S | SHIFT+. 按；读变量/层 | `[]`；dir=+1；层=24 | 发 Tab；dir 未记 |
| IND-02 | 入口 `<`：dir=−1 后 TO(24) | H/S | SHIFT+, 按 | dir=−1；层=24 | dir 反 |
| IND-03 | `>>`（物理 . 位）：Home,Home,Shift+Down×N、Tab（N 行） | H | 按 . ; 2. | 序列按表；TAB N 次（含本行） | 少/多缩进；用空格 |
| IND-04 | `<<`（物理 , 位）：同上，Shift+Tab | H | 按 , ; 2, | Shift+Tab N 次 | 用 Tab 反缩/空格 |
| IND-05 | `>w/</>b/</>e/</`：Ctrl+Shift+方向选范围，Tab 或 Shift+Tab | H | 逐目标按（dir=+1/−1 各一遍） | glue 按 dir 选 GT_*/LT_*；序列正确 | 方向反/选错范围 |
| IND-06 | `>j` 含本行共 N+1 行；`>k` 先 Up×N、Home、Shift+Down×(N+1)、Tab | H | 按 >j、>k、2>j、2>k | 与 §4.5b 序列一致 | >k 少缩上一行/多缩 |
| IND-07 | 方向只由入口键码存变量（TO 不记、get_mods 判不出） | S | 查实现：dir 由入口键码写入 | 唯一来源是入口键码；层内无重判 | 层内按 Shift 状态重判方向 |
| IND-08 | 方向不跨命令残留：每次入口重设 | H | >、.、<、, 连续执行 | 每次按新入口方向执行 | 上次方向残留 |
| IND-09 | Esc：回 16 + 1 Esc、不进 Insert、不缩进 | H | 进 24 后 Esc | 1 Esc；层=16；无 Tab | 缩进/进 Insert |
| IND-10 | 非目标键：回 16 重识别（j/w/q/F1） | H | 进 24 后按 j/w/q/F1 | 按 NORMAL 语义；层=16 | 停 24/键丢失 |
| IND-11 | 执行完（>>/<< 或 >motion）回 NORMAL | H | 各目标执行后读层 | 层=16 | 停 24 |
| IND-12 | 缩进字符是 Tab/Shift+Tab，不用空格 | S/H | 查执行表；看帧 | Tab/Shift+Tab | 空格缩进 |
| IND-13 | 跨行 motion 逐行缩进；缩进后文档结构不被破坏 | H | 跨行 >j/</ 后看内容 | 每行一次 Tab；文本/行数不变 | 只缩首行/删除内容 |
| IND-14 | 反缩进在行首（无可缩进）不产生异常帧 | H | 行首执行 << | 正常 Shift+Tab（宿主行为）；无额外键 | 多键/崩溃 |
| IND-15 | 24 层 84 格矩阵与 §2.10d 树一致 | S | 导出对照 | 完全一致 | 漏格 |

## 1.3 执行层（层 + glue）

> 覆盖 README §3～§3.4.4。每条命令 = 「层映射出专用键码 → glue 查表发宿主序列」。
> 本节测执行语义（发什么键、多少键、归哪层），层内容已在 1.2 测；两者交叉引用。

### 1.3.1 执行层总则（EXE）

**依据**：README §3。**计数链**：`3`→VIM_3→count=3；`d`→TO(21)；`d`→VIM_OP_DD→读 count 删 3 行。
**规则**：单数字、后按覆盖不累积；G/gg 丢计数；透传键不清 count；方向键不是透传键；count 只在一个变量里。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| EXE-01 | 每条命令 = 层映射专用键码 + glue 查表（层里不直接发宿主序列） | S | 检查层映射：16-31 层目标键码都是 VIM_*，没有宿主序列 | 层只产出 VIM_*（例外：直接映射方向键 h/j/k/l） | 层里直接写 Ctrl+X 等多键序列 |
| EXE-02 | 计数传递链：3→VIM_3→count=3；d→进 21；d→OP_DD→读 count | H | 按 3、d、d；逐环节看状态 | count 一路传递、执行时读到 3 | 某环节丢 count |
| EXE-03 | 命令执行完清 count | H | 3dd 后按 j | 只移 1 行 | 残留 3 |
| EXE-04 | Esc 清 count | H | 3、Esc、j | 1 行 | 3 行 |
| EXE-05 | 切模式清 count（16↔25↔28↔31） | H | 3、v、Esc、j | 1 行 | 残留 |
| EXE-06 | 关闭 vim 清 count | H | 3、Fn+Caps 关、开、j | 1 行 | 残留 |
| EXE-07 | 透传键不清 count（F 区/Tab/Enter/Alt 组合） | H | 3、Tab、j；3、F5、j；3、Ctrl+C、j | j 移 3 行 | 透传后只 1 行 |
| EXE-08 | 方向键不是透传键：归一化成 VIM_H/J/K/L，消费 count 并按 count 重复 | H | 3、→；3、↓ | 移 3 列/3 行 | 只移 1 格 |
| EXE-09 | 单数字、后按覆盖、不累积、不乘积 | H | 3、5、j；2、3、dd | 移 5 行；删 3 行 | 8 行/6 行/15 行 |
| EXE-10 | G/gg 丢计数 | H | 3、G；3、g、g | 只到文档末/首一次 | 移动 3 次/3 行 |
| EXE-11 | count 只在一个 glue 变量里、无状态机 | S | 查源码：无 count 状态机/无多键 pending 结构 | 单一整型变量 | 多键 pending 状态机 |
| EXE-12 | 三类执行：单键命令发序列；操作符目标按 count 发；数字只记录 | S | 对执行表分类核对 | 与 §3 三类一致 | 数字走发键/命令不展开 count |

### 1.3.2 operator（OPR）

**依据**：README §3.1。**层进入/执行/归层/自叠/回退**；**命令表**：dw/d$/d0/dG/dj/dk/dl/db/de/cw/cc/C/s/yy/Y/yw/yb/ye/yj/yk/y0/y$/yG。
**归层**：d/y → NORMAL；c 系列 → BASE(Insert)。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| OPR-01 | d/c/y 各一层（21/22/23），NORMAL 按 d/c/y TO 进入 | S/H | 逐个按，读层 | 层=21/22/23；零帧 | 层错/发键 |
| OPR-02 | 层里目标 → 专用码（VIM_OP_*），glue 按目标发序列（含 count 展开） | S/H | 逐目标按，看键码/序列 | 专用码正确、序列含 count | 直接用宿主码/无展开 |
| OPR-03 | 执行后归层：d/y→NORMAL；c→BASE(Insert) | H | 各命令执行后读层 | 与表一致 | 全回 NORMAL/全回 BASE |
| OPR-04 | 自叠：层里再按 d/c/y（dd/cc/yy） | H | 按 d、d；c、c；y、y | 正确执行 | 自叠不识别 |
| OPR-05 | 回退：Esc 或非目标键 → 回 NORMAL 并重新识别 | H | 见 DOP/COP/YOP 的 Esc/非目标规则 | 与各层规则一致 | 停层/键丢失 |
| OPR-06 | 任何路径都有明确层归还（不能只写「执行完回 NORMAL」） | S/H | 枚举所有目标/回退/自叠路径，检查归层 | 每条路径都有明确归层；c 类回 BASE | 某路径停在操作符层 |
| OPR-07 | 命令表齐全：dw/d$/d0/dG/dj/dk/dl/db/de/cw/cc/C/s/yy/Y/yw/yb/ye/yj/yk/y0/y$/yG | S/H | 逐条执行 | 全部可执行且行为符合 §3.1 | 缺命令 |
| OPR-08 | c 系列空行规则：cw 不补空行；cc/C/s/S 补空行 | H | 对比 cc 与 cw 的序列 | cc 有 Shift+Enter、←；cw 没有 | 串规则 |
| OPR-09 | count 展开：单次键数 × count（重复段才乘） | H | 3dd/3dw/3yy；逐帧数 | 重复段 ×3；固定段只 1 次 | 整条 ×3（Home 等重复） |
| OPR-10 | 松开不重复执行：命令只在 press 执行一次 | H | 持有某命令键的按下/松开；看输出 | 只有一组命令键 | 松开再执行一次（如 > 多缩进） |

### 1.3.3 数字直传（NUM）

**依据**：README §3.2。**数字只记 count、不进状态机**；单数字 1-9；`0` 是移动命令不是计数；操作符后数字吞（不支持 d3w）。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| NUM-01 | `3j` → 下移 3 行 | H | 按 3j | ↓ 恰好 3 次 | 1 次/4 次 |
| NUM-02 | `9j` → 下移 9 行 | H | 按 9j | ↓ 9 次 | 8/10 次 |
| NUM-03 | `3w` → 移到第 3 个词首（Ctrl+→×3） | H | 按 3w | Ctrl+→ 3 次 | 1 次 |
| NUM-04 | `3dd` → 删 3 行 | H | 按 3dd | 删 3 行 | 1/2/4 行 |
| NUM-05 | `3h/3k/3l/3b/3e` 移动族 count | H | 逐个按 | 方向键相应次数 | 不展开 |
| NUM-06 | 数字映射 VIM_1..9、零帧；不是原生码 | S/H | 查 L16 数字位；按 3 | VIM_3；`[]`；count=3 | 原生 3 漏出 |
| NUM-07 | 只记一个整数、不进状态机 | S | 查源码 | 单一变量；无 pending 状态机 | 多键状态机 |
| NUM-08 | `0` 与计数区分：0 是移动（VIM_0），不是数字 | H | 按 0；按 03j | 0 为 Home,Home；不记 count | 0 记 count/被吞 |
| NUM-09 | 操作符后不支持计数：d3w 打不出（3 被吞） | H | 按 d、3、w | 3 吞、执行 dw（count 来自 d 前） | d3w 生效/3 漏出 |
| NUM-10 | 计数只能写在操作符前：3dw 有效 | H | 按 3dw | 删 3 词 | 只删 1 词 |
| NUM-11 | 后按覆盖：3 然后 5 → count=5；不累积 | H | 按 3、5、j | 移 5 行 | 8/15 行 |
| NUM-12 | count 作用范围覆盖移动/行操作/缩进/单键编辑/大写命令 | H | 3x/3s/3C/3D/3Y/3>> 各测 | 均按 3 展开 | 某类不展开 |

### 1.3.4 移动参考（MOV）

**依据**：README §3.3.1。`h/j/k/l`→方向；`w/W/e/E`→Ctrl+→；`b/B`→Ctrl+←；`0/^`→Home（0 两次）；`$`→End；`G`→Ctrl+End；`gg`→Ctrl+Home。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| MOV-01 | `h/j/k/l` → ←/↓/↑/→（层映射、可按住连发） | S/H | 查 L16；按住 h | 键码=方向；按住原生连发 | 私有码/不连发 |
| MOV-02 | `w/W/e/E` → Ctrl+→ | H | 逐个按 | Ctrl+→ | 普通 →/Alt+→ |
| MOV-03 | `b/B` → Ctrl+← | H | 逐个按 | Ctrl+← | 普通 ← |
| MOV-04 | `0` → VIM_0（Home,Home）；`^` → VIM_CARET（Home 一次） | H | 按 0、Shift+6 | 0 发两次 Home；^ 发一次 Home | 0 只一次/^ 两次 |
| MOV-05 | `$` → End（VIM_DOLLAR） | H | Shift+4 | End 一次 | 发成数字 4 |
| MOV-06 | `G` → Ctrl+End（VIM_G_UPPER） | H | Shift+g | Ctrl+End | 普通 End |
| MOV-07 | `gg` → Ctrl+Home（经 20 层） | H | 按 g、g | Ctrl+Home | 普通 Home |
| MOV-08 | `e/E` 与 `w` 近似相同（宿主词跳只到词首） | H | 对比 we | 序列相同（Ctrl+→） | 要求词尾精确（超出规格） |
| MOV-09 | 移动带 count：3h/3j/3k/3l/3w/3b/3e | H | 逐个按 | 重复 count 次 | 不展开 |
| MOV-10 | 3G/3gg 的 count 被丢弃（已知偏差） | H | 按 3G、3gg | 只到文档末/首一次 | 移动 3 行/3 次 |
| MOV-11 | 方向键保留物理 Ctrl/Alt/GUI、只清 Shift | H | 按住 Ctrl 按 →；按住 Ctrl 按 j | Ctrl+←；无 Shift | Ctrl 丢失 |
| MOV-12 | 归一化：层映射方向与用户直接方向键同一规则 | H | 按 3j 与 3↓ 对比 | 行为一致 | 只认一边 |

### 1.3.5 编辑参考（EDT）

**依据**：README §3.3.2。`x/s/X/S/C/D/Y/p/P/J/u`；`x/X` 不写剪贴板；`last_yank_kind` 决定 p/P 定位。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| EDT-01 | `x` → VIM_X（Delete×N）；3x 删 3 字符 | H | 按 x、3x | Delete 1/3 次 | 1 次/剪贴板被写 |
| EDT-02 | `s` → Shift+→×N、Ctrl+X、进 Insert（s≡cl） | H | 按 s；按 3s | 序列按表；层=0 | 回 NORMAL/删多 |
| EDT-03 | `X` → VIM_X_UPPER：清 Shift 后 Backspace×N | H | Shift+x；3X | Backspace 1/3 次；无 Shift | 前进删除 |
| EDT-04 | `S` → 改整行（≡cc）：留空行、行级寄存器、进 Insert | H | Shift+s | 与 cc 同序列；层=0 | 不留空行 |
| EDT-05 | `C` → 改到行尾（c$）：Shift+End、Ctrl+X、进 Insert | H | Shift+c | 序列按表；层=0 | 只删行首/回 NORMAL |
| EDT-06 | `D` → 删到行尾（d$）：Shift+End、Ctrl+X | H | Shift+d | 序列按表；层=16 | 删多/少 |
| EDT-07 | `Y` → 行级复制（≡yy），不是 y$ | H | Shift+y | 与 yy 同序列（含 Esc） | 只复制到行尾 |
| EDT-08 | `p/P` 按 `last_yank_kind` 定位：字符级 p 先 →、P 直接粘；行级 p 先 End,→、P 直接粘 | H | 先 dw 再 p/P；先 dd 再 p/P | 四种定位与 §3.3.2 表一致 | 全按一种定位 |
| EDT-09 | `last_yank_kind` 来源：dd/yy/Y/行选/dj → 行级；s/dw/yl → 字符级；默认字符级 | S/H | 逐命令后读变量；外部复制后测 | 与来源表一致；未知默认字符级 | 类型残留/默认错 |
| EDT-10 | `x/X` 不写剪贴板（走 Delete/Backspace） | H/D | 复制一段 → x → p | p 粘的是原复制内容，不是被删字符 | 寄存器被删字符覆盖 |
| EDT-11 | `J` → End、Space、Delete、←（光标留在空格；不去下前导空白） | H | Shift+j | 序列完全一致 | 少键/顺序错 |
| EDT-12 | `u` → Ctrl+Z 单次；Nu 撤销 N 次 | H | 按 u、3u | Ctrl+Z 1/3 次 | 1 次/其他键 |
| EDT-13 | 删除类命令的寄存器类型：dd/行选→行级；s/dw→字符级 | H | 删除后读类型 | 与表一致 | 类型错 |
| EDT-14 | `p` 行级粘贴在下一行新建；字符级粘在光标后；P 反之 | H/D | 四种组合 | 与 §3.3.2 定位表一致 | 位置错一行/一列 |
| EDT-15 | 插入退出补偿 D26（见 INS 节）与编辑命令不冲突 | H | s/c 后输入再 Esc | 补偿规则按 INS | 多/少 Left |
| EDT-16 | 大写命令发键前清物理 Shift（D 不变 Ctrl+Shift+X） | H | Shift+d 看帧 mods | 无 Shift | Ctrl+Shift+X |

### 1.3.6 操作符 + 动作（OPM）

**依据**：README §3.3.3。`dw/d$/d0/dG/cw/ye` 等；方向键与原键等价。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| OPM-01 | `dw` 删除到下一词首 | H | 按 dw | Ctrl+Shift+→、Ctrl+X | 删 1 字符/整行 |
| OPM-02 | `d$` 删除到行尾 | H | d、Shift+4 | 序列按表 | 删整行 |
| OPM-03 | `d0` 删除到行首 | H | d、0 | 序列按表 | 删整行 |
| OPM-04 | `dG` 删除到文档末 | H | d、Shift+g | Ctrl+Shift+End、Ctrl+X | 删本行 |
| OPM-05 | `cw` 改到下一词首（进 Insert） | H | c、w | 删词后进 BASE | 留空行/回 NORMAL |
| OPM-06 | `ye` 复制到词尾 | H | y、e | Ctrl+Shift+→、Ctrl+C、Esc | 少 Esc |
| OPM-07 | 方向键等价：d→ / y← 等 | H | d、→；y、← | 与 dl/yb 一致 | 方向键不识别 |
| OPM-08 | 操作符 + 动作的 count 只乘重复段 | H | 3dw | 3 词 | 3 次 Home（多乘） |

### 1.3.7 行操作（LIN）

**依据**：README §3.3.4。`dd/Ndd` 一次 Ctrl+X；`yy/Nyy` 补 Esc；`cc/Ncc` 留一个空行；`dd` 能删最后一行、开头不留空行；末行无换行留空行是已知偏差。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| LIN-01 | `dd/Ndd`：删 N 行、一次 Ctrl+X | H | 按 dd、3dd；数 Ctrl+X | 1 次 Ctrl+X；N 行删除 | N 次 Ctrl+X（u 一次恢复不了） |
| LIN-02 | `dd` 的多选一个字符把行尾换行纳入（Shift+→） | H | 逐帧看 dd | 有 Shift+→；首行不留空行 | 首行留空行 |
| LIN-03 | `dd` 能删最后一行、不在开头留空行 | H/D | 在首行/末行分别 dd | 首行删后无空行；末行删后无残行 | 残留空行/删不掉末行 |
| LIN-04 | 末行无换行时 dd 留一个空行（已知偏差，按偏差测） | H/D | 文档末行无换行时 dd | 留一个空行（与 README 偏差一致） | 崩溃/删多行 |
| LIN-05 | `yy/Nyy`：复制 N 行、补 Esc 取消宿主残留选区 | H | 按 yy、3yy | Ctrl+C + Esc；N 行寄存器 | 漏 Esc（下一键替换内容） |
| LIN-06 | `cc/Ncc`：改 N 行、留一个空行、进 Insert | H | 按 cc、3cc | Ctrl+X、Shift+Enter、←；层=0 | 不留空行/回 NORMAL |
| LIN-07 | `cc/S` 三种行位置（首/中/末）都正确 | H/D | 分别测 | 都留 1 空行、寄存器行级 | 末行异常 |
| LIN-08 | `cc/S` 的寄存器是行级（含换行） | H/D | cc 后 p | 行级粘贴 | 字符级 |
| LIN-09 | `dd` 整条命令一次宿主编辑 → 一次 u 完整恢复 | H/D | dd 后按 u | 内容完全恢复 | 恢复一半 |
| LIN-10 | 行操作后 count 清零 | H | 3dd 后按 j | 1 行 | 3 行 |
| LIN-11 | `Nyy` 后 p 得到 N 行（行级） | H/D | 3yy 后 p | 3 行 | 1 行 |
| LIN-12 | 行选 `V d` 与 `dd` 语义一致（删整行）；`V c` ≡ `V s` | H | 对比 Vd/dd、Vc/Vs | 序列/结果一致 | 差异 |

### 1.3.8 缩进参考（INDT）

**依据**：README §3.3.5。`>/< + motion` 缩进到移动范围；`>>/<<` 当前或 N 行；缩进用 Tab、反缩进用 Shift+Tab，不用空格。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| INDT-01 | `> + motion` 缩进到移动范围（>w/</>j/</>k 等） | H | 逐组合按 | 与 IND 目标表一致 | 只缩本行 |
| INDT-02 | `>> / <<` 当前（或 N 行）缩进 | H | 按 >>、3>> | Tab 1/3 次 | 用空格/不缩进 |
| INDT-03 | 缩进字符用 Tab；反缩进 Shift+Tab（不用空格） | S/H | 看帧/执行表 | Tab/Shift+Tab | 空格 |
| INDT-04 | `>j` 含本行共 N+1 行；`>k` 先上移再向下选 | H | >j、>k、2>j、2>k | 行数正确 | 少/多一行 |
| INDT-05 | 跨行 motion 时逐行缩进 | H/D | 跨行 >j 后看内容 | 每行一次 Tab；文本不变 | 只缩首行 |
| INDT-06 | 缩进后回 NORMAL | H | 各路径后读层 | 层=16 | 停 24 |
| INDT-07 | `3>j` 覆盖 4 行（N+1） | H | 按 3>j | 4 行 | 3/5 行 |
| INDT-08 | 反缩进在行首（无可缩进）不产生异常帧 | H | 行首 << | 正常 Shift+Tab、无额外键 | 多键/崩溃 |
| INDT-09 | 缩进后光标/选区不破坏文档结构 | H/D | 缩进前后对比 | 行数/文本内容不变（除前导 Tab） | 内容丢失 |
| INDT-10 | 缩进命令的 Tab 不带用户物理修饰 | H | 按住 Ctrl 执行 >> | 纯 Tab（无 Ctrl） | Ctrl+Tab（切换标签） |

### 1.3.9 插入（INS）

**依据**：README §3.3.6。`i/I/a/A/o/O`；换行统一 Shift+Enter；D26 光标补偿；`3i` 先记再放（REC_MAX=64）。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| INS-01 | `i` → 原地进 Insert（不发键） | H | 按 i | `[]`；层=0 | 发方向 |
| INS-02 | `I` → Home 后进 Insert | H | Shift+i | Home 一次；层=0 | 原地 |
| INS-03 | `a` → → 后进 Insert（右侧） | H | 按 a | → 一次；层=0 | 原地 |
| INS-04 | `A` → End 后进 Insert | H | Shift+a | End 一次；层=0 | 原地 |
| INS-05 | `o` → End + Shift+Enter → 下方新行 | H | 按 o | 序列按表；层=0 | 不新行/原地 |
| INS-06 | `O` → Home + Shift+Enter + ↑ → 上方新行 | H | Shift+o | 序列按表；层=0 | 位置错 |
| INS-07 | 换行统一 Shift+Enter（不用 Enter） | S/H | 查执行表/oO 帧 | Shift+Enter | 用 Enter |
| INS-08 | D26：非空插入 → 恰好 1 个 Left | H | i 输入 abc 后 Esc | 恰好 1 个 Left | 0/2 个 |
| INS-09 | D26：空插入 `i<Esc>`/`o<Esc>`/`O<Esc>` → 不补 Left | H | 逐个测 | 0 个 Left | 补 Left |
| INS-10 | D26：空插入 `a<Esc>`/`A<Esc>` → 补 1 个 Left | H | 逐个测 | 1 个 Left | 0/2 个 |
| INS-11 | D26：`cc/S` 后空行保留自己的 Shift+Enter,←，不再补 Left | H | cc 后 Esc | 无额外 Left | 多补一个 |
| INS-12 | `3i/3a/3I/3A`：只重复文本、不重发入口 | H | 3i、输入 abc、Esc | abcabcabc；入口只 1 次 | 入口重复（多移列） |
| INS-13 | `3o/3O`：每遍重发入口（End,Shift+Enter / Home,Shift+Enter,↑） | H | 3o 输入 abc、Esc | 3 行 abc，每行前都开新行 | 只开 1 行 |
| INS-14 | 录制内容：入口后、Esc 前每个字符键（含退格/回车/Tab/F 区/方向键） | H | 3i 输入含退格/Enter/Tab/F5/方向 | 全部重放 | 漏某类键 |
| INS-15 | 重放顺序：第 1 遍用户原样 → (N−1) 遍重放 → D26 Left | H | 逐帧看 3i | 顺序一致 | 先补 Left/顺序错 |
| INS-16 | REC_MAX=64：恰好 64 个字符键正常重放；第 65 个起只插一遍 | H | 3i 输 64/65 个字符 | 64：重复 3 遍；65：只 1 遍、不插一半 | 插一半/崩溃 |
| INS-17 | 溢出时 D26 的 Left 仍要补（补偿与录制无关） | H | 65 字符 + Esc | 仍有 1 个 Left | 无 Left |
| INS-18 | count 范围：s/S/c/cc/C 的 count 是范围（删几个字符/几行），文本只插一次 | H | 3s、3cc 后输入 | 范围 3；输入 1 遍 | 输入 3 遍 |
| INS-19 | `3i` 内不嵌套：录制中不再识别新 count | H | 3i 输入 2、j | 重放 "2j"（2 作为字符） | 2 被当新 count |
| INS-20 | 插入入口的 count 作用：N 加在 i/a/I/A/o/O = 文本重复 N 次（平铺） | H | 3i 输 abc、Esc | 平铺 3 遍 | 嵌套/只 1 遍 |

### 1.3.10 计数（CNT）

**依据**：README §3.3.7。单数字 1-9，后按覆盖、不累积、不乘积；作用范围；G/gg/v/V 丢计数；操作符后不支持计数。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| CNT-01 | 作用于移动：3j/3l/3w | H | 逐个按 | 重复 3 次 | 1 次 |
| CNT-02 | 作用于行操作：3dd/3yy/3cc | H | 逐个按 | 3 行 | 1 行 |
| CNT-03 | 作用于缩进：3>> | H | 按 3>> | 3 行 Tab | 1 行 |
| CNT-04 | 作用于单键编辑：3x/3s | H | 按 3x/3s | 3 字符/范围 3 | 1 个 |
| CNT-05 | 作用于大写命令：3C/3D/3Y | H | 按 3C/3D/3Y | 范围 3 | 1 行 |
| CNT-06 | 插入入口 i/a/I/A：N = 文本重复 N 次（平铺不嵌套） | H | 见 INS-20 | 平铺 | 嵌套 |
| CNT-07 | 插入入口 o/O：每次重复都重发入口 | H | 见 INS-13 | 每行一次 | 1 行 |
| CNT-08 | 范围语义：s/S/c/cc/C 的 count 是范围，文本只插一次 | H | 3s 后输入 | 删 3 字、输 1 遍 | 输 3 遍 |
| CNT-09 | 丢弃计数：G、gg、v、V | H | 3G/3gg/3v/3V | 只进入一次/到首末一次 | 重复/计数生效 |
| CNT-10 | 操作符后计数不支持（d3j/c2w/y2w） | H | 逐个按 | 数字被吞；命令按操作符前 count 执行 | 数字被记 count |
| CNT-11 | 单数字、后按覆盖、不累积、不乘积（2d3w 不存在） | H | 3、5、dd | 删 5 行 | 8/15 行 |
| CNT-12 | 计数分模式共享：Visual 内数字也是同一 count | H | Visual 按 3 再移动 | 扩 3 次 | 不生效/独立变量 |

### 1.3.11 前缀键（PFX）

**依据**：README §3.3.8。`g+g`→gg；只认唯一后续键 g；其它键回原模式重识别；非 vim 键透传；前缀层 Esc 特殊（不回 Insert）。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| PFX-01 | `g + g` → gg（文档首，经 normal_g） | H | 按 g、g | Ctrl+Home | 普通 Home |
| PFX-02 | g 前缀只认唯一后续键 g | H | g、x（x 非 vim 键） | x 透传；不执行 gx 等 | 把 gx 当命令 |
| PFX-03 | 按到其它键 → 回原模式并把该键当新命令重识别 | H | g、j；g、d；g、q | 按 NORMAL 语义执行 | 键丢失/停前缀层 |
| PFX-04 | 非 vim 键原样透传 | H | g、F5 | F5 透传 | 被吞 |
| PFX-05 | g 前缀层不产生 pending、不亮黄 | H | 按 g 读灯/状态 | 无 pending；不黄 | 黄灯 |
| PFX-06 | 前缀层 Esc：回 NORMAL + 1 Esc、不进 Insert | H | g、Esc | 1 Esc；层=16 | 进 Insert/吞 Esc |

### 1.3.12 Visual / Visual-Line 动作（VSL）

**依据**：README §3.3.9。动作按行、与方向无关：DOWN 补 Shift+→ 纳入换行；`V y` linewise；`V d` 真删整行；`V c`≡`V s`；已知偏差按偏差测。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| VSL-01 | `v` 进入字符选（预选 1 字符）；`V` 进入行选（Home→Shift+End） | H | 按 v / Shift+v | 见 VIS-01/VLN-01 | 进入方式错 |
| VSL-02 | 移动键可带计数扩选（3l）；两模式输出不同 | H | Visual 3l；VLINE 3j | 字符级 Shift+→×3；行级 Shift+↓×3 | 两模式输出相同 |
| VSL-03 | `d/x` 删除选区（Ctrl+X 直接作用当前选区） | H | 进 Visual 后 d/x | Ctrl+X 一次；回 16 | 先发方向再删/回错层 |
| VSL-04 | `y` 复制选区（Ctrl+C，随后 Esc 取消残留选区） | H | 按 y | Ctrl+C + Esc | 漏 Esc |
| VSL-05 | `c/s` 修改选区（Ctrl+X，进 Insert） | H | 按 c/s | Ctrl+X；层=0 | 回 NORMAL |
| VSL-06 | `p` 粘贴覆盖选区（Ctrl+V + Esc） | H | 按 p | Ctrl+V + Esc；回 16 | 多/少键 |
| VSL-07 | Esc 退出选区回 Normal | H | 按 Esc | 1 Esc；层=16 | 0/2 次 |
| VSL-08 | DOWN 态（dir=R）补 Shift+→ 纳入行尾换行；UP 态（dir=L）不补 | H | 向下/向上扩选后 y/d/c | DOWN：多一次 Shift+→；UP：无 | DOWN 首行留空/UP 多选一行 |
| VSL-09 | UP 态不补 Shift+→（补了会多选一行） | H | 向上扩选后 d | 不补；删行数正确 | 多删一行 |
| VSL-10 | `V y` 得 linewise（含 `\n`）；`V j y`/`V k y`/`V gg y` 复制完整多行 | H/D | 逐个执行后粘贴 | 完整多行含换行 | 少换行/少行 |
| VSL-11 | `V d` 真删整行；`V c` ≡ `V s` | H | 逐个对比 | 整行删除；c/s 同序列 | 留空行/差异 |
| VSL-12 | 已知偏差 1：词动作 w/e/b 按整行近似 | H | VLINE 按 w/e/b | 整行扩展（Shift+↓/↑） | 按词（破坏行选） |
| VSL-13 | 已知偏差 2：动作后光标停在活动端（Vim 在选区首行） | D | 观察光标 | 停在活动端（接受偏差） | 崩溃/错乱 |
| VSL-14 | 已知偏差 3：末行无换行 → V d 留空行、V y 少一个换行 | H/D | 末行无换行时测 | 按偏差表现 | 崩溃 |
| VSL-15 | 已知偏差 4：G/gg 扩选后反向移动易错；vbd 空选区可能切整行 | H | 复现 vbd | 记录为已知偏差（不视为新失败） | 数据丢失（新问题） |
| VSL-16 | 已知偏差 5：V y p → 行级 p 在下一行新建粘贴 | H/D | 执行 | 行级粘贴位置 | 字符级 |
| VSL-17 | 已知偏差 6：一条命令最多 256 个按键动作；到上限同向移动不再扩展 | H | 大范围 VLINE 扩选 | 到 256 后不再扩展、不丢键错乱 | 崩溃/错乱 |
| VSL-18 | 软上限 256：9dd 等正常命令远小于上限 | H | 9dd 等 | 不触发上限 | 被误拦 |
| VSL-19 | 已知偏差 7：3G/3gg 计数被丢弃 | H | 按 3G/3gg | 只到首末一次 | 移动 3 次 |
| VSL-20 | 已知偏差 8：可视 p 不更新宿主剪贴板 | H/D | Visual p 后看剪贴板 | 不更新（接受偏差） | 更新/内容丢失 |
| VSL-21 | 已知偏差 9：V 后按 v 切字符选时宿主选区仍是整行 | H | V 后 v | 层=25、宿主选区仍整行（接受偏差） | 崩溃 |
| VSL-22 | 非法键（i/a/</>）在 Visual 内吞掉、保持 Visual、不产生 pending | H | 逐个按 | `[]`；层不变；无 pending | 插入/退出 |
| VSL-23 | 数字不算非法键（是计数前缀）；数字期间 pending 恒 false；Esc 丢弃未消费 count | H | 按 3、Esc；读 pending | 无 pending；Esc 后 count 清 | 黄灯/pending |
| VSL-24 | 动作后退出表：y/d/x/p→Normal；c/s→Insert | H | 逐个动作后读层 | 与表一致 | 归层错 |

### 1.3.13 键盘层实现（NORMAL 下的直接绑定，KBD）

**依据**：README §3.4.2。Normal 下直接绑定：Backspace→←、Space→→、`-`→Up+Home、Shift+=→Down+Home、`/`→Ctrl+F、Enter/Tab 透传。
**修饰组合**：Ctrl 由 19 层显式写 BASE 值；Alt/GUI 无层、运行时 `get_mods()` 发 BASE；h/j/k/l 按有无方向键分支（见 NRM-20）。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| KBD-01 | Normal 下 Backspace → ← | H | 按 Backspace | ← 一次 | 退格删除 |
| KBD-02 | Normal 下 Space → → | H | 按 Space | → 一次 | 输出空格 |
| KBD-03 | Normal 下 `-` → Up + Home（上一行行首） | H | 按 `-` | ↑、Home | 输出 `-`/顺序反 |
| KBD-04 | Normal 下 Shift+= → Down + Home（下一行行首） | H | 按 Shift+= | ↓、Home | 输出 +/顺序反 |
| KBD-05 | Normal 下 Ctrl+F/B → PgDn/PgUp（清 Ctrl 后发、与 §2.3 一致） | H | 按 Ctrl+f/b | PgDn/PgUp（无 Ctrl） | Ctrl+PgDn |
| KBD-06 | Normal 下 `/` → Ctrl+F（调用宿主查找），不做 vim 搜索 | H | 按 `/` | Ctrl+F | 输出 / /进搜索状态机 |
| KBD-07 | Normal 下 Enter / Tab 透传真实按键 | H | 按 Enter/Tab | 原样 | 被吞/被替换 |
| KBD-08 | Normal 下 Ctrl/Alt/GUI + 普通键原样透传（如 Ctrl+C、Alt+F） | H | 按住修饰按 c/f | 宿主收到对应组合 | 被 Vim 拦截/清修饰 |
| KBD-09 | Ctrl 走 19 层显式 BASE；Alt/GUI 无层、运行时 get_mods() 发 BASE | S/H | 查实现分层；分别测 | Ctrl 路径显式、Alt/GUI 运行时判断 | 两路混淆/漏一路 |
| KBD-10 | Shift+Esc（仅 Insert）：左 `~`、右 `` ` ``（右 Shift 剥离）；用 QMK 原生组合键码 | H | 见 ESC-23 | 与 ESC-23 一致 | 同 ESC-23 |
| KBD-11 | Esc 切换语义（Insert↔Normal）+ 3s 窗口 | H | 见 ESC-01～ESC-04 | 与 §1.1 一致 | 同 ESC |
| KBD-12 | 右 Shift（仅 vim 开启）与左 Shift 完全一致；另有右 Shift+数字→F 区 | H | 见 RSH | 与 RSH 一致 | 同 RSH |
| KBD-13 | h/j/k/l 例外按有无物理方向键分支（承接报告声明） | S/H | 见 NRM-20 | 与声明分支一致 | 同 NRM-20 |
| KBD-14 | Normal 直接绑定不吞修饰：Ctrl+Backspace 等组合仍按 BASE 语义 | H | 按住 Ctrl 按 Backspace | Ctrl+←？按 README：修饰组合透传 BASE 值（Backspace 是绑定例外？）以规格为准 | 修饰被清/绑定覆盖组合 |

> KBD-14 的期望以 README §2.1/§3.4.2 的实际文本为准：h/j/k/l 之外的直接绑定键在修饰按下时按 BASE 值透传；若 README 未写，则不测该组合。

### 1.3.14 鼠标模式速查（MQS，权威见第三章）

**依据**：README §3.4.1（速查摘要）。本章只测「摘要与第三章一致」，行为细节在第三章测。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| MQS-01 | 底排 Alt 位短按（<200ms）进出鼠标模式 | H | 见 MSI | 与 MSI 一致 | 同 MSI |
| MQS-02 | h/j/k/l → 指针；原生 ↑/↓ → 滚轮 | H | 见 MSK | 与 MSK 一致 | 同 MSK |
| MQS-03 | Shift+J/K → 滚轮下/上 | H | 见 MSW | 与 MSW 一致 | 同 MSW |
| MQS-04 | Space 短按单击、长按拖动；Enter 右键 | H | 见 MSK | 与 MSK 一致 | 同 MSK |
| MQS-05 | Shift 不退出；Ctrl/Alt/Gui 按下即退出；其它键立即退出并重识别 | H | 见 MSQ | 与 MSQ 一致 | 同 MSQ |
| MQS-06 | 第四章摘要与第三章权威定义无矛盾 | S | 对照两处文本 | 一致 | 摘要与权威冲突 |

### 1.3.15 不提供的功能（NOP）

**依据**：README §3.4.4。**原则**：键盘看不见屏幕，凡需读文本的命令都不做；不假装支持（不做半成品状态机）。
**测试口径**：验证「不做」——按键不产生半成品/不崩溃/不错误拦截；不是测「实现了但行为不对」。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| NOP-01 | 文本对象 `iw/aw/i"` 不提供 | H | Normal 按 i、w（i 是插入命令，不是文本对象） | 无文本对象状态机；i 正常进 Insert | 进入半成品文本对象状态 |
| NOP-02 | 搜索/查找 `? n N f t * # %`、m、反引号/单引号跳转不提供 | H | 逐个按 | 无搜索状态机；按键按各模式规则吞/透传 | 卡在搜索状态/崩溃 |
| NOP-03 | `/` 例外：Normal 下只发 Ctrl+F 呼出宿主查找，不做 vim 搜索 | H | 见 KBD-06 | Ctrl+F | 自建搜索 |
| NOP-04 | 宏/寄存器 `@`、`"` 前缀、Ctrl+R 不提供 | H | 逐个按 | 不进入宏录制/寄存器状态 | 半成品状态机 |
| NOP-05 | 分屏与命令行 `:` 不提供 | H | 按 : | 按白名单外符号吞掉 | 进入命令行状态 |
| NOP-06 | 点重复 `.` 不提供（需录制整条修改） | H | Normal 按 . | 吞掉/不重复 | 半成品点重复 |
| NOP-07 | 替换模式 R、段落移动 {}、屏幕行 gj/gk/gJ 不提供 | H | 逐个按 | 不进入替换模式/不崩溃 | 半成品状态 |
| NOP-08 | `gJ` 不保证不误触（Shift+j 先激活 SHIFT 层） | H | 按 Shift+j | 走 SHIFT 层的 J（合并行），不是 gJ | 进 g 前缀 |
| NOP-09 | 其余非 vim 键码一律原样透传；NORMAL 吞掉的字母/符号是例外 | H | 按 F 区/媒体键/原厂键 | 透传；白名单外字母仍吞 | 全吞/全透传 |
| NOP-10 | 执行层禁用阻塞式 wait_ms；仅键盘层保命流程（bootloader）例外 | S | grep 见 T0-05 | 发键路径 0 处 | 发键路径有 wait_ms |

---

# 二、fn 层规范

> 覆盖 README 二.0（底排约定）、二.1（基础规则）、二.2（硬件前提）、二.3（键位）、二.4（处理顺序）、二.5（与其他模块的关系）。
> **通用性**：底排约定按「逻辑位置」测；每个键盘的底排实际键位、是否满足约定，由承接报告映射后声明。

## 2.0 底排约定（FNR）

**依据**：README 二.0。Space 右侧非方向键从左到右：Alt、Fn、Menu、Ctrl；Menu 仅 4 键位时存在、Ctrl 当 ≥3 键位；「Alt 位」是逻辑位置（Win→KC_RALT，Mac→KC_RCMD）；鼠标入口固定在 Alt 位；统计只算 Space 右侧非方向键。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| FNR-01 | 底排逻辑顺序：Space 右侧非方向键从左到右 = Alt、Fn、Menu、Ctrl | S/D | 按承接报告列出键盘底排物理键，对照逻辑顺序 | 逻辑位与物理位映射正确；Menu/Ctrl 按数量存在 | 映射错位（Alt/Fn 互换） |
| FNR-02 | 2/3/4 键位的映射表：2→Alt,Fn；3→Alt,Fn,Ctrl；4→Alt,Fn,Menu,Ctrl | S | 按键盘右侧键位数查表 | 与表一致 | 少/多键 |
| FNR-03 | Alt 位 = Win: KC_RALT；Mac: KC_RCMD（MOD_RGUI） | S/H | 按平台查 BASE 的 Alt 位键码；按该键看报告 | 平台对应码；不跨平台混用 | Win 发 RCmd / Mac 发 RAlt |
| FNR-04 | 鼠标入口固定在 Alt 位：短按 <200ms 进出、长按 ≥200ms 当修饰键 | S/H | 见 MSI | 与第三章一致 | 入口错位 |
| FNR-05 | 统计口径：只算 Space 右侧非方向键；方向键不动；右 Shift 不计入；左 Alt 不受影响 | S | 按定义统计键盘底排 | 口径正确 | 把方向键算入/把左 Alt 算入 |
| FNR-06 | 底排不满足约定的键盘：先对齐逻辑键位（承接报告声明替代键） | S/P | 查承接报告「硬件差异」节 | 有替代映射；不假装符合 | 无声明直接用物理键名 |

## 2.1 基础规则（FNB）

**依据**：README 二.1。规则 1：FN 层沿用原厂 keymap、不重新定义不拦截；规则 2：只有 3 组强制覆盖（音量/亮度/VIM_TOGGLE）；规则 3：原厂没有、本项目也做不到的不做也不假装做。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| FNB-01 | 规则 1：FN 层直接沿用原厂 keymap，本项目不重新定义、不拦截原厂已有键 | S/H | 对比原厂 Fn 层与 vim 版 Fn 层 | 除 3 组强制覆盖外完全一致 | 多改/漏改原厂键 |
| FNB-02 | 规则 2：只有强制覆盖 3 组由本项目接管（音量/亮度/VIM_TOGGLE） | S/H | 逐组测 | 3 组生效；其余原厂行为 | 接管范围扩大 |
| FNB-03 | 规则 3：原厂没有、本项目也做不到的不做也不假装做 | S/H | 对不可达能力（如硬件 Fn 组合）测 | 不声明支持；不产生半成品状态 | 假装支持/半成品 |
| FNB-04 | 原厂已有键不被拦截：F 区、电量、蓝牙/无线、休眠、有线、初始化、Ctrl+Alt+Del、RGB、bootloader | S/H | 逐功能测（按键盘能力表） | 原厂行为不变 | 被 vim 拦截 |
| FNB-05 | 「不做也不假装做」不产生残留：拿不到事件的组合不留层/栈/状态 | H | 按不可达组合后读状态 | 无变化 | 层/栈残留 |

## 2.2 硬件前提（FNH）

**依据**：README 二.2 能力表。**本规范只要求「键盘具备的能力」**；不具备的项标 N/A，不要求实现，但承接报告必须声明。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| FNH-01 | Fn 层：有 Fn 键且固件支持对应层 | S/D | 查键盘 Fn 键/层定义；按 Fn | 有 Fn 键与层 | 无 Fn 键（能力 N/A，需声明） |
| FNH-02 | F1-F12：标准键码即可 | S/H | Fn+1..0/-/= | F1-F12 | 键位缺失（声明偏差） |
| FNH-03 | 音量/亮度：能发媒体键 KC_VOLD/VOLU/BRIU/BRID | S/H | Fn+←/→/↑/↓ | 媒体键、原厂行为 | 键盘无媒体键（N/A） |
| FNH-04 | 电量：无线键盘能读电池电量 | S/D | Fn+Space（或原厂键） | 原厂电量行为 | 无电量能力（N/A） |
| FNH-05 | 蓝牙/无线：三模键盘、厂商固件处理 | S/D | Fn+Q/W/E/R 或原厂键 | 原厂行为 | 单模（N/A） |
| FNH-06 | 初始化：QMK EEPROM reset 可用 | S/D† | Fn+Esc 3s（启用后） | EEPROM reset | 无此功能（N/A） |
| FNH-07 | bootloader：原厂固件自带，本规范不修改不覆盖 | S/D | 查原厂组合；按组合（D† 需恢复步骤） | 原厂 bootloader 可用 | 被 vim 拦截（发布阻断） |
| FNH-08 | 休眠/唤醒：无物理开关、非 USB 有线时才有意义；唤醒键由布局决定 | S/D | 按原厂键 | 原厂行为 | 不适用（N/A） |
| FNH-09 | Fn+T 有线：三模键盘支持切 USB | S/D | 按原厂组合 | 原厂行为 | 单模（N/A） |
| FNH-10 | RGB：键盘有 RGB 灯 | S/D | 查灯/按 RGB 键 | 有灯区 | 无 RGB（N/A，RGB 状态规则可跳过） |
| FNH-11 | 能力表逐项记录「具备 / 不具备（N/A）」，不具备项不要求实现 | P | 查承接报告能力表 | 逐项声明；缺能力有 N/A 理由 | 未声明/假装 |

## 2.3 键位（FNK）

**依据**：README 二.3。**强制覆盖**：Fn+←/→=音量-/音量+、Fn+↑/↓=亮度+/亮度-、Fn+Caps=VIM_TOGGLE。
**沿用原厂**：F 区 1..0/-/=、电量、蓝牙/无线、休眠/唤醒、有线、初始化、Ctrl+Alt+Del、bootloader、RGB。
**实现方式**：在原厂 Fn 层对应物理位置写本项目键码，不改其余格；由 Fn 重解析按物理位置读到。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| FNK-01 | 【强制覆盖】Fn+← / Fn+→ = 音量- / 音量+ | H/D | 按住 Fn 按 ←/→ | 宿主收到音量减/加；原厂映射被覆盖 | 原厂行为/无反应 |
| FNK-02 | 【强制覆盖】Fn+↑ / Fn+↓ = 亮度+ / 亮度- | H/D | 按住 Fn 按 ↑/↓ | 亮度加/减 | 原厂行为 |
| FNK-03 | 【强制覆盖】Fn+Caps = VIM_TOGGLE | H/D | 按住 Fn 按 Caps | 翻转 vim 开关（松 Fn 后切层） | 发 Ctrl/无反应 |
| FNK-04 | 【沿用原厂】F 区：Fn+1..0 = F1..F10；Fn+-/= = F11/F12 | H/D | 逐个按（按键盘 Fn 层实际映射） | 原厂定义的 F 区行为 | 被覆盖/漏键 |
| FNK-05 | 【沿用原厂】电量、蓝牙/无线、休眠/唤醒、有线模式、初始化 | D | 按原厂键（按能力表） | 原厂行为不变 | 被拦截 |
| FNK-06 | 【沿用原厂】Ctrl+Alt+Del 组合 | D | 按原厂组合 | 原厂行为 | 被 vim 拦截 |
| FNK-07 | 【沿用原厂】bootloader 组合键 | D† | 按原厂组合（记录恢复步骤） | 进入 bootloader | 被拦截（发布阻断） |
| FNK-08 | 【沿用原厂】RGB 键（RGB_MOD 等）由键盘定义 | D | 按原厂 RGB 键 | 原厂灯光行为 | 被拦截 |
| FNK-09 | 实现方式：原厂 Fn 层对应物理位置写本项目键码，其余格不改 | S | diff 原厂 Fn 层与本项目 Fn 层 | 只有强制覆盖格变化 | 大改/重写整层 |
| FNK-10 | 强制覆盖优先级：即使原厂另有映射，也以本项目为准 | S/H | 找到原厂冲突格，测 | 本项目生效 | 原厂生效 |
| FNK-11 | 覆盖后的键码走 Fn 重解析（物理位置读取），不被 vim 层挡住 | S/H | 在 Normal/Visual 下按 Fn+音量 | 仍生效（LAY-30） | 只在 Insert 生效 |
| FNK-12 | Fn+Caps 可达性按键盘声明：可达→必须实现；不可达→记录限制+替代入口，标 CONDITIONAL/BLOCKED、不计 PASS | P/D | 查承接报告可达性结论 | 可达/不可达结论明确；未闭环不计 PASS | 不可达却判 PASS |

## 2.4 处理顺序（FNO）

**依据**：README 二.4。优先级：0 bootloader（不介入）→ 1 强制覆盖 → 2 原厂其余键（不拦截）→ 3 vim 逻辑。
**落地**：第 1、2 步由「Fn 按住重解析」统一实现，排在 vim 逻辑前、bootloader 判断后。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| FNO-01 | 优先级 0：bootloader 键位最高、本规范完全不介入 | S/D† | 查代码顺序；按原厂组合 | 最先判断、不被任何逻辑拦截 | vim 逻辑先跑 |
| FNO-02 | 优先级 1：强制覆盖（音量/亮度/VIM_TOGGLE） | H/D | 见 FNK-01..03 | 第 1 步生效 | 被后续步骤覆盖 |
| FNO-03 | 优先级 2：原厂其余键不拦截 | H/D | 见 FNB-04 | 原厂行为 | 被拦截 |
| FNO-04 | 优先级 3：vim 逻辑只在 vim 开启时接管模式内按键 | H | 关 vim 后按 vim 键 | 不拦截；按原厂/BASE | 仍拦截 |
| FNO-05 | 第 1、2 步由 §2.0.0 Fn 重解析统一实现 | S | 查代码：Fn 段位置 | 一个 Fn 段覆盖 1/2 步 | 分散多处逻辑 |
| FNO-06 | Fn 段排在 vim 逻辑之前、bootloader 判断之后 | S | 读 `process_record_user` 顺序 | 顺序正确 | 顺序错（vim 先吃键） |
| FNO-07 | 原厂没有、本项目拿不到的组合不做也不假装做 | S/H | 见 FNB-03 | 不声明支持 | 假装 |
| FNO-08 | 处理顺序可观察：同一物理键按住 Fn 走 Fn 层、不按住走 vim 层 | H | 同一键两种状态对比 | 行为不同且正确 | 一律走同一层 |

## 2.5 与其他模块的关系（FNX）

**依据**：README 二.5。vim 执行层不处理 Fn 层按键；Fn+Caps=VIM_TOGGLE；RGB 键由键盘定义；Fn 层无鼠标键；**bootloader 高于一切**；Fn+Esc 3s EEPROM reset 与 bootloader 是两件事。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| FNX-01 | vim 执行层：Fn 层按键不经过 vim 执行层 | S/H | Fn+字母 看 glue 是否收到 | 不经过；无 VIM_* 执行 | 被 glue 当命令 |
| FNX-02 | Caps：Fn+Caps = VIM_TOGGLE（不是 Caps=Ctrl 分支） | H | 见 CAP-10 | 开关 vim；不发 Ctrl | 发 Ctrl |
| FNX-03 | RGB：Fn 层 RGB 键由键盘定义 | D | 见 FNK-08 | 原厂行为 | 被改 |
| FNX-04 | 鼠标：Fn 层无鼠标键 | S | 查 Fn 层键码 | 无鼠标动作 | 混入鼠标键 |
| FNX-05 | bootloader 键位强制保留：不修改、不覆盖、不拦截；优先级高于一切 vim/自定义 | S/D† | 见 FNK-07 | 可用 | 被拦（发布阻断） |
| FNX-06 | Fn+Esc 3s 的 EEPROM reset 与 bootloader 是两件事、不混淆 | D† | 分别执行 | 各自触发对应行为 | 混同/误触发 |
| FNX-07 | Fn 层按键不改变 vim 状态（开关/层/count/pending/灯） | H | Fn+音量/亮度后读状态 | 不变 | 切层/count 变 |

---

# 三、鼠标模式

> 覆盖 README 三.1（进出）、三.2（键位）、三.3（滚轮）、三.4（退出规则）。
> 鼠标模式是**独立模式层**（31），与 Insert/Normal/Visual 并列；**唯一记住「从哪来」的模式**，退出时 `layer_move` 切回。

## 3.1 进出（MSI）

**依据**：README 三.1。底排 Alt 位按下先不发键、只记时间戳；`matrix_scan_user`（或 defer_exec）周期检查 ≥200ms 补发修饰键按下；<200ms 抬起判定为短按、切换鼠标模式；长按当修饰键。
**这是全文唯一需要周期检查的地方**（鼠标 Space 的长按拖动不需要周期检查）。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| MSI-01 | 底排 Alt 位按下时先不发键、只记时间戳与「已按下」 | H | 按下 Alt 位，注入后立刻读报告 | `[]`；状态=已按下；时间戳记录 | 按下就发 RAlt/RCmd |
| MSI-02 | 周期检查：超过 200ms 补发修饰键按下 | H | 按住 Alt 位推进 201ms | 补发平台修饰键（Win: RAlt / Mac: RCmd）按下；不再判短按 | 不补发/补发错平台 |
| MSI-03 | 短按（<200ms）：抬起时切换鼠标模式、不输出键 | H | 按下 Alt 位 100ms 后抬起 | `[]`；进/出鼠标；灯青 | 发修饰键；不切换 |
| MSI-04 | 长按（≥200ms）：当修饰键；抬起释放、不切换 | H | 按住 Alt 位 300ms 再抬 | 补发修饰按下/抬起；不进鼠标 | 进鼠标/卡修饰 |
| MSI-05 | 这是全文唯一周期检查点 | S | 检查 `matrix_scan_user`/defer 只用于 Alt 位 200ms | 无其它周期逻辑 | 其它功能用周期钩子 |
| MSI-06 | 鼠标 Space 长按拖动不需要周期检查 | S | 查 Space 实现 | 按下即左键、松开释放 | 用周期检查 |
| MSI-07 | 两次短按进出循环正确 | H | 短按进、短按出 | 进入前模式恢复；灯色恢复 | 回 BASE/错层 |
| MSI-08 | 退出：`layer_move(进入前记录的层)` | H | 从各模式进入后退出 | 回原模式 | 回 BASE/停 31 |
| MSI-09 | Alt 位的 press 不参与「修饰键按下即退出」规则 | S/H | 鼠标内按 Alt 位 | 不立即退出；走 200ms 判定 | 按下即退出 |
| MSI-10 | 进入前记录当前层（含 Visual/VLINE 层级） | H | 从 Visual 进鼠标退出 | 回 25；从 VLINE 回 28 | 全回 16 |
| MSI-11 | 短按切换时若正按住鼠标键/指针，先松开再切 | H | 按住鼠标左键/指针时短按退出 | 先发对应 release；无卡键 | 卡键 |
| MSI-12 | 长按补发的修饰键不得破坏鼠标模式（仍在 31） | H | 长按后继续移动鼠标 | 仍 31；修饰可用 | 退出鼠标/层错 |
| MSI-13 | 短按判定与长按判定互斥（200ms 边界两侧） | H | 199ms/200ms/201ms | 199 短按；200/201 长按 | 边界判反 |

## 3.2 键位（MSK）

**依据**：README 三.2。`h/j/k/l`→指针 左/下/上/右（KC_MS_*）；`↑/↓`→滚轮上/下；Shift+J/K→滚轮下/上；Space→左键（短按单击、长按拖动）；Enter→右键。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| MSK-01 | `h/j/k/l` → 指针 左/下/上/右（KC_MS_*） | S/H | 查 31 层键码；逐个按 | KC_MS_LEFT/DOWN/UP/RIGHT | 发方向键/键盘字符 |
| MSK-02 | `↑/↓` → 滚轮上/下 | S/H | 按 ↑/↓ | KC_MS_WH_UP/DOWN（或等价滚轮） | 指针移动/滚动反向 |
| MSK-03 | Shift+J → 滚轮向下；Shift+K → 滚轮向上 | H | 按住 Shift 按 J/K | 滚轮动作 | 指针/无反应 |
| MSK-04 | Space → 左键：短按单击、长按（≥200ms）拖动 | H | 短按 Space；按住 300ms 移动再松 | 短按：左键按下+抬起；长按：按下保持、松开释放 | 单击变拖动/拖动变单击 |
| MSK-05 | Enter → 右键 | H | 按 Enter | 右键按下+抬起 | 左键/无 |
| MSK-06 | 指针按住可连续移动（按住 h 持续左移） | H/D | 按住 h 500ms | 持续移动（宿主连发） | 只移一格 |
| MSK-07 | 鼠标层非法键不存在「吞掉」：非鼠标键触发退出规则 | H | 按字母 a | 退出鼠标 + 重识别 | 吞掉 |
| MSK-08 | 鼠标层无未列键（中键/水平滚轮等）不实现 | S | 查 31 层 | 无未列动作 | 多出功能 |
| MSK-09 | 31 层矩阵与 §三.2 表一致 | S | 导出对照 | 完全一致 | 漏/多键 |
| MSK-10 | 鼠标动作在按住修饰时清修饰（Shift 除外，滚轮判断用） | H | 按住 Ctrl 按 h | 指针左移（无 Ctrl） | Ctrl+指针（宿主行为异常） |

## 3.3 滚轮（MSW）

**依据**：README 三.3。收到 J/K 时读 `get_mods() & MOD_MASK_SFT`：有 Shift → 滚轮、没有 → 指针；修饰键不吞；影子不参与；左右 Shift 都算。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| MSW-01 | J/K 运行时读 `get_mods() & MOD_MASK_SFT` | S/H | 查代码；Shift+J/K | 有 Shift→滚轮；无→指针 | 固定滚轮/固定指针 |
| MSW-02 | 修饰键不吞，`get_mods()` 能读到（不需要影子） | S/H | 单按 Shift 再看状态 | get_mods 有 Shift；影不影响 | 影子参与判断 |
| MSW-03 | 影子只在 vim 关闭/异常路径兜底，不参与鼠标 Shift 判断 | S | 查实现 | 无影子分支 | 用影子判 |
| MSW-04 | 左右 Shift 都算（不区分左右） | H | 左/右 Shift+J | 都滚轮 | 只认左 |
| MSW-05 | 滚轮与指针不叠加：一次按键只发一种 | H | Shift+J 看帧 | 只有滚轮，无指针 | 两种都发 |
| MSW-06 | 滚轮不需要周期检查（每次按键一份动作） | S | 查实现 | 按键内同步完成 | 周期逻辑 |
| MSW-07 | 滚轮方向正确（Shift+J 下、Shift+K 上） | H/D | 实测滚动方向 | 下/上 | 反向 |
| MSW-08 | 松开 Shift 后 J/K 回指针，不残留滚轮态 | H | Shift+J 后松 Shift 按 J | 指针 | 残留滚轮 |

## 3.4 退出规则（MSQ）

**依据**：README 三.4。左/右 Shift 不退出；Ctrl/Alt/Gui 按下即退出（松开所有鼠标键/指针/滚轮、回原模式、重识别该修饰键）；其它任意键立即退出（同上、重识别该键码）。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| MSQ-01 | 左/右 Shift → 不退出（正常发宿主，供 Shift+J/K） | H | 鼠标内按/松左右 Shift | 仍 31；Shift 发宿主 | 退出/吞 Shift |
| MSQ-02 | Ctrl/Alt/Gui → 按下即退出：松开所有鼠标键/指针/滚轮、回原模式、重识别该修饰键 | H | 鼠标内按 Ctrl/Alt/Gui | 先释放所有按下、回原模式、修饰键重识别后发给宿主 | 卡键/修饰丢失/不退出 |
| MSQ-03 | 其它任意键 → 立即退出：释放所有按下、回原模式、重识别该键码 | H | 鼠标内按 a/j/F5 | 退出；a 按原模式语义处理（如 Insert 输入 a）；j 按 Normal 移动 | 键被吃掉/退出后没重识别 |
| MSQ-04 | 「重新识别该键码」必须在退出动作里做（不能只退出） | S/H | 见 MSQ-03 | 键生效 | 键丢失 |
| MSQ-05 | 退出时松开所有按下的鼠标键/指针/滚轮（含多个同时） | H | 同时按住左键+指针+滚轮后退出 | 全部 release | 卡键 |
| MSQ-06 | 从 Insert 进鼠标再退出：Esc 重识别为 Insert 规则（回 Normal、零帧） | H | Insert→鼠标→Esc | 回 Normal、零帧 | 回 Insert/发 Esc |
| MSQ-07 | 从 Normal 进鼠标再退出 Esc：Normal 空闲 → 真 Esc + 进 Insert + 开窗 | H | Normal→鼠标→Esc | 与 ESC-04 一致 | 零帧/不回 Insert |
| MSQ-08 | 从 Visual 进鼠标再退出 Esc：退选区回 16 + 1 Esc | H | Visual→鼠标→Esc | 与 ESC-05 一致 | 回 25/0 次 |
| MSQ-09 | 从 VLINE 进鼠标再退出 Esc：回 16 + 1 Esc | H | VLINE→鼠标→Esc | 与 ESC-06 一致 | 回 28 |
| MSQ-10 | 31 的 Esc 不写 VIM_ESC（按第三章退出规则，不是 §1.1 三分支） | S | 查 31 层 Esc 格 | 无 VIM_ESC（或走退出分支） | Esc 直接按 §1.1 |
| MSQ-11 | 短按 Alt 位退出：无额外键、回原模式 | H | 鼠标内短按 Alt 位 | `[]`；回原模式 | 发键/错层 |
| MSQ-12 | 退出后状态清理：count/pending/修饰层/鼠标键全清 | H | 退出后读状态 | 干净 | 残留 |

---

# 四、技术设计

> 覆盖 README §4.1（成对发键）、§4.2（消费栈）、§4.3（修饰影子）、§4.4（无队列/两个上限）、§4.5（归一化）、§4.5a（发键接口/配置头）、§4.5b（执行表）、§4.6（键码表）、§4.7（多行 Shift 选择）。
> 本章是「实现必须满足的内部约束」；上层行为测试见一～三章。

## 4.1 成对发键（EM）

**依据**：README §4.1。一条命令 = 一串按键动作，每个动作 press 立即、release 紧跟；被消费的 press 进栈；无队列；命令只在 press 执行一次；发键前清物理修饰（方向键例外）；单报告和弦。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| EM-01 | 成对发键：每个动作 press 立即、release 紧跟 | H | 任一命令逐帧看 | 每键都有配套按下/抬起；无中间停顿 | 只按不抬/只抬不按 |
| EM-02 | 被消费的 press 进消费栈；release 到来抵消、不发宿主 | H/S | 按被吞键后读栈；看报告 | 栈项存在；松开不出键 | 孤儿 release/栈空 |
| EM-03 | 没有队列：不积压、不延迟、无后台排空 | S/H | 快速连发命令；查是否有队列结构 | 同步发完即止；无后台任务 | 队列溢出/延迟 |
| EM-04 | 命令只在 press 执行一次；release 只做出栈匹配、绝不重复执行 | H | 按住某命令键 1s 再松 | 命令只执行一次 | 松开再执行（> 多缩进） |
| EM-05 | 发键前 `del_mods(get_mods())` 清全部物理修饰（Ctrl/Shift/Alt/GUI），发完恢复 | H | 按住 Ctrl 执行 dd；按住 Shift 执行 dd | 报告无 Ctrl/Shift；发完修饰恢复 | Ctrl+X→Ctrl+Shift+X 等 |
| EM-06 | 例外：归一化方向键保留 Ctrl/Alt/GUI、只清 Shift | H | 按住 Ctrl 按 → / j | Ctrl+←（无 Shift） | Ctrl 被清 |
| EM-07 | 发完恢复修饰：命令结束后用户仍按着的修饰继续生效 | H | 按住 Shift 执行命令后输入字母 | 大写仍生效 | 修饰丢失 |
| EM-08 | 单报告和弦：修饰+键合并为一份报告 | H | 发 `~`/`Shift+End` 等 | 一份报告含 mods+key | 拆两份报告 |
| EM-09 | 修饰键不吞：修饰键按下/松开都交给 QMK | S/H | 单按 Shift/Ctrl | 正常发宿主；get_mods 可读 | 吞掉导致全失效 |
| EM-10 | 连续同一键用 key_n，中间有完整一按一抬 | H | 3x/3dd 等 | 每次完整按抬 | 合并/丢抬 |
| EM-11 | 无后台排空：命令发完立刻返回、不占 matrix_scan | S | 查实现 | 同步返回 | 排空任务 |
| EM-12 | 成对发键与消费栈配合：被吞 press 压栈、release 出栈 | S/H | 见 EM-02 | 一致 | 脱节 |
| EM-13 | 「p 多 v」回归：快速连发带 Shift 的粘贴组合不产生多余字符 | H/D | 连发 p 10 次 | 每次一份 Ctrl+V、无多余 v | 多字符/漏键 |

## 4.2 消费栈（CS）

**依据**：README §4.2。按下被吞 → 物理位置压栈（可带层键码/释放动作）；松开 → 同位置命中出栈、未命中放行；匹配只用物理位置；不能开 STRICT_LAYER_RELEASE、不用 process_record_nocache；深度 8 足够；满时不再压入。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| CS-01 | 问题成立：只吞按下不吞松开 → 孤儿 release/卡键（负向演示） | H | 构造只吞按下的实现副本 | 宿主收到孤儿抬起（证明测试能发现） | 测试发现不了（空转） |
| CS-02 | 按下被吞 → 物理位置压栈（可带按下时层键码/释放动作） | S/H | 按多个被吞键后读栈 | 按顺序压入；项含物理位置 | 按键码压栈/漏项 |
| CS-03 | 松开命中：出栈、执行释放动作、本次松开不发宿主 | H | 松开被吞键 | 不出键；栈减一 | 漏 release |
| CS-04 | 松开未命中：正常交给键盘 | H | 注入无对应按下的 release | 按原生放行、不崩 | 吞掉导致卡键 |
| CS-05 | 匹配只用物理位置（切层后松键仍命中） | H | 按下在 L16、切到 L21 后松开同一物理键 | 命中、不泄漏 | 按键码匹配失败 |
| CS-06 | 栈项层键码只作释放动作参数，不参与匹配 | S | 查实现 | 匹配键 = 物理位置 | 层键码参与比较 |
| CS-07 | 释放动作：Fn 层 MO/LT/TO 出栈执行 layer_off/恢复 | H | 按住 Fn 层键（有此类键的键盘） | 松开正确释放层 | 层卡住 |
| CS-08 | 自定义/量子码出栈时把 release 转发给 process_record_quantum | H | Fn 层自定义键按下/松开 | 两事件都转发 | 只转发按下 |
| CS-09 | 普通被吞键与基础键释放动作为空（松开只吞） | S | 查栈项分类 | CONSUMED_PLAIN 空动作 | 多余动作 |
| CS-10 | 不能开 STRICT_LAYER_RELEASE、不能用 process_record_nocache | S | grep 配置/代码 | 均未出现 | 出现（解析用错层） |
| CS-11 | 深度 8 足够：同时按住 8 个被吞键 | H | 按 8 键再逐个松 | 全部成对；第 9 个满时不再压入 | 溢出/错乱 |
| CS-12 | 清单满时不再压入：宁可多放行一个松开、不挤掉有效项 | H | 构造满栈后按第 9 键 | 有效项不丢；第 9 键松开放行 | 挤掉旧项 |
| CS-13 | 用栈（LIFO）而不是查表；乱序松开也正确 | H | 先按 A 后按 B，先松 A 再松 B | 都能命中（栈按位置查找） | 只能后按先松 |
| CS-14 | 无孤儿 release 总检查 | H | 全用例跑完扫报告 | 无只抬不按 | 有孤儿 |

## 4.3 修饰影子（SH）

**依据**：README §4.3。影子 = 物理按压记录（与系统 mod 状态无关）；**主判断用 get_mods()**；影子只在 ①vim 关闭/异常路径 ②调试测试；更新时机在 process_record_user 入口按物理位置；LM 层修饰也置位；两者不一致以 get_mods() 为准。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| SH-01 | 影子 = 物理按压记录，与系统 mod 状态无关 | S | 查实现/数据结构 | 记录物理位置/修饰位，不读系统 mod | 与系统 mod 混用 |
| SH-02 | 本项目不吞修饰键，主判断一律 get_mods() | S/H | 查主要判断点；测 d$/大写 D/滚轮 | 全部读 get_mods() | 主要判断读影子 |
| SH-03 | 影子只在两类兜底：vim 关闭/异常路径；调试与测试 | S | 查影子使用点 | 只在兜底/测试 | 影子上主路径 |
| SH-04 | 更新时机：process_record_user 入口按 record->event.key 判物理修饰键 | S | 查代码位置 | 入口处更新 | 漏更新/延迟 |
| SH-05 | 物理修饰键（左右 Ctrl/Shift/Alt/GUI 共 8 个）按下置位、松开清位 | H | 逐个按/松后读影子 | 8 位正确 | 漏位/反位 |
| SH-06 | LM(层,修饰) 也置位（它真的按住修饰键） | S/H | 按 LM 键后读影子 | 对应位置位 | 不置位 |
| SH-07 | 修饰键不吞：get_mods() 与影子应一致；不一致以 get_mods() 为准 | S/H | 构造不一致（vim 关闭路径） | 判断以 get_mods 为准 | 用影子覆盖真实状态 |
| SH-08 | 不假设右 Shift 被吞（不做「补左 Shift」懒发送） | S | grep 无懒发送逻辑 | 无补发 | 补左 Shift |
| SH-09 | Caps 组合用 caps_down，不用影子 | S | 查 Caps 判断 | 用 caps_down | 读影子 |
| SH-10 | Shift+Esc 走 QMK 原生组合键码，不读影子、不做快照 | S | 查 Esc 实现 | 原生组合码 | 影子快照 |
| SH-11 | 影子不得成为「修饰键被吞」的借口 | S/P | 审阅设计/实现 | 无此类依赖 | 用影子解释吞键 |

## 4.4 无队列与两个上限（NQ）

**依据**：README §4.4。没有 emit 队列；上限只有两个：REC_MAX=64（计数插入录制文本）与 256 个按键动作（单条命令软上限）；互不替代。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| NQ-01 | 没有 emit 队列：无队列容量、无溢出策略 | S | 查实现 | 无队列结构 | 有队列/溢出策略 |
| NQ-02 | 一条命令键数由命令本身决定，同步发完即止 | S/H | 9dd 等 | 同步发完、无延迟 | 积压 |
| NQ-03 | 上限一：REC_MAX=64（计数插入录制文本） | S/H | 见 INS-16 | 64 边界正确 | 32/65 |
| NQ-04 | 上限二：单条命令 256 个按键动作软上限 | S/H | 见 VSL-17 | 到上限不丢键错乱 | 报错/崩溃 |
| NQ-05 | 两上限互不替代：REC_MAX 管录制文本长度、256 管一条命令动作数 | S | 查实现 | 两个独立常量 | 合并成一个 |
| NQ-06 | 到达 256 的行为是「不再扩展」而非「报错/清栈」 | H | VLINE 大范围扩选 | 停在 256、状态保留 | 报错/清栈 |
| NQ-07 | 9dd/9>> 等最大常规命令远小于 256 | H | 9dd 数动作 | < 256 | 被上限拦 |
| NQ-08 | 上限是保护值不是队列；无「排空」动作 | S | 查实现 | 无排空 | 排队 |

## 4.5 归一化（NM）

**依据**：README §4.5。`KC_LEFT/KC_H`→VIM_H、DOWN/J→J、UP/K→K、RGHT/L→L；无 count 原样发、有 count 按 count 重复；归一化不是反解；方向键保留 Ctrl/Alt/GUI 只清 Shift；操作符层方向键或原键都能当目标；x/X 不归一化。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| NM-01 | 四条映射：LEFT/H→VIM_H、DOWN/J→VIM_J、UP/K→VIM_K、RGHT/L→VIM_L | S/H | 查归一化表；按层映射方向/直接方向键 | 两来源都归一化到同一内部码 | 只认一边 |
| NM-02 | 没有 count → 原样发宿主方向键（原生连发、手感不变） | H | 按 h、→ | 方向键；按住连发 | 发一次/不连发 |
| NM-03 | 有 count → 按 count 重复 N 次 | H | 3j、3↓ | N 次 | 1 次 |
| NM-04 | 方向键保留物理 Ctrl/Alt/GUI、只清 Shift；有 count 重复时同样保留 | H | 按住 Ctrl 按 →/3→ | Ctrl+← ×N（无 Shift） | Ctrl 丢失/Shift 残留 |
| NM-05 | 操作符层收到方向键或原键都能当目标（dl 与 d→ 等价） | H | 按 dl 与 d→ 对比 | 序列一致 | 不识别方向键 |
| NM-06 | x/X 不做归一化：VIM_X/VIM_X_UPPER 交 glue（3x 才重复） | S/H | 查 x 实现；3x | 专用码；Delete×3 | 映射原生码（3x 失效） |
| NM-07 | 归一化只用于方向键四族，不影响其它键 | S | 查归一化表 | 仅四族 | 其它键被改 |
| NM-08 | 方向键不是透传键：消费 count 并按 count 重复 | H | 见 EXE-08 | 一致 | 当透传 |
| NM-09 | VIM_H/J/K/L 是 glue 内部码、不由层产出 | S | 查层矩阵 | 层里无 VIM_H 等 | 层直接产出 |
| NM-10 | Shift+方向键不误入归一化（Shift 已按着时由 SHIFT 层处理） | H | Shift+↓ 在 Normal | 走 SHIFT 层（如下一行行首） | 被归一化成纯 ↓ |

## 4.6 发键接口与配置头（API/CFG）

**依据**：README §4.5a。8 个发键接口；每个函数内部先 clear_mods、发完 restore；clear_mods 只清用户物理修饰；单报告和弦走 chord；连续同键用 key_n；mod_on/off；配置头 18 字段两两不同、层号 0-31、运行期状态不进配置头。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| API-01 | 8 个接口齐全：key/key_n/chord/seq/mod_on/mod_off/clear_mods/restore_mods | S | 查头文件/实现 | 全部存在且签名一致 | 缺接口 |
| API-02 | 每个函数内部先 clear_mods、发完 restore，调用方不用管 | S/H | 抽查调用点 | 无调用方手工清/恢复 | 调用方重复清 |
| API-03 | clear_mods 只清「用户物理按着的修饰」，不动 emit 自己 mod_on 按住的修饰 | H | mod_on(Shift) 后发键看 Shift | 保留 mod_on 的 Shift | 把 mod_on 也清 |
| API-04 | 单报告和弦走 chord()，不拆两份报告 | H | 见 EM-08 | 一份报告 | 两份 |
| API-05 | 连续发同一键用 key_n()，中间有完整按抬 | H | 见 EM-10 | 完整 | 合并 |
| API-06 | mod_on/mod_off 状态正确：后续发键保留该修饰 | H | mod_on(Shift) 发 End、mod_off | 保持 Shift 到 off | 提前丢/不丢 |
| API-07 | seq() 按顺序发、不重排 | H | 给一串键看顺序 | 完全按序 | 重排/乱序 |
| API-08 | 多行 Shift 选择可用 mod_on/off 或逐次和弦；都不靠物理 Shift | H | 6dd 两种实现 | 等效正确 | 依赖物理 Shift |
| API-09 | 「p 多 v」回归（见 EM-13） | H/D | 见 EM-13 | 无多余字符 | 多字符 |
| CFG-01 | 配置头 18 字段齐全且与 §2.0.0 表一致 | S | 查结构体逐字段 | 18 个字段、顺序/注释一致 | 缺字段 |
| CFG-02 | 所有字段值两两不同（编译期 _Static_assert 或启动检查） | B | 负向编译见 LAY-04 | 编译失败/启动报错 | 不检查 |
| CFG-03 | 层号范围 0-31（LAYER_STATE_32BIT） | S | 查类型/配置 | 0-31 | 超界 |
| CFG-04 | 修饰层 layer_on/off 手动（LM 4 位装不下 17/18/19/26/29） | S | 见 LAY-10 | 手动 | LM |
| CFG-05 | 鼠标 Shift 滚轮不走层：mouse_layer 内读 get_mods | S | 见 MSW | 无额外层 | 多出层 |
| CFG-06 | 运行期状态（vim_enabled/caps_down/count/last_yank_kind/vim_indent_dir/栈）不进配置头 | S | 查配置结构体 | 只有层号 | 混入状态 |
| CFG-07 | 配置头字段与实际 keymap 层号一致（启动/编译检查） | B/S | 负向改字段 | 报错 | 不校验 |
| CFG-08 | 层号不写死：所有层判定走配置字段 | S | grep 裸层号 | 见 LAY-02 | 裸层号 |

## 4.7 执行表（ET）

**依据**：README §4.5b。**总规则 1**：优先拆两个键码（VIM_DOLLAR/VIM_VIS_DOL）；操作符大写码允许按模式分支。
**总规则 2**：可视移动一律用 VIM_VIS_* 专用键码（否则 count 不生效）。
**公共前提**：N=count（默认 1）；`↓/↑`=按下/松开；发键前清物理修饰（方向键例外）；`Home,Home` 连写两次（到首个非空白、再到列 0）。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| ET-01 | `VIM_I/A/O`：I 不发键；A→→；O→End,Shift+Enter | H | 逐码触发看帧 | 与表一致；O 下方新行 | 少键/顺序错 |
| ET-02 | `VIM_P`：字符级→→,Ctrl+V；行级→End,→,Shift+Enter,Ctrl+V | H | 两种 last_yank_kind 各测 | 与表一致 | 定位错 |
| ET-03 | `VIM_U`：Ctrl+Z×N | H | 按 u、3u | Ctrl+Z N 次 | 1 次 |
| ET-04 | `VIM_S`：Shift+→×N,Ctrl+X 进 Insert | H | 按 s、3s | 与表一致 | 少删/不回 Insert |
| ET-05 | `VIM_X/X_UPPER`：Delete×N / Backspace×N（发前清 Shift） | H | 按 x/3x/X/3X | 与表一致 | 前进删除/1 次 |
| ET-06 | `VIM_W/B/E`：Ctrl+→/←/→ ×N | H | 逐码 | 与表一致 | 方向错 |
| ET-07 | `VIM_0`：Home,Home；`VIM_DOWN_HOME`：↓,Home | H | 按 0、Shift+= | 与表一致 | 只一次 Home/顺序反 |
| ET-08 | `VIM_DOLLAR`：End；`VIM_CARET`：Home | H | Shift+4/Shift+6 | 与表一致 | 错键 |
| ET-09 | `VIM_ESC`：无固定序列（按 §1.1 判定；Visual 补 1 Esc）；`VIM_PASSTHRU`：不发键、回原模式重解析；`VIM_1..9`：零帧只记 count | S/H | 逐码 | 与表一致 | 发固定序列/1..9 发键 |
| ET-10 | `VIM_D_UPPER` 字符级：Shift+End,Ctrl+X（D=删到行尾） | H | Normal 按 D；Visual Shift+d | 与表一致 | 先 Home 塌选区 |
| ET-11 | `VIM_D_UPPER` 行选：DOWN 先 Shift+→ 再 Ctrl+X；UP 直接 Ctrl+X；不先 Home；带 count 先 Shift+Down×(N−1) | H | VLINE 向上/向下、带 count 各测 | 与表一致；不多/少选一行 | 先 Home/UP 补 Shift+→ |
| ET-12 | `VIM_C_UPPER`：字符级 Shift+End,Ctrl+X→Insert；行选 DOWN 补 Shift+→、留空行；UP 直接 Ctrl+X；NORMAL count>1 先 Home,Home | H | 各分支 | 与表一致 | 不留空行/先 Home |
| ET-13 | `VIM_Y_UPPER`（Y≡yy）：Home,Home,Shift+Down×1,Ctrl+C,Esc,Up；count N 展开 Shift+Down | H | 按 Y、3Y | 与表一致（含末尾 Up） | 漏 Esc/漏 Up/只复制行尾 |
| ET-14 | `VIM_S_UPPER`（S≡cc）：Home,Home,Shift+End,Shift+→,Ctrl+X,Shift+Enter,← 进 Insert | H | 按 S | 与表一致 | 留空行错/不回 Insert |
| ET-15 | `VIM_J_UPPER`：End,Space,Delete,← | H | 按 J | 与表一致 | 顺序错/去下前导空白 |
| ET-16 | `VIM_P_UPPER`：字符级→Ctrl+V；行级→Home,Ctrl+V | H | 两种寄存器类型 | 与表一致 | 定位错 |
| ET-17 | `VIM_I_UPPER/A_UPPER/O_UPPER`：Home / End / Home,Shift+Enter,Up → 进 Insert | H | 逐码 | 与表一致 | 位置错 |
| ET-18 | `VIM_W_UPPER/B_UPPER/E_UPPER`：同小写（Ctrl+→/←/→） | H | 逐码 | 与表一致 | 方向错 |
| ET-19 | `VIM_G_UPPER`：Ctrl+End（Shift+G 专用） | H | 按 G | Ctrl+End | 普通 End |
| ET-20 | 前缀 `VIM_GG/VIS_GG/VLINE_GG`：Ctrl+Home / Ctrl+Shift+Home ×2 | H | 三个前缀层各测 | 与表一致 | 用错码（不扩选） |
| ET-21 | `VIM_OP_DD`：Home,Home,Shift+Down×(N−1),Shift+End,Shift+→,Ctrl+X | H | dd、3dd 逐帧 | 完全一致 | 先 End/少换行 |
| ET-22 | `VIM_OP_DW/DB/DE`：Ctrl+Shift+→/←/→ ×N,Ctrl+X | H | 逐码 | 与表一致 | 方向错/未清 Shift |
| ET-23 | `VIM_OP_DJ`：Home,Home,Shift+Down×(N+1),Ctrl+X（含本行） | H | dj、2dj | 与表一致 | 只 N 行 |
| ET-24 | `VIM_OP_DK`：Home,Home,↑×N,Home,Shift+Down×(N+1),Ctrl+X | H | dk、2dk | 与表一致（含本行） | 用 Shift+↑×N（少删上一行） |
| ET-25 | `VIM_OP_DL`：Shift+→×N,Ctrl+X；`VIM_OP_D0`：Shift+Home,Ctrl+X | H | 逐码 | 与表一致 | 删错范围 |
| ET-26 | `VIM_OP_DDOL`：Shift+End,Ctrl+X（有 Shift 时；无 Shift 吞） | H | 操作符层按 Shift+4 | 与表一致 | 发数字/漏删 |
| ET-27 | `VIM_OP_DG`：Ctrl+Shift+End,Ctrl+X；`VIM_OP_DGG`：Ctrl+Shift+Home,Ctrl+X；`OR_GG` 分支 | H | dG、dgg、g_pending | 与表一致 | 两分支串 |
| ET-28 | `VIM_OP_C*` 同构：末尾 Ctrl+X 后接「→ 进 Insert」；行级留空行（Ctrl+X,Shift+Enter,←,→Insert）；字符级 c/s 不补空行 | H | 逐码抽测 | 与表一致 | 回 NORMAL/不留空行 |
| ET-29 | `VIM_OP_Y*` 同构：Ctrl+X 换 Ctrl+C，末尾补 Esc | H | 逐码抽测 | 与表一致 | 漏 Esc |
| ET-30 | 操作符方向总规则：先 Shift+方向（或 Ctrl+Shift+Home/End）选范围，再 Ctrl+X/C | H | 抽测每个操作符 | 与表一致 | 未选范围直接剪切 |
| ET-31 | `VIM_V`：Shift+→ 后切 VISUAL；`VIM_VLINE`：Home,Shift+End 后切 VLINE | H | 按 v/V | 与表一致 | 不预选/不选整行 |
| ET-32 | `VIM_VIS_D/X`：字符选 Ctrl+X；行选 DOWN 先 Shift+→ 再 Ctrl+X；回 NORMAL | H | 两模式各测 | 与表一致 | 行选留空行/UP 多选 |
| ET-33 | `VIM_VIS_Y`：Ctrl+C,Esc；行选 DOWN 先 Shift+→；回 NORMAL | H | 两模式 | 与表一致 | 漏 Esc |
| ET-34 | `VIM_VIS_C/S`：字符选 Ctrl+X→Insert；行选 DOWN 先 Shift+→、Ctrl+X、Shift+Enter、←→Insert | H | 两模式 | 与表一致 | 不回 Insert/不留空行 |
| ET-35 | `VIM_VIS_P`：Ctrl+V,Esc→NORMAL | H | 按 p | 与表一致 | 多/少键 |
| ET-36 | `VIM_VIS_DOL`：字符选 Shift+End（不含 Shift+→）；行选不发键；`VIM_VIS_CARET`：字符选 Shift+Home；行选不发键 | H | 两模式 Shift+4/6 | 与表一致 | 行选也发键 |
| ET-37 | `VIM_INDENT_GT/LT`：只记 dir + TO(24)，不发键 | H | Shift+./, | 与表一致 | 发 Tab |
| ET-38 | `VIM_OP_GT/LT`：Home,Home,Shift+Down×N,Tab/Shift+Tab | H | >>、<< | 与表一致 | 空格/少行 |
| ET-39 | `VIM_OP_IND_W/B/E/J/K`：层只产出派发码；glue 按 dir 选 GT_*/LT_* | S/H | 查层矩阵；逐 motion | 层只有 IND_*；执行 GT/LT 正确 | 层直接产 GT_*/LT_* |
| ET-40 | `GT_W/B/E/J/K`、`LT_W/B/E/J/K`：Ctrl+Shift+方向选范围、Tab/Shift+Tab；>j/>k 行数 N+1 | H | 逐码 | 与表一致 | 行数错/方向错 |
| ET-41 | `VIM_TOGGLE`：切开关；`VIM_CTRL_F/B`：del_mods→PgDn/PgUp→restore | H | 逐码 | 与表一致 | 带 Ctrl 发出 |
| ET-42 | `Home,Home` 语义：所有绝对行首序列统一写两次 | S | 查执行表 | 需要列 0 的地方都有两次 | 只写一次 |
| ET-43 | N 展开只乘重复段、不乘固定段（Home/End/Ctrl+X 只一次） | H | 3dd 逐帧数 | 固定段 1 次、重复段 3 次 | 整条乘 3 |
| ET-44 | 执行表与键码表双向一致（每个执行码有表项、每个表项有执行序列） | S | 脚本核对 | 双向单射 | 有码无表/有表无码 |
| ET-45 | 每个 VIM_* 分支都有归层动作（除 1..9 与 PASSTHRU 纯记录码） | S/H | 枚举执行分支 | 全部有明确归层 | 停在临时层 |
| ET-46 | 未验证假设记录：行选 UP 态「直接 Ctrl+X」 | D | 真机在向上扩选后 d/c/y | 按 README 假设；若偏差改序列并更新真机清单 | 多删/少删一行 |
| ET-47 | 执行层禁止阻塞式 wait_ms（发键成对，不需等待） | S | grep 见 T0-05 | 0 处 | 有 wait_ms |

## 4.8 键码表（KC）

**依据**：README §4.6。**原则**：层映射产出的 VIM_* 只能是表里的；`KC_TRNS/KC_NO` 是 QMK 原生码不受限；BASE/鼠标码不受限；内部码不由层产出。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| KC-01 | 层映射产出的 VIM_* 只能取表中有的值（反向单射） | S | 收集 16-31 所有 VIM_*，与 §4.6 表求差 | 差集为空 | 表外码 |
| KC-02 | 表里没有的 VIM_* 就是层不该用的 | S | 负向：层里塞一个表外码 | 静态检查报错 | 静默通过 |
| KC-03 | KC_TRNS/KC_NO 不受表限制（QMK 原生码） | S | 查表 | 不在 VIM_* 集合 | 被误查 |
| KC-04 | BASE 原厂键码与鼠标 KC_MS_* 不受限 | S | 查 16/19/31 透传格 | 合法 | 被误查 |
| KC-05 | 单键组：I/A/O/P/U/S/W/B/E/X/0 齐全且只属该组 | S | 对照表分组 | 分组正确 | X 被归入计数 |
| KC-06 | 计数组：VIM_1..9（Normal 与可视通用），零帧只记 count | S/H | 见 NUM | 一致 | 发键 |
| KC-07 | 大写与符号组：*_UPPER、VIM_DOLLAR/CARET 只在 17/18/26/29 | S | 查四层矩阵 | 只在这些层 | 出现在 L16 |
| KC-08 | 前缀三码 GG/VIS_GG/VLINE_GG 分别只用于 20/27/30 | S | 查三层 | 一一对应 | 串层 |
| KC-09 | 操作符三套同构且逐条列全（DD/DW/DB/DE/DJ/DK/DL/D0/DDOL/DG；CC…；YY…） | S | 对照表 | 全 | 缺码 |
| KC-10 | 内部码标注：OP_DG/CG/YG、DGG/CGG/YGG、GT_*/LT_*、VIM_H/J/K/L 不得由层产出 | S | 查层矩阵 | 不出现 | 层直产内部码 |
| KC-11 | 操作符物理 4 位唯一格 = *_DOL，g 位唯一格 = *_OR_GG；glue 读 Shift 决定分支 | S | 查 21/22/23 矩阵 | 唯一格 | 一格两码 |
| KC-12 | X/X_UPPER 属「单键/大写命令」，不是计数或可视移动 | S | 查分组 | 正确 | 归错组 |
| KC-13 | VIM_1..9 属计数；IND_* 是层产出码；GT_*/LT_* 是 glue 内部码 | S | 查分组 | 正确 | 混组 |
| KC-14 | 表内每个码至少被一层使用（内部码/归一化码除外） | S | 反向查引用 | 无死码 | 死码 |
| KC-15 | 可视动作 6 码（VIS_D/X/Y/C/S/P）与可视移动码（VIS_H/J/K/L/W/B/E/0/CARET/DOL/G/GG/DOWN_HOME）齐全 | S | 对照表 | 全 | 缺码 |
| KC-16 | 未定义的 VIM_* 不得出现（编译期枚举/头文件守护） | B | 负向编译 | 失败 | 静默 |
| KC-17 | 表与执行表双向一致（见 ET-44） | S | 脚本 | 一致 | 不一致 |
| KC-18 | 键码分组注释与 §4.6 一致（便于评审） | S | 查头文件注释 | 分组清晰 | 混在一起 |

## 4.9 多行 Shift 选择法（ML）

**依据**：README §4.7。`6dd` = Home,Home,Shift+Down×5,Shift+End,Shift+→,Ctrl+X；**不是**循环 6 次 dd；顺序关键；Shift 每段按住；Ctrl+X 前 Shift 松；一次宿主编辑、一次 u 恢复。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| ML-01 | `6dd` 正确序列：Home,Home,Shift+Down×5,Shift+End,Shift+→,Ctrl+X | H | 按 6dd 逐帧 | 完全一致 | 循环 6 次 dd/顺序错 |
| ML-02 | 顺序关键：先 Shift+Down 再 Shift+End/→（反了末行夹取漏最后一行） | H | 构造反序副本对照 | 正确序列删 6 行；反序漏最后一行 | 末行删不掉/多删 |
| ML-03 | Shift+End 只到末字符；Shift+→ 把行尾换行纳入半开选区 | H | 看 6dd 后内容 | 首行不留空行 | 首行留空行（数据损坏） |
| ML-04 | Shift+Down 只在 n>1 出现、共 n−1 次 | H | 2dd/6dd 数次数 | 1/5 次 | n 次 |
| ML-05 | Shift 在每次 Shift+方向 期间按住（逐次和弦或 mod_on/off） | H | 看每帧 mods | 每次方向带 Shift | 第二次丢 Shift |
| ML-06 | Ctrl+X 之前 Shift 必须已松开（否则 Ctrl+Shift+X） | H | 看 Ctrl+X 帧 mods | 无 Shift | 有 Shift（剪切变别的命令） |
| ML-07 | 整条命令一次宿主编辑（一个 Ctrl+X）→ 一次 u 完整恢复 | H/D | 6dd 后 u | 完整恢复 | 需多次 u |
| ML-08 | 跨宿主稳定：逐次和弦与 mod_on 两种实现都不得依赖物理 Shift | S/H | 两种实现各测 | 均正确 | 依赖物理 Shift |
| ML-09 | 键数预算：6dd = 2(Home)+5(Down)+1(End)+1(→)+1(Ctrl+X)=10 动作 | S | 静态数动作 | 与预算一致 | 少/多算 |
| ML-10 | 9dd ≈ 30 键（13 动作）；与 256 上限不冲突 | S | 数动作 | <256 | 超上限 |

---

# 五、工程规范

> 覆盖 README 五（§5.0～§5.6）。**规格权威**：README @ 53b7491（基线 45c8680）。
> 本章的「流程规则」是 P 类（流程审计）；§5.4 的 0-8 步同时是**测试流程**：测试规则、测试代码、红灯、实现、自测、回顾评审各自在哪个步骤产出与验收。

## 5.0 主代理禁止写文件（E0）

**依据**：README §5.0。主代理（协调会话本身）不得直接写任何仓库文件；所有修改交给子代理；主代理只读、只协调、只验收。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| E0-01 | 主代理不得直接写仓库文件（README/src/test/Makefile） | P | 查提交作者/会话记录与文件修改来源 | 仓库修改全部来自子代理 | 主代理直接改文件 |
| E0-02 | 所有文件修改交给子代理，在指定副本或仓库上改 | P | 查任务分派记录 | 每个修改有对应子代理 | 主代理代劳 |
| E0-03 | 主代理只读（grep/read 可以）、只协调、只验收 | P | 查会话日志 | 无写操作 | 越权写 |
| E0-04 | 违反视为流程错误：改动作废并回退 | P | 发现违规后执行 | 回退到违规前状态并记录 | 继续使用违规改动 |
| E0-05 | 原因可核对：避免「修一处漏一处」与「自审缺乏独立性」 | P | 查评审记录 | 评审与编写分离 | 同一人自写自审 |

## 5.1 文档先行（E1）

**依据**：README §5.1。改代码前先改文档（硬性顺序）；README 修改必须人工确认；确认后立即 commit；测试规则/用例必须指向已确认的 README 版本。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| E1-01 | 改代码前先改文档（硬性顺序） | P | 查提交顺序/时间线 | 文档 commit 先于实现 commit | 先写代码后补文档 |
| E1-02 | 任何 README 修改必须先经人工确认 | P | 查确认记录/评审结论 | 有人工确认 | 擅自改规格 |
| E1-03 | 确认后修改完立即 git commit，不得留在工作区 | P | 查工作区状态与 commit | 修改已提交、工作区干净（除在改文件） | 长期未提交 |
| E1-04 | 测试规则与用例必须能指向「已确认的 README 版本」 | P/S | 查规则头部的 commit/版本 | 每条规则可追溯到 README 版本 | 规则无依据 |

## 5.2 验收基线（E2）

**依据**：README §5.2。只约定「跑什么、必须是什么结果」；测试框架与用例清单不写进基线。
**基线**：`make test` 全绿；`make glue-test` 全绿；功能套件全绿；矩阵测试无 NEW-FAIL；承接报告每个键盘必须有（§5.6）。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| E2-01 | `make test` 全绿 | P/B | 跑目标 | 0 FAIL | 有 FAIL/跳过 |
| E2-02 | `make glue-test` 全绿 | P/B | 跑目标 | 0 FAIL | 有 FAIL |
| E2-03 | 功能套件全绿 | P | 跑套件 | 0 FAIL | 有 FAIL |
| E2-04 | 矩阵测试无 NEW-FAIL（不得有新增失败） | P | 跑矩阵，与基线对比 | 无新增失败 | 新增失败 |
| E2-05 | 承接报告必过项：缺报告视为未适配完成 | P | 查 `keymaps/<键盘>/承接报告.md` | 存在且通过 §5.6 | 缺报告 |
| E2-06 | 基线只约定「跑什么、必须是什么结果」，不写测试框架/用例清单 | P | 查 README/基线文档 | 无框架细节 | 把用例清单塞进基线 |

## 5.3 测试规则（三条，细则见 §0.8）

**依据**：README §5.3。三条规则同时满足才允许合并：

```
  TDD ──────── 每条测试先红后绿（T0-01、E4-10）
  帧感知 ───── host_frame 模型，键输出断言一律读报告（T0-02、§0.5）
  变异门禁 ─── 关键断言必须非空转；变异体必须被指定用例杀死（T0-03、MUT-01..24）
```

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| E3-01 | TDD：每条测试先红后绿 | P | 见 T0-01 | 未实现红、实现绿 | 先绿后补测试 |
| E3-02 | 帧感知：host_frame 模型 | S | 见 T0-02 | 每条断言可指帧 | 终端文本当断言 |
| E3-03 | 变异门禁：关键断言非空转 | P | 见 T0-03/MUT | 变异体被杀死 | 变异仍全绿 |
| E3-04 | 三条规则同时满足才允许合并 | P | 合并前检查 | 三项全过 | 缺项仍合并 |

## 5.4 开发流程（三路并行 + TDD，0-8 步）

**依据**：README §5.4 @ 53b7491（0-8 步；45c8680 为 0-7 步）。**核心**：每个要产出的环节并行多个子代理，做同一件事（不是分工）；多份独立产出，合并或选优，避免单份遗漏。
**测试视角**：第 0 步定承接口径；第 1-2 步产出测试规则（本文档即该产物）；第 3-4 步产出测试代码并确认红灯；第 5-6 步实现与自测；第 7 步破坏性测试 + 全量测试；第 8 步回顾评审。

```
  第 0 步  两个子代理 ── 各写一份「键盘承接报告」（要求见 §5.6）
              ├── 一个子代理合并/选优（同一键盘只留一份）
              │   → keymaps/<键盘>/承接报告.md
              ├── 硬件事实必须基于源码核实，逐条标注 file:line
              ├── 承接清单逐项对照 README
              ├── 不承接 / 偏差 / 未验证项都要写清
              └── 报告未通过 → 不许开工（后续步骤的前置闸门）

  第 1 步  三个子代理 ── 各写一份完整测试规则
              └── 三份产出全部交第 2 步合并

  第 2 步  一个子代理 ── 合并 + 评审（同一个人做完，不再拆两步）
              ├── 合并三份：不去重，三份全部保留（并集）
              ├── 只处理「同一行为、不同期望」的冲突：
              │   逐条以 README 为准裁决，并标注【冲突裁决：依 README 章节】
              ├── 逐分支核对：README 每个分支是否都有对应规则/用例要求
              ├── 输出覆盖矩阵 + 缺口清单；必须全分支覆盖，缺一个分支即判不通过
              ├── 不通过 → 回第 1 步补写（缺什么补什么，不全盘重来）
              └── 补写后必须重新合并+评审，直到通过（评审可循环）

  第 3 步  两个子代理 ── 各写一套完整测试代码
              └── 合并/选优，能编译、能运行

  第 4 步  运行测试
              └── 预期结果：全部失败（功能尚未实现，这是红灯证据）

  第 5 步  两个子代理 ── 各写一套完整实现代码（同一需求，独立实现）

  第 6 步  独立子代理 ── 审核选优 + 自测
              ├── 一个子代理审核，选取可用的实现（其余作参考）
              ├── 一个子代理自测验证：运行测试（含矩阵测试）
              └── 不通过 → 回第 5 步重写

  第 7 步  破坏性测试 + 全量测试
              ├── 破坏性测试（验证测试能发现问题）
              │   ├── 故意破坏代码（编译层面）：
              │   │   · 删掉关键函数/改错键码/删层定义/改层号
              │   │   · 至少 5 处独立破坏
              │   ├── 要求测试全红（每一处破坏都要被测试捕获）
              │   ├── 记录：破坏点 → 哪些测试红了 → 是否精确命中
              │   └── 任何一处破坏未被测试发现 → 打回第 3 步补测试
              └── 全量测试（验证实现正确）
                  ├── 恢复所有破坏
                  ├── 跑全部测试（静态 + 主机 + 编译 + 真机清单）
                  ├── 要求全绿（0 FAIL）
                  └── 任何 FAIL → 打回第 5 步修实现

  第 8 步  三个子代理 ── 回顾性评审（确保 100% 实现，互不参考）
              ├── 对照承接报告逐项核对：承接清单是否 100% 兑现
              ├── 对照测试规则逐条核对：是否有规则未覆盖/未通过
              ├── 对照真机清单逐项核对：是否可验收
              ├── 三个子代理各自独立评审，互不参考
              ├── 结论只有 PASS / FAIL 两种
              ├── 任一子代理 FAIL → 整体打回，不允许「部分通过」
              ├── 打回后重新执行：第 5 → 6 → 7 → 8 步
              └── 循环直到三个子代理全部 PASS
```

> 版本说明：README @ 45c8680 为 0-7 步（第 7 步回顾评审）；`53b7491` 起在第 7 步前插入
> 「破坏性测试 + 全量测试」，回顾评审顺延为第 8 步。本文件按最新 0-8 步编写；任务基线 0-7 步的内容全部保留。

**为什么多路而非一路**：同一需求多份独立实现能暴露「单份理解的盲区」；两份不一致的地方往往就是规格没说清的地方。
**红灯必须真实**：第 4 步的失败必须是「功能不存在」导致的编译/断言失败，不能靠故意写错测试制造。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| E4-01 | 第 0 步：两个子代理各写承接报告，一个合并/选优，同一键盘只留一份 | P | 查第 0 步记录/报告 | 两份产出 + 合并结论；只有一份入库 | 无第 0 步/多份并存 |
| E4-02 | 第 0 步：硬件事实基于源码核实、逐条标注 file:line | P | 抽查报告硬件事实 | 每条有 file:line | 凭记忆/照片猜 |
| E4-03 | 第 0 步：承接清单逐项对照 README；不承接/偏差/未验证写清；未通过不许开工 | P | 查报告；查开工时间 | 清单完整；未通过则后续无产出 | 报告未过就开工 |
| E4-04 | 第 1 步：三个子代理各写一份完整测试规则，做同一件事、不分工 | P | 查三份产出 | 三份独立完整 | 分工拼凑/只有一份 |
| E4-05 | 第 2 步：合并不去重（三份全部保留、并集） | P | 查合并稿 | 三份都保留 | 去重删掉独立观察 |
| E4-06 | 第 2 步：只处理「同一行为、不同期望」的冲突，逐条以 README 裁决并标注【冲突裁决：依 README 章节】 | P | 抽查冲突条 | 有裁决依据与标注 | 按偏好裁决/无标注 |
| E4-07 | 第 2 步：逐分支核对 + 覆盖矩阵 + 缺口清单；全分支覆盖，缺一个分支即不通过 | P/S | 用 §7.1 矩阵核对 | 100% 覆盖；缺口清单为空或已补 | 缺分支仍通过 |
| E4-08 | 第 2 步：不通过回第 1 步补写（缺什么补什么，不全盘重来）；补写后重新合并+评审直到通过 | P | 查循环记录/版本 | 每轮有新合并稿与评审结论 | 一次定稿/补写后不重审 |
| E4-09 | 第 3 步：两个子代理各写完整测试代码；合并/选优、能编译能运行 | P/B | 查两份代码 + 构建 | 两份；合并版可编译可运行 | 只有一份/跑不起来 |
| E4-10 | 第 4 步：运行测试，预期全部失败（功能未实现的红灯证据） | P | 跑测试并记录 | 全红；失败原因是功能缺失 | 全绿（测试空转）/人为写错期望 |
| E4-11 | 第 5 步：两个子代理各写一套完整实现（同一需求独立实现） | P | 查两份实现 | 两份独立 | 分工/一份 |
| E4-12 | 第 6 步：独立子代理审核选优 + 自测（含矩阵测试）；不通过回第 5 步 | P | 查审核/自测记录 | 选出可用实现；测试通过 | 自审/未跑矩阵 |
| E4-13 | 第 7 步：破坏性测试——至少 5 处独立破坏（删函数/改键码/删层/改层号），要求测试全红、精确命中 | P | 查破坏记录 | 每处破坏都被对应测试捕获 | 破坏未发现/测试空转 |
| E4-14 | 第 7 步：全量测试——恢复所有破坏后跑全部测试（静态+主机+编译+真机清单），要求全绿 0 FAIL | P | 跑全量并记录 | 0 FAIL；任何 FAIL 打回第 5 步 | 带 FAIL 交付/只跑部分套件 |
| E4-15 | 第 8 步：三个子代理回顾评审、互不参考；对照承接报告/测试规则/真机清单逐项核对 | P | 查三份评审 | 三份独立、逐项核对 | 互看后趋同/只写结论 |
| E4-16 | 第 8 步：结论只有 PASS/FAIL；任一 FAIL 整体打回，不允许部分通过 | P | 查评审结论 | 全 PASS 才交付；否则打回 | 部分通过 |
| E4-17 | 第 8 步：打回后重跑第 5→6→7→8 步，循环到全部 PASS | P | 查循环记录 | 完整循环 | 打回后跳过评审 |
| E4-18 | 三路的意义：两份不一致处 = 规格没说清处，须补文档 | P | 查不一致记录 | 每条不一致有结论/补文档 | 忽略不一致 |
| E4-19 | 测试流程节点齐备：规则评审→测试代码→红灯→实现→自测→破坏性→全量→回顾；每节点有进入/退出条件与证据 | P | 查流程记录 | 节点齐备、证据齐全（T0-07） | 跳步/无证据 |
| E4-20 | 第 4 步红灯与第 7 步全量绿灯必须是同一套测试代码（不能实现后改测试放水） | P/S | diff 测试代码 | 红灯后测试代码只做补测、不放宽断言 | 改断言迁就实现 |

## 5.5 键码预算（E5）

**依据**：README §5.5。键码是正确性资源：每条命令键数必须能算出来并写进断言；需要 count 重复的命令键数 = 单次键数 × count；算错表现为少删/少移，不报错，只能靠断言发现。

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| E5-01 | 每条命令键数能算出来、写进测试断言 | S/P | 查测试断言 | 每条命令有键数断言 | 只断言结果内容 |
| E5-02 | count 命令：键数 = 单次键数 × count | S/H | 3dd/3dw 数动作 | 与预算一致 | 少/多乘 |
| E5-03 | 键数算错表现为少删/少移（不报错），只能靠断言发现 | P | 变异：少发一键 | 断言失败 | 测试仍绿 |
| E5-04 | 预算表与 §4.5b 序列逐条一致 | S | 对照表 | 一致 | 预算与实现不符 |
| E5-05 | count 展开只乘重复段，不乘固定段（Home/End/Ctrl+X 只一次） | S/H | 见 ET-43 | 一致 | 整条乘 |
| E5-06 | 256 软上限与预算不冲突：最大常规命令远小于 256 | S | 9dd/9>> 数动作 | <256 | 冲突 |

## 5.6 键盘承接报告（E6）

**依据**：README §5.6。每个键盘适配都要在 `keymaps/<键盘>/` 下放 `承接报告.md`，说明承接了 README 哪些功能、哪些没承接、哪些有偏离。**硬性**：报告与 keymap 同目录、同一次提交；缺报告视为未适配完成。

**报告必须包含**：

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
      README 要求改动的原厂键（如底排 Alt 位替代键）、原厂功能丢失清单
```

**通用检查口径**（不针对具体键盘，只要求报告写清楚）：

```
  32 层落位      vim 16-31 的实际层号/字段、0-15 原厂层数（只断言 vim 不占 0-15）
  改键/动态层    是否保留 VIA/动态改键；若放弃/保留，写明取舍与原因（不要求二选一）
  鼠标入口       底排 Alt 位对应哪个物理键、平台修饰（Win=RAlt / Mac=RCmd）；不满足约定时写替代
  Fn 重解析      是否按「物理位置查 Fn 层」实现；Fn 层键可达性（Fn+Caps 等）结论
  8 色灯落点     每个状态色落在哪个 LED/灯带/亮度；测试钩子怎么读
  底排统计口径   Space 右侧非方向键数量、Alt 位取值
```

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| E6-01 | 报告存在且路径正确：`keymaps/<键盘>/承接报告.md` | P | 查文件 | 存在 | 缺报告（未适配完成） |
| E6-02 | 报告与 keymap 同目录、同一次提交 | P | 查 git 历史 | 同一 commit | 先合 keymap 后补 |
| E6-03 | ① 硬件事实：矩阵/MCU/层数上限/底排/有无右 Alt/Fn 键类型/LED 布局 | P/S | 抽查；逐条对源码 | 每条有据（file:line） | 缺失/猜 |
| E6-04 | ② 承接清单逐项对照 README 四章；承接/部分承接/不承接三态齐全、理由清晰 | P | 抽查清单 | 逐项、三态、有理由 | 只写「全部承接」 |
| E6-05 | ② 灯光落点：哪个 LED/灯带/亮度，对应 §1.3 的 8 色 | P | 抽查 | 8 色逐项有落点 | 只写「有灯」 |
| E6-06 | ③ 硬件差异：README 假设 vs 本键盘实际，逐条 | P | 抽查 | 有差异清单与替代 | 隐藏差异 |
| E6-07 | ④ 未验证项：列清单 + 怎么验 | P | 抽查 | 每项有验证方法 | 空白/假装已验 |
| E6-08 | ⑤ 已知偏差：README 说 A、键盘做成 B，逐条 | P | 抽查 | 逐条列出 | 隐瞒偏差 |
| E6-09 | ⑥ 与原厂功能冲突：改动原厂键、原厂功能丢失清单 | P | 抽查 | 清单完整 | 漏列丢失功能 |
| E6-10 | 32 层落位声明：vim 16-31 实际映射、0-15 原厂层数（只要求 vim 不占 0-15） | P/S | 抽查；对 keymap | 声明与实现一致 | 声明错/未声明 |
| E6-11 | 改键/动态层取舍：是否保留 VIA/动态改键，写明原因 | P | 抽查 | 有明确取舍与原因 | 只字不提 |
| E6-12 | 鼠标入口声明：Alt 位物理键 + 平台修饰；不满足底排约定时写替代 | P/S | 抽查 | 与 keymap/FNR 一致 | 入口不可达却未声明 |
| E6-13 | Fn 重解析结论：按物理位置实现；Fn 层键可达性（含 Fn+Caps） | P/S | 抽查 | 有结论与证据 | 未验证就写支持 |
| E6-14 | 报告未通过 → 不许开工（第 0 步闸门） | P | 查开工时间线 | 报告先通过 | 先开工后补 |

---

# 六、真机验收（通用）

> 本章给**任何键盘**可用的真机验收方法；具体键位按该键盘的承接报告映射成「逻辑键位」后执行。
> 真机项只在键盘具备对应能力时执行，不具备的标 N/A 并在承接报告声明（§2.3）。破坏性项（D†）必须先写恢复步骤（T0-18）。

## 6.1 环境与工具（D-01～D-04）

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| D-01 | 真机环境基线：键盘、宿主电脑、HID 监视器（或 evtest/USB 抓包）、录屏 | D | 记录环境清单 | 能看见每份 HID 报告/按键 | 只靠肉眼「感觉对」 |
| D-02 | 每条真机项留存证据：录屏/照片/HID 日志 + 时间戳 + 规则号 | D | 抽查证据包 | 可追溯到规则号 | 只有口头结论 |
| D-03 | 破坏性项执行前写恢复步骤：短接复位点/刷回原固件命令/重配蓝牙步骤 | D† | 执行前检查 | 恢复步骤可执行 | 没准备就执行 |
| D-04 | 真机结论与 H 类冲突时：先记录宿主差异，再决定改序列还是改假设；不得静默放宽断言 | D/P | 查冲突记录 | 有结论与依据 | 悄悄改期望 |

## 6.2 真机项清单（D-05～D-20）

| 规则号 | 测试点 | 类型 | 怎么测 | 期望 | 失败表现 |
|---|---|---|---|---|---|
| D-05 | Esc 六分支真机复核（含 200ms/3s 边界用秒表） | D | 按 §1.1 逐分支操作 | 与 ESC-01～ESC-06 一致 | 边界抖动/延迟异常 |
| D-06 | 宽限窗口真机：Normal 空闲 Esc → 3s 内再按 → 发真 Esc 留 Insert | D | 手动计时 | 与 ESC-20 一致 | 窗口过长/过短 |
| D-07 | Shift+Esc 左右真机：左 `~`、右 `` ` ``（右 Shift 剥离） | D | 左右各按 | 与 ESC-23 一致 | 右 Shift 带修饰 |
| D-08 | 大写命令真机：D/C/Y/S/J/P/I/A/O 与 §4.5b 序列 | D | 逐命令在文本编辑器执行 | 内容变化与 Vim 预期一致 | 少删/多删/光标错 |
| D-09 | dd/Ndd 真机（首行/中/末行、末行无换行） | D | 逐位置执行 | 与 LIN-02～LIN-06 一致 | 留空行/删不掉 |
| D-10 | 行选 V y/V d/V c 真机（含 DOWN/UP） | D | 执行后粘贴/看内容 | 与 VSL-08～VSL-14 一致 | 多/少一行 |
| D-11 | 鼠标模式真机：短按进出、长按修饰、指针/滚轮/左右键 | D | 按 §三 操作 | 与 MSI/MSK/MSQ 一致 | 卡键/指针失控 |
| D-12 | Fn 强制覆盖真机：音量/亮度/VIM_TOGGLE（需能力） | D | 逐组按 | 与 FNK 一致 | 原厂行为/无反应 |
| D-13 | Fn 沿用原厂真机：F 区/电量/蓝牙/休眠/RGB/bootloader（需能力） | D | 逐项按 | 原厂行为 | 被拦截 |
| D-14 | 右 Shift+数字→F 区真机（任何模式） | D | 各模式下按 | 与 RSH-04 一致 | 数字漏出/只在部分模式 |
| D-15 | RGB 8 色真机（按承接报告落点） | D | 逐状态观察 | 颜色与 §1.3 一致（灯珠色差记录在报告） | 缺色/两紫同色 |
| D-16 | 6dd/3i 真机（多行选择、计数插入、64 上限） | D | 执行并核对内容 | 与 ML/INS 一致 | 少删一行/插入错 |
| D-17 | Fn+Esc 3s EEPROM reset（D†） | D† | 长按 3s，记录恢复 | 触发 reset | 无反应/误进 bootloader |
| D-18 | bootloader 组合（D†）：原厂组合可用 | D† | 按下（准备好刷回固件） | 进入 bootloader | 被 vim 拦截（发布阻断） |
| D-19 | VIA/动态改键（如保留）：改键后 vim 层仍正常 | D | 若键盘支持则改一个键再测 | 无崩溃、规则仍成立 | 改键破坏 vim |
| D-20 | 无线/蓝牙真机：丢报告、休眠唤醒后状态 | D | 无线连接下重复 100 次按键 | 无丢键/无卡键；唤醒后状态正确 | 丢键/休眠后卡层 |

---

# 七、覆盖与统计

## 7.1 覆盖矩阵（README 章节 → 本文规则号段）

> 评审时逐行核对：README 每个分支至少 1 条规则；缺一个分支即判不通过（T0-08 / §5.4 第 2 步）。
> 规则号段是「主规则」，部分交叉规则在相关章节另有引用。

| README 章节 | 本文规则号段 | 关键分支 |
|---|---|---|
| §1.1 ESC | ESC-01～ESC-28 | 六分支、200ms、3s、Shift+Esc、Fn、press/release、count |
| §1.2 CAPS | CAP-01～CAP-14 | Caps=Ctrl、19 层、Fn+Caps、关闭 CapsLock |
| §1.3 灯光 | RGB-01～RGB-12 | 8 色、橙覆盖、黄 pending、32 位、落点 |
| §2.0.0 层表 | LAY-01～LAY-38 | 32 层、18 字段、Esc 约定、三铁律、Fn 重解析、修饰时机、Shift 归属 |
| §2.0.1 层互斥 | MUX-01～MUX-18 | TO 互斥、count 保留/清零、重识别、可视状态 |
| §2.1 NORMAL | NRM-01～NRM-22 | 切层、单键、方向、计数、吞/透传、修饰 |
| §2.2 NORMAL_SHIFT | NSH-01～NSH-13 | 17/18、大写白名单、$^、吞、Esc |
| §2.3 NORMAL_CTRL | NCT-01～NCT-10 | f/b、h/j/k/l 分支、显式 BASE、19 层 |
| §2.4 VISUAL | VIS-01～VIS-17 | 进入预选、移动、动作、非法键、归层 |
| §2.5 VISUAL_LINE | VLN-01～VLN-19 | 整行、关键差异、动作、UP/DOWN |
| §2.6 VISUAL_SHIFT | VSH-01～VSH-12 | v 切行选、D/C/Y/G、4/6、Esc |
| §2.7 VLINE_SHIFT | VLS-01～VLS-12 | 行选分支、不先 Home、DOWN/UP |
| §2.8 G 前缀 | GPR-01～GPR-14 | 三层、非 g 重识别、Esc、无超时 |
| §2.9 右 Shift | RSH-01～RSH-08 | 左右一致、右 Shift+数字 F 区、无懒发送 |
| §2.10a D_OP | DOP-01～DOP-19 | 目标表、4/g 位、Esc、重识别、归层、g_pending |
| §2.10b C_OP | COP-01～COP-12 | 同构、留空行、c$、cG/cgg、回 BASE |
| §2.10c Y_OP | YOP-01～YOP-12 | 同构、补 Esc、回 NORMAL |
| §2.10d INDENT | IND-01～IND-15 | 方向变量、GT/LT、motion、回 NORMAL |
| §3 执行层总则 | EXE-01～EXE-12 | 计数链、清零、透传、三类执行 |
| §3.1 operator | OPR-01～OPR-10 | 进入/归层/自叠/回退/命令表 |
| §3.2 数字直传 | NUM-01～NUM-12 | 3j/3dd/3w、0、d3w 不支持 |
| §3.3.1 移动 | MOV-01～MOV-12 | 全部移动、count、G/gg、修饰 |
| §3.3.2 编辑 | EDT-01～EDT-16 | x/s/X/S/C/D/Y/p/P/J/u/寄存器 |
| §3.3.3 操作符+动作 | OPM-01～OPM-08 | dw/d$/d0/dG/cw/ye、方向键 |
| §3.3.4 行操作 | LIN-01～LIN-12 | dd/yy/cc、末行、一次删除 |
| §3.3.5 缩进 | INDT-01～INDT-10 | >motion、>>/<<、Tab |
| §3.3.6 插入 | INS-01～INS-20 | i/I/a/A/o/O、D26、3i、64 |
| §3.3.7 计数 | CNT-01～CNT-12 | 作用范围、丢弃、不支持 |
| §3.3.8 前缀 | PFX-01～PFX-06 | gg、重识别、Esc |
| §3.3.9 Visual | VSL-01～VSL-24 | 动作、DOWN/UP、9 条已知偏差 |
| §3.4.1 鼠标速查 | MQS-01～MQS-06 | 摘要一致性 |
| §3.4.2 键盘层 | KBD-01～KBD-14 | Backspace/Space/-/=/、Ctrl/Alt/GUI |
| §3.4.3 RGB | 见 RGB-01～RGB-12 | 色值/接口/32 位 |
| §3.4.4 不提供 | NOP-01～NOP-10 | 不提供清单、wait_ms |
| 二.0 底排 | FNR-01～FNR-06 | 逻辑顺序、Alt 位、统计口径 |
| 二.1 基础规则 | FNB-01～FNB-05 | 沿用/强制覆盖/不做假装 |
| 二.2 硬件前提 | FNH-01～FNH-11 | 能力表、N/A |
| 二.3 键位 | FNK-01～FNK-12 | 3 组覆盖、原厂键、可达性 |
| 二.4 处理顺序 | FNO-01～FNO-08 | 优先级 0-3、Fn 段位置 |
| 二.5 关系 | FNX-01～FNX-07 | bootloader、EEPROM reset 不混淆 |
| 三.1 进出 | MSI-01～MSI-13 | 200ms、周期检查、短按/长按 |
| 三.2 键位 | MSK-01～MSK-10 | 指针/滚轮/左右键 |
| 三.3 滚轮 | MSW-01～MSW-08 | get_mods、左右 Shift |
| 三.4 退出 | MSQ-01～MSQ-12 | Shift 不退、修饰退出、重识别 |
| §4.1 成对发键 | EM-01～EM-13 | 清修饰、单报告、press 只一次 |
| §4.2 消费栈 | CS-01～CS-14 | 物理位置、释放动作、满栈 |
| §4.3 影子 | SH-01～SH-11 | 兜底、get_mods 主判断 |
| §4.4 无队列 | NQ-01～NQ-08 | REC_MAX=64、256 |
| §4.5 归一化 | NM-01～NM-10 | 四映射、修饰、x/X |
| §4.5a 接口/配置 | API-01～API-09、CFG-01～CFG-08 | 8 接口、18 字段 |
| §4.5b 执行表 | ET-01～ET-47 | 全码逐项、Home,Home、N 展开 |
| §4.6 键码表 | KC-01～KC-18 | 分组、内部码、双向一致 |
| §4.7 多行 | ML-01～ML-10 | 6dd 序列、顺序、一次 u |
| §5.0 主代理 | E0-01～E0-05 | 禁止写文件 |
| §5.1 文档先行 | E1-01～E1-04 | 先文档、人工确认 |
| §5.2 验收基线 | E2-01～E2-06 | make test/glue-test/矩阵/承接报告 |
| §5.3 测试规则 | T0-01～T0-20、E3-01～E3-04 | TDD/帧/变异 |
| §5.4 流程 | E4-01～E4-20 | 0-8 步、三路、破坏性、循环 |
| §5.5 键码预算 | E5-01～E5-06 | 键数断言 |
| §5.6 承接报告 | E6-01～E6-14 | 六节内容、通用口径 |

## 7.2 统计口径

```
  规则条数     以本文件规则号数为准（不重复计交叉引用）；按类型分：S/B/H/D/D†/P
  覆盖判定     每条规则至少 1 个用例；用例可覆盖多条规则，但规则必须可反向索引
  通过判定     规则的所有用例通过 + 对应真机项（若有）通过；BLOCKED/CONDITIONAL 不计 PASS
  证据         每轮保存构建哈希、完整报告序列、变异结果、真机录屏/照片（T0-07）
  统计输出     规则总数 / 已覆盖 / 通过 / FAIL / BLOCKED / CONDITIONAL / N/A，逐项列出 ID
```

## 7.3 已知偏差 / 未验证假设 / 规格空白（GAP）

> 这些不是「测试失败」，而是**规格已承认的边界**。测试按「期望的偏差行为」断言；未验证假设必须真机确认；
> 规格空白必须补 README 或在承接报告声明，不能静默当 PASS。

**已知偏差（README 自认，按偏差测）**：

| 规则号 | 项目 | 期望（按 README） | 备注 |
|---|---|---|---|
| GAP-01 | `e/E` 与 `w` 近似相同 | 都发 Ctrl+→ | 宿主词跳只能到词首 |
| GAP-02 | `0` 用 Home,Home 近似列 0 | 两次 Home | 宿主 Home 语义差异 |
| GAP-03 | `^` 用 Home 近似「行首非空白」 | Home 一次 | 做不到真正非空白 |
| GAP-04 | 不提供 H（读视口）、K/L 无对应命令 | SHIFT 层不映射 H/K/L | 按 NSH-10 吞 |
| GAP-05 | 文档末行无换行时 `dd` 留一个空行 | 留 1 空行 | Shift+→ 无处可去 |
| GAP-06 | 可视词动作 w/e/b 按整行近似 | 整行扩展 | 行选语义 |
| GAP-07 | 动作后光标停在活动端（Vim 在选区首行） | 活动端 | 真机记录 |
| GAP-08 | 末行无换行：V d 留空行、V y 少换行 | 按偏差表现 | 不视为新 bug |
| GAP-09 | G/gg 扩选后反向移动易错；vbd 空选区可能切整行 | 记录偏差、不恶化 | 新问题需修 |
| GAP-10 | 软上限 256 动作；到上限不再扩展 | 不丢键错乱 | 保护值 |
| GAP-11 | 3G/3gg 计数被丢弃 | 只到首末一次 | 按 MOV-10 |
| GAP-12 | 可视 p 不更新宿主剪贴板 | 不更新 | 按 VSL-20 |
| GAP-13 | V 后按 v 切字符选时宿主选区仍整行 | 接受偏差 | 按 VSL-21 |
| GAP-14 | 操作符后不支持计数（d3j/c2w/y2w） | 数字吞 | 按 NUM-09 |
| GAP-15 | x/X 不写无名寄存器（xp 交换不成立） | Delete/Backspace | 按 EDT-10 |
| GAP-16 | 3i 超过 64 字符键只插一遍 | 不插一半 | 按 INS-16 |
| GAP-17 | gJ 不保证不误触（Shift+j 先激活 SHIFT 层） | 走 J | 按 NOP-08 |
| GAP-18 | Caps 在 Visual/VLINE 不叠 19 层 | 模式层优先 | 按 CAP-05/06 |
| GAP-19 | 鼠标是唯一记住来源层的模式 | 退出切回 | 按 MUX-03 |
| GAP-20 | Fn+Caps 可达性依赖键盘 | 可达必须实现；不可达声明 | 按 FNK-12 |

**未验证假设（必须真机确认，未确认记 BLOCKED）**：

| 规则号 | 假设 | 怎么验 | 未确认的处置 |
|---|---|---|---|
| ASM-01 | 行选 UP 态：宿主向上扩选已含「上一行行尾换行」，不再补 Shift+→ | 真机向上扩选后 d/c/y | 若多/少一行，改序列并更新 ET-46/D-10 |
| ASM-02 | 行选 DOWN 态补 Shift+→ 才能纳入换行 | 真机向下扩选后 d/y | 若首行留空/多余，调整 |
| ASM-03 | Shift+↓ 越过锚点后选区塌回本行（故 dk 用 Up×N） | 真机复现 | 若宿主不同，记录并调整 DOP-24 |
| ASM-04 | 宿主 Home 两种语义（故统一 Home,Home） | 多宿主验证 | 记录宿主差异 |
| ASM-05 | 宿主 Left 在列 0 回绕（故空插入不补 Left） | 多宿主验证 | 记录 |
| ASM-06 | Shift+Enter 可靠换行 | 多编辑器验证 | 不换编辑器的输入法 |
| ASM-07 | 单报告和弦治无线丢报告/多字符 | 真机无线连测 | 若仍丢，查报告 |
| ASM-08 | 鼠标 Alt 位 200ms 判定不与宿主 Alt 菜单冲突 | 真机 Alt 单击/长按 | 记录平台差异 |

**规格空白（README 未定义，测试不判 PASS，须补文档或承接报告声明）**：

| 规则号 | 空白 | 处置 |
|---|---|---|
| GAP-S1 | 从 Visual/VLINE/鼠标关闭 vim 时选区/鼠标键如何清理 | 补 README 或承接报告声明；测试按「清理干净」断言（CAP-14/MSQ-12） |
| GAP-S2 | 宽限窗口内 Shift+Esc 的优先级 | README 已裁决：仍输出 `~`/`` ` ``（ESC-26） |
| GAP-S3 | vim 关闭时 Caps 行为 | README 已裁决：回原厂 CapsLock（CAP-13） |
| GAP-S4 | `p/P`、`J` 的 count 语义 | 按执行表；未写清的部分不测 |
| GAP-S5 | RGB 作用区域（全盘/侧灯/单键） | README 不写死；承接报告写落点（E6-05） |
| GAP-S6 | bootloader 具体键位 | 原厂定义；本规范只要求可用（FNK-07） |
| GAP-S7 | 滚轮具体键码（KC_MS_WH_* / AC Pan） | 按实现；只断言滚轮方向（MSK-02） |
| GAP-S8 | 音量/亮度宿主表现依赖 OS/驱动 | 只断言发出媒体键（FNK-01/02） |
| GAP-S9 | 原厂层数（12 vs 16） | 只断言 vim 16-31、0-15 无 vim（LAY-01/07/08） |
| GAP-S10 | VIA/动态改键是否保留 | 由承接报告声明（E6-11） |
| GAP-S11 | 双 Shift 同按、鼠标内 Caps 等边缘组合 | 按已定义规则测；未定义不判 |
| GAP-S12 | Fn 释放后补层、Visual 动作带 count 等未写清项 | 补 README 后再测；否则 BLOCKED |

---

# 附录 A　规则来源映射（三稿合并稿 → 本文）

> 来源：`/tmp/rules-merged/adapt-test-rules.md`（2358 条，三稿并集）。
> 本文做四件事：①按 README 章节重组；②合并三稿同义重复；③剔除键盘特定内容；④按 32 层新规格校正并补缺口。
> 来源规模：A 稿 695 条 + B 稿 803 条 + C 稿 860 条 = **2358 条**（三稿声明数）。
> 本文 **844 条**：合并三稿同义重复（同一行为保留一条最严口径）、剔除键盘特定内容、按 32 层新规格补缺口
> （右 Shift+数字→F 区、底排约定、承接报告、Fn 重解析等），并按 README 章节重排。
>
> 下表给每节的来源 ID 段（A=TR-* 稿、B=独立前缀稿、C=TR-* 稿）与本文规则号段，供逐条追溯。

| README 章节 | 来源 A 稿 ID 段 | 来源 B 稿 ID 段 | 来源 C 稿 ID 段 | 本文规则号段 | 合并说明 |
|---|---|---|---|---|---|
| §1.1 ESC | TR-1.1-01..37 | ESC-01..24 | TR-1.1-01..26 | ESC-01..28 | 六分支/边界/Shift+Esc 合并；补 Shift+Esc 原生组合码口径 |
| §1.2 CAPS | TR-1.2-01..16 | CAP-01..15 | TR-1.2-01..15 | CAP-01..14 | 合并 19 层竞态与 Fn+Caps |
| §1.3 灯光 | TR-1.3-01..14 | LED-01..15 | TR-1.3-01..18 | RGB-01..12 | 合并 8 色/覆盖/32 位；落点归承接报告 |
| §2.0.0 层表 | TR-2.0.0-01..61 | LAY-01..42 | TR-2.0.0-01..46 | LAY-01..38 | 32 层/配置/Esc/铁律/Fn 重解析/修饰时机 |
| §2.0.1 层互斥 | TR-2.0.1-01..26 | EXC-01..22 | TR-2.0.1-01..19 | MUX-01..18 | 合并 TO/丢弃/重识别/可视状态 |
| §2.1 NORMAL | TR-2.1-01..20 | NRM-01..22 | TR-2.1-01..28 | NRM-01..22 | 合并白名单/透传/修饰 |
| §2.2 NORMAL_SHIFT | TR-2.2-01..13 | NSH-01..19 | TR-2.2-01..21 | NSH-01..13 | 17/18 共表 |
| §2.3 NORMAL_CTRL | TR-2.3-01..11 | NCT-01..11 | TR-2.3-01..12 | NCT-01..10 | 19 层唯一开关 |
| §2.4 VISUAL | TR-2.4-01..15 | VIS-01..15 | TR-2.4-01..19 | VIS-01..17 | 预选/动作/非法键 |
| §2.5 VISUAL_LINE | TR-2.5-01..19 | VLN-01..20 | TR-2.5-01..22 | VLN-01..19 | 关键差异/UP/DOWN |
| §2.6 VISUAL_SHIFT | TR-2.6-01..12 | VSH-01..14 | TR-2.6-01..12 | VSH-01..12 | 白名单/4/6 |
| §2.7 VLINE_SHIFT | TR-2.7-01..13 | LSH-01..15 | TR-2.7-01..13 | VLS-01..12 | 行选分支 |
| §2.8 G 前缀 | TR-2.8-01..12、TR-2.8a/b | GPR-01..15 | TR-2.8-01..09、TR-2.8a/b | GPR-01..14 | 三层合并 |
| §2.9 右 Shift | TR-2.9-01..07 | RSH-01..07 | TR-2.9-01..04 | RSH-01..08 | 补「右 Shift+数字→F 区」（合并稿缺口） |
| §2.10a D_OP | TR-2.10a-01..17 | DOP-01..16 | TR-2.10a-01..17 | DOP-01..19 | 目标/4/g 位/归层 |
| §2.10b C_OP | TR-2.10b-01..08 | COP-01..12 | TR-2.10b-01..12 | COP-01..12 | 留空行/回 BASE |
| §2.10c Y_OP | TR-2.10c-01..06 | YOP-01..12 | TR-2.10c-01..11 | YOP-01..12 | 补 Esc |
| §2.10d INDENT | TR-2.10d-01..09 | IDP-01..14 | TR-2.10d-01..14 | IND-01..15 | 方向变量 |
| §3 总则 | TR-3.0-01..09 | — | TR-3-01..09 | EXE-01..12 | 计数链/清零 |
| §3.1 operator | TR-3.1-01..10 | OPR-01..10 | TR-3.1-01..10 | OPR-01..10 | 归层/自叠 |
| §3.2 数字 | TR-3.2-01..07 | NUM-01..08 | TR-3.2-01..08 | NUM-01..12 | d3w 不支持 |
| §3.3.1 移动 | TR-3.3.1-01..09 | MOV-01..10 | TR-3.3.1-01..09 | MOV-01..12 | 补 3G/3gg 偏差 |
| §3.3.2 编辑 | TR-3.3.2-01..13 | EDT-01..16 | TR-3.3.2-01..14 | EDT-01..16 | 寄存器类型 |
| §3.3.3 操作符+动作 | TR-3.3.3-01..07 | OPM-01..08 | TR-3.3.3-01..06 | OPM-01..08 | 方向键等价 |
| §3.3.4 行操作 | TR-3.3.4-01..08 | LIN-01..12 | TR-3.3.4-01..12 | LIN-01..12 | 末行/一次删除 |
| §3.3.5 缩进 | TR-3.3.5-01..05 | KBD-* 缩进项 | TR-3.3.5-01..08 | INDT-01..10 | Tab/Shift+Tab |
| §3.3.6 插入 | TR-3.3.6-01..20 | INS-01..20 | TR-3.3.6-01..20 | INS-01..20 | D26/3i/64 |
| §3.3.7 计数 | TR-3.3.7-01..08 | CNT-01..12 | TR-3.3.7-01..12 | CNT-01..12 | 范围/丢弃 |
| §3.3.8 前缀 | TR-3.3.8-01..06 | PFX-01..06 | TR-3.3.8-01..06 | PFX-01..06 | 重识别 |
| §3.3.9 Visual | TR-3.3.9-01..25 | VSL-01..25 | TR-3.3.9-01..25 | VSL-01..24 | 9 偏差 |
| §3.4.1 鼠标速查 | TR-3.4.1-01..08 | MQS-01..05 | TR-3.4.1-01..05 | MQS-01..06 | 指向第三章 |
| §3.4.2 键盘层 | TR-3.4.2-01..14 | KBD-01..16 | TR-3.4.2-01..13 | KBD-01..14 | 修饰分支 |
| §3.4.3 RGB | TR-3.4.3-01..12 | RGB-01..12 | TR-3.4.3-01..12 | 同 RGB 节 | 合并 |
| §3.4.4 不提供 | TR-3.4.4-01..10 | NOP-01..10 | TR-3.4.4-01..10 | NOP-01..10 | 不假装 |
| 二.0 底排 | TR-FN0-* | LAY-05/33/34 | TR-FN0-* | FNR-01..06 | 通用化（去除键盘特定） |
| 二.1 基础规则 | TR-FN1-01..05 | FN-* | TR-FN1-* | FNB-01..05 | 三规则 |
| 二.2 硬件前提 | TR-FN2-01..11 | FNH-* | TR-FN2-* | FNH-01..11 | 能力表 N/A |
| 二.3 键位 | TR-FN3-01..12 | FNK-* | TR-FN3-* | FNK-01..12 | 强制覆盖/沿用 |
| 二.4 处理顺序 | TR-FN4-01..08 | FNO-* | TR-FN4-* | FNO-01..08 | 优先级 |
| 二.5 关系 | TR-FN5-01..09 | FNX-* | TR-FN5-* | FNX-01..07 | bootloader |
| 三.1 进出 | TR-MS1-01..12 | MS-01..12 | TR-MS1-* | MSI-01..13 | 200ms |
| 三.2 键位 | TR-MS2-01..09 | MSK-* | TR-MS2-* | MSK-01..10 | 鼠标码 |
| 三.3 滚轮 | TR-MS3-01..06 | MSW-* | TR-MS3-* | MSW-01..08 | get_mods |
| 三.4 退出 | TR-MS4-01..10 | MSQ-* | TR-MS4-* | MSQ-01..12 | 重识别 |
| §4.1 成对发键 | TR-4.1-01..11 | TR-T4.1-01..12 | TR-E4.1-* | EM-01..13 | 清修饰/和弦 |
| §4.2 消费栈 | TR-4.2-01..14 | TR-T4.2-01..14 | TR-E4.2-* | CS-01..14 | 物理位置 |
| §4.3 影子 | TR-4.3-01..11 | TR-T4.3-01..11 | TR-E4.3-* | SH-01..11 | 兜底 |
| §4.4 无队列 | TR-4.4-01..06 | TR-T4.4-01..07 | TR-E4.4-* | NQ-01..08 | 两上限 |
| §4.5 归一化 | TR-4.5-01..10 | TR-T4.5-01..10 | TR-E4.5-* | NM-01..10 | 四映射 |
| §4.5a 接口/配置 | TR-4.5a-01..14 | TR-T4.5a-01..14 | TR-E4.5a-* | API/CFG-01..09 | 18 字段 |
| §4.5b 执行表 | TR-4.5b-01..24 | TR-T4.5b-01..99 | TR-E4.5b-* | ET-01..47 | 逐码合并 |
| §4.6 键码表 | TR-4.6-01..09 | TR-T4.6-01..15 | TR-E4.6-* | KC-01..18 | 分组 |
| §4.7 多行 | TR-4.7-01..08 | TR-T4.7-01..11 | TR-E4.7-* | ML-01..10 | 6dd |
| §5.0 主代理 | TR-5.0-01..04 | TR-E5.0-01..05 | TR-E5.0-* | E0-01..05 | 禁止写文件 |
| §5.1 文档先行 | TR-5.1-01..04 | TR-E5.1-01..04 | TR-E5.1-* | E1-01..04 | 人工确认 |
| §5.2 验收基线 | TR-5.2-01..05 | TR-E5.2-01..06 | TR-E5.2-* | E2-01..06 | 承接报告必过 |
| §5.3 测试规则 | TR-5.3-01..04 | TR-E5.3-01..06 | TR-E5.3-* | T0 组、E3-01..04 | 三条规则 + 细则并入 T0 |
| §5.4 流程 | TR-5.4-01..14 | TR-E5.4-01..13 | TR-E5.4-* | E4-01..20 | **重写为 0-8 步**（新规格） |
| §5.5 键码预算 | TR-5.5-01..03 | TR-E5.5-01..06 | TR-E5.5-* | E5-01..06 | 键数断言 |
| §5.6 承接报告 | — | — | — | E6-01..14 | **新规格新增章节** |
| 真机汇编 | 附录 B | §12.4 | §8 | D-01..D-20 | 通用化（去键盘特定） |
| GAP/偏差 | 附录 C | §11.4/11.5 | §9 | GAP/ASM 表 | 通用化 |

> 说明：合并稿中「Air75 V2 适配横切检查」「底排约定中的具体键盘示例」「真机汇编中的具体键位」属于键盘特定内容，
> 本文**不收录**，改由各键盘承接报告承载（§5.6 / E6）。三稿的通用测试点已按上表落入对应规则号段。

# 附录 B　与旧版 TESTING.md（v2）的差异

> 旧版：`TESTING-v2-old.md`（323KB，4385 行，3477 条，12 组），规格为旧 16 层方案。
> 新版：本文件，规格为 README @ 53b7491（32 层方案；基线 45c8680）。

| 维度 | 旧 v2 | 新 v3 |
|---|---|---|
| 规格 | 旧 16 层（VIM_LAYER_NORMAL=1 之类） | 32 层（原厂 0-15 + vim 16-31，`LAYER_STATE_32BIT`） |
| 组织 | 12 个测试组（帧模型/断言/时间/变异/状态机/编号/覆盖/边界/TDD/证据/文件结构/完成判定） | 按 README 章节：总则 + 一 VIM + 二 fn + 三 鼠标 + 四 技术设计 + 五 工程规范 + 六 真机 + 七 覆盖 |
| 条数 | 3477 条（三稿不去重，一条一行） | 846 条（三稿合并去重 + 新规格校正；每条五要素） |
| 层表 | 16 层、层号写死 | 32 层、层号由 `vim_cfg` 18 字段指定、不写死 |
| 操作符/前缀 | 旧引擎状态机 | 层化：g/操作符/缩进都是层（20-24），非目标键回原模式重识别 |
| Visual | 旧 Visual 描述 | VISUAL(25)/VSHIFT(26)/VG(27)/VLINE(28)/VLSHIFT(29)/VLINE_G(30)，v 预选 1 字符、V 选整行 |
| vim 开关 | Fn+Caps 开/关（旧默认关闭） | **默认开启**，开机即 Insert；Fn+Caps 关闭 |
| 右 Shift | 懒发送/补左 Shift | 不补；SHIFT 层行为一致；**右 Shift+数字→F 区**（新规格） |
| Shift+Esc | 按下时快照 | 用 QMK 原生组合键码 `S(KC_GRV)`；右 Shift 按 MOD_RSFT 剥离 |
| Fn 层 | 简单继承 | **Fn 按住按物理位置重解析**（TRNS→BASE、NO 吞、VIM_TOGGLE 分支、层键配对释放） |
| 鼠标入口 | 右 Alt（部分键盘不可达） | **底排 Alt 位**（逻辑位置；Win=RAlt / Mac=RCmd） |
| 灯光 | 6 色 | **8 色**（7 状态 + 橙覆盖），落点归承接报告 |
| 底排约定 | 无 | 二.0：Space 右侧 Alt/Fn/Menu/Ctrl、Alt 位定义 |
| 承接报告 | 无 | §5.6：每键盘必须（六节内容 + 硬性同提交） |
| 流程 | 旧 5 步 | §5.4：**0-8 步**（第 0 步承接报告、三路并行、复核循环、第 7 步破坏性+全量、第 8 步回顾评审） |
| 键盘特定内容 | 混入部分规则 | **全部剔除**，只留通用规范；键盘差异/落点写承接报告 |

**旧规格残留自查（必须全部为 0）**：

```
  VIM_LAYER_NORMAL / VIM_LAYER_VISUAL 等旧层号宏
  「16 层」「16层」「共 16 层」作为本项目层数的表述（原厂 0-15 描述除外）
  VIM_LAYER_NORMAL=1、normal_layer=1 等旧默认值
  旧 12 组分组名（宿主帧模型/状态机测试/完成判定等作为组织方式）
  Air75 专属键位/结论（右 Cmd、放弃 VIA、8 色具体 LED 落点）
```

# 附录 C　自查清单与统计

**结构自查**：

| 检查项 | 结果 |
|---|---|
| 按 README 章节组织（一 VIM / 二 fn / 三 鼠标 / 四 技术设计 / 五 工程规范） | ✅ 见目录 |
| 每条规则五要素：规则号 → 测试点 → 怎么测 → 期望 → 失败表现 | ✅ 全部规则表六列（含类型） |
| §5.4 流程 0-8 步写入（含任务基线 0-7 全部内容） | ✅ §5.4 |
| §5.6 承接报告要求写入 | ✅ §5.6 / E6 |
| 32 层规格权威 | ✅ 头部 + LAY 组 |
| 无 Air75 适配章节/键盘特定结论 | ✅ 仅通用口径 |
| 无旧规格残留（16 层旧层表等） | ✅ 附录 B 自查 |
| 测试基础设施（T0/INV/MUT） | ✅ §0.8～§0.10 |
| 真机通用方法 | ✅ 六 |
| 已知偏差/未验证/规格空白 | ✅ §7.3 |

**统计**（生成时核对，提交时快照）：

```
  总行数           1930
  规则条数         846（含 T0 20 / INV 18 / MUT 24 / 真机 20；
                        不含 GAP 20 条已知偏差与 ASM 8 条未验证假设的清单条目）
  类型分布         H 467 / S 114 / S/H 94 / P 72 / H/D 31 / D 23 / P/S 8 / S/D 8
                   / D† 6 / B 4 / H/S 4 / S/P 3 / S/D† 3 / P/B 3 / S/B 2 / B/S 2
                   / P/D 1 / D/P 1
  覆盖矩阵         50 行，README 章节到规则号段全覆盖
  文件规模         1930 行（旧 v2 4385 行 / 323KB；新文件约 90KB）
```
