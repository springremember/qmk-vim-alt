# qmk-vim-fn 测试规则（16 层方案·三稿合并）

> 三份独立稿全部保留、不去重；编号沿用各稿的 R-xxxx，引用时写「A:R-0001」这种形式。


---

# 稿 A（1270 条）

# qmk-vim-fn 测试规则（16 层方案·独立稿 A）

记法：每条规则一行，写作「输入 → 期望 → 断言」；`帧` 指一次 HID 报告（mods 位 + 至多 6 个非修饰键），`零帧` 指一条报告都不产生，`count` 指 glue 里记录的单数字计数，`影子` 指固件自记的物理修饰按压副本。

## 第 1 组 宿主帧模型与断言规范

- R-0001｜输入：任一被测命令结束；期望：宿主记录中不存在只有松开没有按下的键；断言：逐键配对扫描得到的孤儿 release 数为 0。
- R-0002｜输入：NORMAL 层按 q 并松开；期望：宿主零帧；断言：帧记录长度增量为 0。
- R-0003｜输入：NORMAL 层按 h；期望：宿主收到一次左箭头的一按一松；断言：帧序列等于「按下 LEFT、松开 LEFT」两帧。
- R-0004｜输入：执行一条先发 Home 再发 Ctrl+X 的命令；期望：宿主按顺序收到四帧；断言：帧序列的键码依次为 HOME、空、X、空，且第三帧 mods 含 LCTL。
- R-0005｜输入：同一命令连续执行两次；期望：帧序列是单次序列的严格两份；断言：第二段与第一段逐帧相等。
- R-0006｜输入：任意命令；期望：帧序号严格递增；断言：第 i 帧序号小于第 i+1 帧序号。
- R-0007｜输入：任意命令；期望：不出现内容完全相同的相邻两帧；断言：相邻帧的 mods 与 keys 组合不相等。
- R-0008｜输入：测试初始化宿主记录器；期望：帧计数归零且无残留按键；断言：重置后帧数 0、按下集合为空。
- R-0009｜输入：发送一个修饰键；期望：修饰只出现在 mods 位；断言：该帧 keys 为空且对应 mods 位为 1。
- R-0010｜输入：发送 Ctrl+X；期望：单帧内同时含 LCTL 与 X；断言：该帧 mods 含 LCTL、keys 只有 X，且不存在单独的 Ctrl 帧。
- R-0011｜输入：发送 Shift+End；期望：修饰与键合成一份报告；断言：一帧 mods 含 LSFT 且 keys 为 END，整个 tap 总帧数为 2。
- R-0012｜输入：一条命令发送 6 个以上普通键；期望：按 6KRO 分帧且不丢键；断言：每个按下键都在后续帧找到配对松开。
- R-0013｜输入：断言某命令零帧；期望：不以「最后一帧为空」代替；断言：直接比较帧总数增量是否为 0。
- R-0014｜输入：断言某命令恰好 N 帧；期望：N 由期望序列长度算出；断言：帧总数等于 N 且逐帧匹配。
- R-0015｜输入：注入一次按下事件；期望：命令在注入函数返回前已发完；断言：不推进时钟即可观察到全部帧。
- R-0016｜输入：注入一次松开事件；期望：判定只用事件携带的时间戳；断言：改变真实系统时间不影响结果。
- R-0017｜输入：注入一次 tap；期望：按下与松开使用同一物理位置；断言：两条事件的 row/col 相同、pressed 相反。
- R-0018｜输入：记录宿主帧；期望：每帧带时间戳；断言：帧时间序列非降。
- R-0019｜输入：命令先清修饰再发键；期望：宿主先看到 mods 清空的帧再看到按键帧；断言：清修饰帧的索引小于按键帧索引。
- R-0020｜输入：命令结束恢复修饰；期望：宿主看到 mods 恢复帧；断言：末帧 mods 等于命令前快照。
- R-0021｜输入：命令前后修饰相同；期望：不产生多余恢复帧；断言：帧总数与期望序列完全一致。
- R-0022｜输入：执行 VIM_1；期望：count 变为 1 且宿主零帧；断言：帧增量为 0 且 count 等于 1。
- R-0023｜输入：断言层状态；期望：用 layer_state 位判断而不是看帧；断言：layer_state 等于目标层位掩码，帧序列另行断言。
- R-0024｜输入：断言当前模式；期望：模式由唯一模式层位表达；断言：模式掩码内的置位数恰好为 1。
- R-0025｜输入：断言修饰层叠加；期望：模式位与修饰位共存；断言：layer_state 同时含 NORMAL 与 NORMAL_SHIFT。
- R-0026｜输入：断言 TO 切层；期望：旧模式位被清除；断言：切层后 layer_state 中不含旧模式位。
- R-0027｜输入：断言 LM 释放；期望：修饰层位消失且模式位保留；断言：释放后 layer_state 只剩模式位。
- R-0028｜输入：断言宿主收到的字母大小写；期望：大写来自 Shift 和弦；断言：该帧 mods 含 LSFT 且 keys 为对应字母。
- R-0029｜输入：断言命令没有多发字符；期望：出现过的键码集合等于期望集合；断言：帧中键码去重集合与期望集合相等。
- R-0030｜输入：断言命令没有少发字符；期望：实际序列覆盖期望序列；断言：逐帧相等而非仅集合相等。
- R-0031｜输入：断言一次删除只产生一次编辑；期望：只出现一个 Ctrl+X 和弦；断言：mods 含 LCTL 且 keys 含 X 的帧数等于 1。
- R-0032｜输入：断言 dd 只删一次；期望：Ctrl+X 只出现一次；断言：该和弦帧计数等于 1。
- R-0033｜输入：断言 3dd 只删一次；期望：仍是一次 Ctrl+X，只是选区更大；断言：Ctrl+X 帧数为 1 且 Shift+Down 帧数为 2。
- R-0034｜输入：断言退出可视补 Esc；期望：恰好一个 Esc；断言：Esc 按下帧数为 1。
- R-0035｜输入：断言 y 后补 Esc；期望：Ctrl+C 之后紧跟 Esc；断言：帧顺序为 C 和弦、Esc 按下、Esc 松开。
- R-0036｜输入：断言可视 p 不写剪贴板；期望：不发 Ctrl+C；断言：帧中不存在 Ctrl+C 和弦。
- R-0037｜输入：分别注入数字 1 到 9；期望：每个数字都不发宿主；断言：每次注入的帧增量都为 0。
- R-0038｜输入：先按 q 再按 h；期望：h 的行为不受影响；断言：h 的帧序列与未按 q 时逐帧相同。
- R-0039｜输入：只注入一个被吞键的松开；期望：该松开也被吞；断言：帧增量为 0。
- R-0040｜输入：注入一个未被吞键的松开；期望：松开正常发出；断言：松开帧存在且此前有同键按下帧。
- R-0041｜输入：断言零帧的定义；期望：连空报告都不发；断言：记录器未收到任何回调。
- R-0042｜输入：记录中出现空 keys 且 mods 为 0 的帧；期望：该帧不计入命令序列；断言：过滤后序列长度与期望一致。
- R-0043｜输入：同一脚本运行两次；期望：帧序列完全可复现；断言：两次运行的帧序列哈希相等。
- R-0044｜输入：断言键码；期望：使用 QMK 键码常量而不是字符字面量；断言：断言中出现 KC_ 前缀常量。
- R-0045｜输入：断言先移动后编辑；期望：移动帧在编辑帧之前；断言：移动帧索引小于编辑帧索引。
- R-0046｜输入：断言 dd 的选区构造顺序；期望：先 Shift+Down 再 Shift+End 再 Shift+→；断言：三类帧的索引严格递增。
- R-0047｜输入：断言 dd 只发一个 Ctrl+X；期望：不存在逐行循环删除；断言：Ctrl+X 帧数为 1。
- R-0048｜输入：断言多行删除范围；期望：Ctrl+X 前存在 Shift+Down；断言：Shift+Down 帧数等于行数减 1。
- R-0049｜输入：断言 1dd；期望：不需要向下扩行；断言：帧中没有 Shift+Down。
- R-0050｜输入：断言失败输出；期望：同时给出期望帧与实际帧；断言：失败消息包含两段序列。
- R-0051｜输入：检查测试边界；期望：测试只通过注入事件与帧观察行为；断言：测试文件不引用 glue 内部静态函数。
- R-0052｜输入：每个用例开始；期望：层、count、影子、时钟全部重置；断言：重置后模式为 BASE、count 为 0、影子为 0、时间为 0。
- R-0053｜输入：断言用例隔离；期望：前一用例的帧不进入后一用例；断言：每例开始时帧计数为 0。
- R-0054｜输入：断言用例相互独立；期望：执行顺序不影响结果；断言：正序与逆序执行得到相同结果。
- R-0055｜输入：断言帧内键序；期望：按发键顺序填充 keys 槽；断言：keys 数组顺序等于序列顺序。
- R-0056｜输入：断言同帧多键；期望：只有和弦才出现多键；断言：除和弦帧外每帧 keys 长度不超过 1。
- R-0057｜输入：断言松开帧的 mods；期望：等于该时刻仍按住的修饰；断言：松开帧 mods 等于按下帧 mods 去掉已释放修饰。
- R-0058｜输入：快速连按两次同键；期望：两组独立 tap；断言：按下与松开交替出现且按下帧数为 2。
- R-0059｜输入：按住某键不放；期望：只出现一帧按下；断言：期间不产生重复按下帧。
- R-0060｜输入：断言 D 命令前清 Shift；期望：Shift+End 帧不含 LSFT；断言：该帧 mods 为 0。
- R-0061｜输入：断言 D 命令后恢复 Shift；期望：mods 回到命令前快照；断言：末帧 mods 含 LSFT。
- R-0062｜输入：断言 Ctrl+f 的 PageDown；期望：PgDn 帧不带 Ctrl；断言：该帧 mods 为 0。
- R-0063｜输入：断言 NORMAL 按 d；期望：宿主收不到字母 d；断言：帧中不存在键码 D。
- R-0064｜输入：断言层专用键码不泄漏；期望：VIM_* 只存在于固件内部；断言：帧中 keys 全部是 KC_* 基础键。
- R-0065｜输入：断言 VIM_PASSTHRU 不泄漏；期望：重识别后发出原键；断言：帧中不存在 VIM_PASSTHRU。
- R-0066｜输入：断言重识别后的帧；期望：与直接按该键完全相同；断言：两段序列逐帧相等。
- R-0067｜输入：断言消费栈匹配方式；期望：按物理行列匹配；断言：按下与松开事件的 row/col 相同。
- R-0068｜输入：断言跨层松开；期望：仍按按下时缓存层解析；断言：按下在 NORMAL、松开时已切 BASE，该松开仍被吞。
- R-0069｜输入：断言消费栈深度；期望：8 个同时按下的键都能记录；断言：8 次按下后栈深为 8。
- R-0070｜输入：断言消费栈已满；期望：第 9 个按下不再入栈但仍放行；断言：栈深仍为 8 且该键帧已发出。
- R-0071｜输入：断言消费栈后进先出；期望：乱序松开也能全部抵消；断言：所有被吞键的松开都不产生帧。
- R-0072｜输入：断言无队列；期望：注入返回后不再产生新帧；断言：等待任意时长后帧数不变。
- R-0073｜输入：断言不依赖周期钩子；期望：除右 Alt 与 Space 长按外没有扫描回调发键；断言：不推进事件时帧数不变。
- R-0074｜输入：断言同步发键；期望：一次按键事件内完成整条命令；断言：单次注入产生的帧数等于期望值。
- R-0075｜输入：断言不阻塞；期望：命令执行期间不调用等待函数；断言：等待函数桩的调用计数为 0。
- R-0076｜输入：断言层与帧分离；期望：层错与帧错分别报错；断言：两条断言各自产生独立失败消息。
- R-0077｜输入：断言一条规则只测一个行为；期望：失败能定位到单点；断言：每条用例只含一个期望帧序列。
- R-0078｜输入：断言用例命名；期望：名称包含行为与期望；断言：名称能唯一对应规则编号。
- R-0079｜输入：断言红灯证据；期望：功能未实现时用例失败而不是跳过；断言：运行结果为失败计数大于 0。
- R-0080｜输入：对被测行为做变异；期望：删掉该行为后用例失败；断言：变异体运行返回非零。
- R-0081｜输入：断言零帧用例不是空转；期望：它与正常用例的期望不同；断言：把实现改成发一个键时该用例失败。
- R-0082｜输入：断言单命令动作上限；期望：最多 256 个按键动作；断言：动作计数到 256 后不再新增。
- R-0083｜输入：断言到达动作上限后的行为；期望：同向移动不再扩展且不丢键错乱；断言：动作数停在 256 且键序列前缀正确。
- R-0084｜输入：断言计数展开帧数；期望：帧数等于单次键数乘 count；断言：3j 的 DOWN 按下帧数为 3。
- R-0085｜输入：断言单次键数；期望：每条命令的单次键数是常量；断言：该常量等于实测帧数。
- R-0086｜输入：断言命令后无残留按键；期望：所有按下都已松开；断言：结束时按下集合为空。
- R-0087｜输入：命令中按到非法键；期望：不改变按下集合；断言：非法键之后按下集合仍为空。
- R-0088｜输入：断言内部标记不泄漏；期望：修饰开关只改 mods；断言：帧中不出现额外 keys。
- R-0089｜输入：断言 Shift 跨多帧保持；期望：区间内每帧都含 LSFT；断言：连续帧的 mods 均含 LSFT。
- R-0090｜输入：断言 Shift 只释放一次；期望：收尾时 mods 由含变不含只发生一次；断言：mods 变化次数为 1。
- R-0091｜输入：断言多行选择不逐行删除；期望：只有一次 Ctrl+X；断言：Ctrl+X 帧数为 1。
- R-0092｜输入：断言 6dd 的 Shift+Down 次数；期望：恰好 5 次；断言：该和弦帧数为 5。
- R-0093｜输入：断言 6dd 的 Shift+End 次数；期望：恰好 1 次；断言：该和弦帧数为 1。
- R-0094｜输入：断言 6dd 的 Shift+→ 次数；期望：恰好 1 次；断言：该和弦帧数为 1。
- R-0095｜输入：断言行尾换行被纳入；期望：Ctrl+X 之前有 Shift+→；断言：Shift+→ 帧索引大于 Shift+End 帧索引。
- R-0096｜输入：断言行级粘贴；期望：走行级 p 序列；断言：帧中含 End 与 Shift+Enter。
- R-0097｜输入：断言字符级粘贴；期望：先右移再粘贴；断言：首帧为 RIGHT 且随后出现 Ctrl+V。
- R-0098｜输入：断言行级 P；期望：不额外新建行；断言：帧序列与行级 P 的期望一致。
- R-0099｜输入：断言非空插入退出补偿；期望：补一个 Left；断言：Left 按下帧数为 1。
- R-0100｜输入：断言 i 的空插入退出；期望：不补 Left；断言：Left 按下帧数为 0。
- R-0101｜输入：断言 a 与 A 的空插入退出；期望：各补一个 Left；断言：两次用例的 Left 帧数都为 1。
## 第 2 组 时间确定性（200ms / 3s / 32 位）

- R-0102｜输入：右 Alt 按下后 199ms 松开；期望：判为短按；断言：模式切入 MOUSE 且宿主零帧。
- R-0103｜输入：右 Alt 按下后 200ms 松开；期望：判为长按；断言：不切 MOUSE 且宿主收到 RAlt 一按一松。
- R-0104｜输入：右 Alt 按下后 201ms 松开；期望：判为长按；断言：行为与 200ms 用例相同。
- R-0105｜输入：右 Alt 按下后 0ms 松开；期望：判为短按；断言：切入 MOUSE。
- R-0106｜输入：右 Alt 按下并在 150ms 时检查；期望：尚未补发 RAlt；断言：宿主零帧。
- R-0107｜输入：右 Alt 按住到恰好 200ms；期望：此刻补发 RAlt 按下；断言：200ms 时刻出现 RAlt 按下帧。
- R-0108｜输入：右 Alt 按住 500ms 后松开；期望：先有按下再有松开；断言：两帧配对且中间无其他键。
- R-0109｜输入：右 Alt 短按进入 MOUSE 后再次短按；期望：退回进入前模式；断言：layer_state 等于进入前记录值。
- R-0110｜输入：右 Alt 长按作为修饰再按 a；期望：宿主收到 RAlt+A；断言：该帧 mods 含 RALT。
- R-0111｜输入：右 Alt 长按松开后短按；期望：短按进入 MOUSE；断言：MOUSE 层位为 1。
- R-0112｜输入：鼠标模式 Space 短按；期望：左键单击；断言：MS_BTN1 一按一松且按下时长小于 200ms。
- R-0113｜输入：鼠标模式 Space 按住 199ms 松开；期望：单击；断言：MS_BTN1 只出现一组 tap。
- R-0114｜输入：鼠标模式 Space 按住到 200ms；期望：进入拖动；断言：MS_BTN1 保持按下状态。
- R-0115｜输入：鼠标模式 Space 长按后松开；期望：释放左键；断言：出现 MS_BTN1 松开帧。
- R-0116｜输入：鼠标模式 Space 按下 150ms 时检查；期望：尚未决定单击或拖动；断言：没有 MS_BTN1 帧。
- R-0117｜输入：时间戳发生倒退；期望：按无符号差值计算不产生负时长；断言：判定结果仍落在短按或长按之一且不崩溃。
- R-0118｜输入：32 位计时器在最大值后回绕；期望：经过时长仍正确；断言：回绕前后相差 10ms 得到 10。
- R-0119｜输入：16 位计时器到 65535 后回绕；期望：不得据此判断 3s 窗口；断言：实现只调用 32 位读取与 32 位求差。
- R-0120｜输入：窗口开启后经过 65536ms；期望：窗口早已过期；断言：不再判定为宽限内。
- R-0121｜输入：宽限窗口第 2999ms 按 Esc；期望：仍在窗口内；断言：宿主收到真 Esc。
- R-0122｜输入：宽限窗口第 3000ms 按 Esc；期望：已过期；断言：按 Insert 规则回 NORMAL 且宿主零帧。
- R-0123｜输入：宽限窗口第 3001ms 按 Esc；期望：已过期；断言：行为与 3000ms 用例相同。
- R-0124｜输入：窗口内按 Esc 发出真 Esc；期望：重置窗口计时；断言：重置后再过 2999ms 仍判宽限内。
- R-0125｜输入：重置后再过 3000ms；期望：窗口过期；断言：再次按 Esc 回 NORMAL。
- R-0126｜输入：从 i 进入 Insert 后立即按 Esc；期望：不开启宽限；断言：回 NORMAL 且宿主零帧。
- R-0127｜输入：开机即为 Insert 时按 Esc；期望：不开启宽限；断言：回 NORMAL 且宿主零帧。
- R-0128｜输入：Caps 开启 vim 后按 Esc；期望：不开启宽限；断言：回 NORMAL 且宿主零帧。
- R-0129｜输入：从 o 进入 Insert 后按 Esc；期望：不开启宽限；断言：回 NORMAL 且宿主零帧。
- R-0130｜输入：NORMAL 空闲按 Esc；期望：开启 3s 窗口；断言：窗口起点等于该次 release 的时间戳。
- R-0131｜输入：NORMAL 空闲 Esc 后立刻再按 Esc；期望：发真 Esc 并重置窗口；断言：第二个 Esc 按下帧存在。
- R-0132｜输入：宽限窗口过期瞬间按 Esc；期望：按时序判为过期；断言：不进入宽限分支。
- R-0133｜输入：宽限窗口内按住 Esc 250ms；期望：仍发真 Esc；断言：帧中存在 Esc 且层保持 BASE。
- R-0134｜输入：宽限窗口外按住 Esc 250ms；期望：回 NORMAL 且零帧；断言：帧增量为 0。
- R-0135｜输入：宽限窗口外短按 Esc 100ms；期望：回 NORMAL 且零帧；断言：帧增量为 0。
- R-0136｜输入：宽限窗口内短按 Esc 100ms；期望：发真 Esc 并留在 Insert；断言：Esc 一按一松且层位仍 BASE。
- R-0137｜输入：宽限窗口内按住 Esc 200ms；期望：按 200ms 规则回 NORMAL；断言：层位 NORMAL 且无 Esc 帧。
- R-0138｜输入：宽限窗口内按住 Esc 199ms；期望：发真 Esc；断言：Esc 一按一松。
- R-0139｜输入：Esc 的按下与松开跨越 3s 窗口边界；期望：只按按下时状态与按住时长判定；断言：结果与单独按 Esc 相同。
- R-0140｜输入：Esc 按住期间按其他键；期望：不取消判定；断言：松开时结果与未按其他键相同。
- R-0141｜输入：Esc 按下后 vim 被关闭；期望：丢弃本次判定；断言：松开仍被吞且宿主零帧。
- R-0142｜输入：Esc 按下后 vim 关闭又开启；期望：仍丢弃本次判定；断言：松开后宿主零帧。
- R-0143｜输入：不推进时钟直接调用扫描；期望：不改变任何判定；断言：帧数不变。
- R-0144｜输入：扫描周期为 1ms 并推进到 200ms；期望：长按判定精确；断言：第 200 次扫描后出现 RAlt 按下。
- R-0145｜输入：扫描周期为 10ms 并推进到 200ms；期望：补发误差不超过一个周期；断言：补发落在 200ms 到 210ms 之间。
- R-0146｜输入：右 Alt 在 199ms 松开且扫描未到 200ms；期望：短按；断言：没有 RAlt 帧。
- R-0147｜输入：右 Alt 在 200ms 松开且扫描恰在 200ms；期望：长按；断言：先补发 RAlt 按下再发松开。
- R-0148｜输入：同一逻辑用不同扫描频率执行；期望：结果一致；断言：1ms 与 10ms 扫描的帧序列相同。
- R-0149｜输入：运行中手动改动系统日期；期望：判定不受影响；断言：只用单调计时器。
- R-0150｜输入：3s 窗口跨越计时器回绕；期望：仍正确过期；断言：32 位求差结果等于真实毫秒差。
- R-0151｜输入：32 位求差超过 2 的 31 次方；期望：按无符号处理；断言：不出现负窗口或提前判定。
- R-0152｜输入：窗口从未开启时读取窗口起点；期望：不误判为宽限内；断言：存在独立的窗口有效标志且为 0。
- R-0153｜输入：窗口未开启时按 Esc；期望：走普通 Insert 规则；断言：回 NORMAL。
- R-0154｜输入：窗口过期后读取有效标志；期望：标志被清除；断言：标志为 0。
- R-0155｜输入：连续两次从 NORMAL 空闲按 Esc；期望：窗口起点被重置而非叠加；断言：第二次按下后 2999ms 仍判宽限内。
- R-0156｜输入：橙色提示窗口第 2999ms 观察灯光；期望：显示橙色；断言：颜色值等于橙色常量。
- R-0157｜输入：橙色提示窗口第 3000ms 观察灯光；期望：恢复绿色；断言：颜色值等于绿色常量。
- R-0158｜输入：持续打字 65536ms 后再观察灯光；期望：不出现假橙；断言：32 位计时下颜色始终为绿。
- R-0159｜输入：按下数字 3 后 1ms 观察灯光；期望：显示黄色；断言：颜色值等于黄色常量。
- R-0160｜输入：按下数字 3 后等待 10000ms；期望：仍显示黄色；断言：颜色值仍为黄色。
- R-0161｜输入：按下数字 3 后再按 j；期望：黄色消失；断言：颜色回到蓝色。
- R-0162｜输入：注入时间从 0 开始；期望：所有时间比较以 0 为基准；断言：没有未初始化时间导致的误判。
- R-0163｜输入：同一毫秒内完成按下与松开；期望：时长 0 按短按处理；断言：判定为短按。
- R-0164｜输入：右 Alt 短按判定后立即再次按下；期望：第二次独立计时；断言：第二次仍按自身时长判定。
- R-0165｜输入：右 Alt 长按期间再按另一个键；期望：不重复判定；断言：RAlt 按下帧只出现一次。
- R-0166｜输入：长按右 Alt 期间按 Esc；期望：Esc 走自己的判定；断言：Esc 的帧结果不受 RAlt 影响。
- R-0167｜输入：Space 拖动期间移动指针；期望：拖动持续；断言：MS_BTN1 始终未松开。
- R-0168｜输入：Space 拖动期间按其他键；期望：退出鼠标模式并释放鼠标键；断言：MS_BTN1 松开帧出现且指针停止。
- R-0169｜输入：Space 按住恰 200ms；期望：进入拖动；断言：判定阈值为大于等于 200ms。
- R-0170｜输入：把时钟一次推进 3600000ms；期望：3s 窗口已过期；断言：Esc 回 NORMAL。
- R-0171｜输入：把时钟推进 4294967296ms；期望：32 位求差仍正确；断言：窗口判定与推进前一致。
- R-0172｜输入：不推进时钟跑完 3s 窗口用例；期望：仍按注入时间判定；断言：结果确定且可复现。
- R-0173｜输入：重复运行时间用例 100 次；期望：结果完全一致；断言：失败计数为 0 且无真实时钟依赖。
- R-0174｜输入：运行时间相关用例；期望：不使用 sleep 等待；断言：单用例耗时小于 50ms。
- R-0175｜输入：检查发键路径；期望：不调用阻塞等待；断言：等待函数桩调用计数为 0。
- R-0176｜输入：检查计时调用；期望：全部走 32 位接口；断言：代码中不出现 16 位求差调用。
- R-0177｜输入：检查 200ms 阈值常量；期望：值为 200；断言：常量等于 200。
- R-0178｜输入：检查 3s 阈值常量；期望：值为 3000；断言：常量等于 3000。
- R-0179｜输入：检查 64 键录制上限；期望：与时间无关；断言：超过 64 只由键数触发而非时间。
- R-0180｜输入：检查 256 动作上限；期望：与时间无关；断言：截断只由动作计数触发。
- R-0181｜输入：时间相关用例失败；期望：输出可诊断信息；断言：失败消息包含按下时间、松开时间与判定结果。
## 第 3 组 16 层与触发方式

- R-0182｜输入：统计固件声明的层；期望：刚好 16 层；断言：层枚举元素个数等于 16。
- R-0183｜输入：检查 16 个层号配置字段；期望：任意两个字段值不同；断言：16 个值去重后仍为 16 个。
- R-0184｜输入：检查每个层号取值；期望：落在 0 到 15；断言：每个层号都满足小于等于 15。
- R-0185｜输入：尝试配置第 17 个层；期望：构建或启动校验拒绝；断言：配置校验返回失败。
- R-0186｜输入：检查每个 LM 使用的层号；期望：可用 4 位表示；断言：层号与 0x0F 按位与后等于自身。
- R-0187｜输入：检查构建宏；期望：不定义 32 位层状态；断言：LAYER_STATE_32BIT 未开启。
- R-0188｜输入：检查层状态类型宽度；期望：为 16 位；断言：sizeof(layer_state_t) 等于 2。
- R-0189｜输入：开机后按字母 a；期望：按 BASE 层解析；断言：宿主收到 a 且无任何模式层介入。
- R-0190｜输入：开机后读取模式层；期望：处于 BASE；断言：模式掩码中没有 NORMAL、VISUAL、MOUSE 位。
- R-0191｜输入：执行 TO(NORMAL)；期望：清除此前所有层位；断言：layer_state 只剩 NORMAL 位。
- R-0192｜输入：NORMAL 下执行 TO(VISUAL)；期望：不保留 NORMAL；断言：layer_state 只剩 VISUAL 位。
- R-0193｜输入：连续两次 TO 不同层；期望：不产生嵌套；断言：层状态中只有一个模式层位。
- R-0194｜输入：按住 MO 层键；期望：叠加该层；断言：layer_state 同时含该层与当前模式层。
- R-0195｜输入：松开 MO 层键；期望：只撤销该层；断言：模式层位保留。
- R-0196｜输入：按下 LM 层键；期望：层位与真实修饰同时生效；断言：layer_state 含该层且宿主 mods 含对应修饰。
- R-0197｜输入：松开 LM 层键；期望：层位与修饰同时撤销；断言：layer_state 与宿主 mods 都回到按下前。
- R-0198｜输入：修饰层某格为 KC_TRNS；期望：解析穿透到下一层；断言：解析结果等于下一层同位置键码。
- R-0199｜输入：某格为 KC_NO；期望：该键被吞；断言：按下与松开都零帧。
- R-0200｜输入：检查 NORMAL_CTRL 普通字母格；期望：写 BASE 值；断言：该格不等于 KC_TRNS 且等于 BASE 同位置键码。
- R-0201｜输入：检查 CAPS_HOLD 字母格；期望：写 BASE 值；断言：解析结果为对应字母。
- R-0202｜输入：检查 CAPS_HOLD 数字格；期望：写 BASE 值；断言：解析结果为对应数字。
- R-0203｜输入：检查操作符层非目标格；期望：写 VIM_PASSTHRU；断言：该格键码等于 VIM_PASSTHRU。
- R-0204｜输入：glue 收到 VIM_PASSTHRU；期望：切回来源模式并重识别该键；断言：重识别调用一次且层位已回来源模式。
- R-0205｜输入：检查操作符层数字格；期望：保持 VIM_1 到 VIM_9 映射；断言：解析结果为 VIM_n 而非 VIM_PASSTHRU。
- R-0206｜输入：按住 Fn 时按会触发 TO 的键；期望：vim 不发 TO；断言：layer_state 始终保留 FN 位。
- R-0207｜输入：按住 Fn 时按 Fn 层未定义键；期望：吞掉；断言：宿主零帧。
- R-0208｜输入：松开 Fn；期望：回到按住前的模式；断言：layer_state 等于按下 Fn 前的快照。
- R-0209｜输入：Fn 与 Caps 同按；期望：触发 VIM_TOGGLE；断言：vim 开关状态翻转一次。
- R-0210｜输入：Fn 与 Esc 同按并按住 3s；期望：触发 EEPROM reset；断言：reset 调用一次且不走 Esc 判定。
- R-0211｜输入：同一层号被两个字段使用；期望：启动校验拒绝；断言：初始化返回错误。
- R-0212｜输入：开机后不按任何键；期望：BASE 为唯一生效层；断言：键码解析全部走 BASE。
- R-0213｜输入：BASE 层按左 Shift；期望：发出左 Shift；断言：宿主 mods 含 LSFT 且层位不变。
- R-0214｜输入：Insert 下按 Esc 进入 NORMAL；期望：层位唯一；断言：layer_state 等于 NORMAL 位掩码。
- R-0215｜输入：NORMAL 下按 v；期望：切到 VISUAL；断言：层位为 VISUAL 且预选帧已发。
- R-0216｜输入：NORMAL 下按 d；期望：切到 D_OP；断言：层位为 D_OP 且宿主零帧。
- R-0217｜输入：NORMAL 下按 c；期望：切到 C_OP；断言：层位为 C_OP 且宿主零帧。
- R-0218｜输入：NORMAL 下按 y；期望：切到 Y_OP；断言：层位为 Y_OP 且宿主零帧。
- R-0219｜输入：NORMAL 下按 g；期望：切到 G；断言：层位为 G 且宿主零帧。
- R-0220｜输入：NORMAL 下按数字 1；期望：不切层；断言：层位仍为 NORMAL。
- R-0221｜输入：NORMAL 下按 VIM_V 对应键；期望：先发预选键再切层；断言：Shift+→ 帧索引小于层位变为 VISUAL 的时刻。
- R-0222｜输入：NORMAL 下按 v；期望：预选一个字符；断言：帧中出现一次 Shift+→ 且仅一次。
- R-0223｜输入：VIM_V 执行后检查层位；期望：层位为 VISUAL；断言：layer_state 等于 VISUAL 位。
- R-0224｜输入：NORMAL_SHIFT 下按 v；期望：进入 VISUAL_LINE；断言：层位为 VISUAL_LINE。
- R-0225｜输入：进入 VISUAL_LINE；期望：先选中整行；断言：帧序为 Home 后接 Shift+End。
- R-0226｜输入：VIM_VLINE 执行后检查层位；期望：层位为 VISUAL_LINE；断言：layer_state 等于 VISUAL_LINE 位。
- R-0227｜输入：右 Alt 短按；期望：切到 MOUSE；断言：层位为 MOUSE。
- R-0228｜输入：直接执行 TO(mouse_layer)；期望：进入 MOUSE 并记录来源；断言：来源层变量等于进入前的模式层。
- R-0229｜输入：按住 Fn 键；期望：FN 层生效；断言：layer_state 含 FN 位。
- R-0230｜输入：NORMAL 下按左 Shift；期望：进入 NORMAL_SHIFT；断言：layer_state 含 NORMAL_SHIFT 位。
- R-0231｜输入：NORMAL 下按右 Shift；期望：不进入 NORMAL_SHIFT；断言：layer_state 不含 NORMAL_SHIFT 位。
- R-0232｜输入：VISUAL 下按 Shift；期望：进入 VISUAL_SHIFT；断言：layer_state 含 VISUAL_SHIFT 位。
- R-0233｜输入：VISUAL_LINE 下按 Shift；期望：进入同一个 VISUAL_SHIFT 层；断言：两种情况下的层位掩码相同。
- R-0234｜输入：NORMAL 下按左 Ctrl；期望：进入 NORMAL_CTRL；断言：layer_state 含 NORMAL_CTRL 位。
- R-0235｜输入：NORMAL 下按 Caps；期望：进入 CAPS_HOLD；断言：layer_state 含 CAPS_HOLD 位。
- R-0236｜输入：NORMAL 下按 g 进入 G；期望：记录来源为 NORMAL；断言：来源模式变量等于 NORMAL。
- R-0237｜输入：VISUAL 下按 g 进入 G；期望：记录来源为 VISUAL；断言：来源模式变量等于 VISUAL。
- R-0238｜输入：VISUAL_LINE 下按 g 进入 G；期望：记录来源为 VISUAL_LINE；断言：来源模式变量等于 VISUAL_LINE。
- R-0239｜输入：NORMAL 下按 d 进入 D_OP；期望：模式位唯一；断言：模式掩码内只有 D_OP。
- R-0240｜输入：NORMAL 下按 c 进入 C_OP；期望：模式位唯一；断言：模式掩码内只有 C_OP。
- R-0241｜输入：NORMAL 下按 y 进入 Y_OP；期望：模式位唯一；断言：模式掩码内只有 Y_OP。
- R-0242｜输入：NORMAL_SHIFT 下按大于号；期望：进入 INDENT 且方向为正；断言：方向变量等于 1 且层位为 INDENT。
- R-0243｜输入：NORMAL_SHIFT 下按小于号；期望：进入 INDENT 且方向为负；断言：方向变量等于 -1 且层位为 INDENT。
- R-0244｜输入：NORMAL_SHIFT 下按 Z；期望：进入 Z_OP；断言：层位为 Z_OP 且宿主零帧。
- R-0245｜输入：NORMAL 下按住左 Shift；期望：模式层与修饰层共存；断言：模式掩码外的置位数为 1 且 NORMAL 仍在。
- R-0246｜输入：松开左 Shift；期望：撤销修饰层；断言：layer_state 只剩 NORMAL。
- R-0247｜输入：NORMAL 下按住左 Ctrl；期望：修饰层生效；断言：NORMAL 与 NORMAL_CTRL 同时置位。
- R-0248｜输入：松开左 Ctrl；期望：回到 NORMAL；断言：layer_state 只剩 NORMAL。
- R-0249｜输入：VISUAL 下按住 Shift；期望：修饰层叠加；断言：VISUAL 与 VISUAL_SHIFT 同时置位。
- R-0250｜输入：VISUAL_LINE 下按住 Shift；期望：修饰层叠加；断言：VISUAL_LINE 与 VISUAL_SHIFT 同时置位。
- R-0251｜输入：从 VISUAL 进入 VISUAL_SHIFT 后松开 Shift；期望：回到 VISUAL；断言：层位为 VISUAL。
- R-0252｜输入：从 VISUAL_LINE 进入 VISUAL_SHIFT 后松开 Shift；期望：回到 VISUAL_LINE；断言：层位为 VISUAL_LINE。
- R-0253｜输入：按住 Caps；期望：CAPS_HOLD 与左 Ctrl 同时生效；断言：层位含 CAPS_HOLD 且宿主 mods 含 LCTL。
- R-0254｜输入：松开 Caps；期望：回到原模式；断言：层位等于按下前模式且 Ctrl 已释放。
- R-0255｜输入：vim 关闭时按 Caps；期望：不进入 CAPS_HOLD；断言：层位不含 CAPS_HOLD 且仍发左 Ctrl。
- R-0256｜输入：vim 关闭时按右 Shift 加 a；期望：按普通键盘处理；断言：帧 mods 含 RSFT、keys 为 A 且只出现一组 tap。
- R-0257｜输入：vim 开启时按右 Shift；期望：不进入 NORMAL_SHIFT；断言：层位不含 NORMAL_SHIFT。
- R-0258｜输入：按数字 3 后执行 TO(VISUAL)；期望：count 被清零；断言：切层后 count 等于 0。
- R-0259｜输入：按数字 3 后按 d 进入 D_OP；期望：count 保留；断言：层位为 D_OP 且 count 等于 3。
- R-0260｜输入：按数字 3 后按 c 进入 C_OP；期望：count 保留；断言：层位为 C_OP 且 count 等于 3。
- R-0261｜输入：按数字 3 后按 y 进入 Y_OP；期望：count 保留；断言：层位为 Y_OP 且 count 等于 3。
- R-0262｜输入：按数字 3 后按大于号进入 INDENT；期望：count 保留；断言：层位为 INDENT 且 count 等于 3。
- R-0263｜输入：按数字 3 后按 Z 进入 Z_OP；期望：count 保留；断言：层位为 Z_OP 且 count 等于 3。
- R-0264｜输入：按数字 3 后按 g 进入 G；期望：count 保留到执行；断言：层位为 G 且 count 仍为 3。
- R-0265｜输入：D_OP 中执行 TO(VISUAL)；期望：未完成操作符被丢弃；断言：随后按 w 只产生 VISUAL 的 w 行为，不产生 dw。
- R-0266｜输入：G 层中执行 TO(VISUAL)；期望：g 前缀被丢弃；断言：随后按 g 不会执行 gg。
- R-0267｜输入：切层丢弃前缀；期望：第一次 g 的标志被清除；断言：first_g 变量等于 0。
- R-0268｜输入：任意时刻检查模式层；期望：严格互斥；断言：模式掩码内 popcount 等于 1。
- R-0269｜输入：同时按住 Shift 与 Ctrl；期望：修饰层可共存；断言：layer_state 同时含 NORMAL_SHIFT 与 NORMAL_CTRL。
- R-0270｜输入：MOUSE 中再次 TO(MOUSE)；期望：来源层不被覆盖；断言：来源层变量保持第一次进入前的值。
- R-0271｜输入：从 MOUSE 退出；期望：回到来源层；断言：layer_state 等于来源层位。
- R-0272｜输入：Fn 与 vim 同时可响应；期望：Fn 优先；断言：glue 的命令计数为 0 且 FN 层键位执行。
- R-0273｜输入：NORMAL 下按 q；期望：吞掉；断言：宿主零帧。
- R-0274｜输入：NORMAL 下按 F5；期望：透传；断言：帧中出现 F5 一按一松。
- R-0275｜输入：NORMAL 下按音量加；期望：透传；断言：帧中出现音量加键码。
- R-0276｜输入：Fn 与数字 1 同按；期望：发出 F1；断言：帧中出现 F1 且无数字 1。
- R-0277｜输入：Fn 层按未定义符号；期望：吞掉；断言：宿主零帧。
- R-0278｜输入：Fn 键自身按下与松开；期望：都放行；断言：FN 层能正常开启与关闭。
- R-0279｜输入：Fn 松开事件到达时 FN 层仍激活；期望：该松开放行；断言：FN 层位被清除且无卡层。
- R-0280｜输入：CAPS_HOLD 层中按 Caps 自身；期望：放行该事件；断言：层能正常退出。
- R-0281｜输入：NORMAL_SHIFT 中松开 Shift；期望：解析回到 NORMAL；断言：按 h 得到左箭头而不是吞键。
- R-0282｜输入：NORMAL_SHIFT 中按 h；期望：该格为 KC_NO；断言：宿主零帧。
- R-0283｜输入：NORMAL_SHIFT 中按 k；期望：该格为 KC_NO；断言：宿主零帧。
- R-0284｜输入：NORMAL_SHIFT 中按 l；期望：该格为 KC_NO；断言：宿主零帧。
- R-0285｜输入：VISUAL_SHIFT 中按 d；期望：产生 VIM_D_UPPER；断言：执行表命中大写 D 条目。
- R-0286｜输入：VISUAL_SHIFT 中按数字 4；期望：产生 VIM_DOLLAR；断言：宿主收到 End。
- R-0287｜输入：VISUAL_SHIFT 中按数字 6；期望：产生 VIM_CARET；断言：宿主收到 Home。
- R-0288｜输入：VISUAL_SHIFT 中按白名单外字母；期望：吞掉；断言：宿主零帧且层位不变。
- R-0289｜输入：触发 VIM_VLINE；期望：切到 VISUAL_LINE；断言：层位为 VISUAL_LINE 且预选整行帧已发。
- R-0290｜输入：VISUAL 中按 Shift+v；期望：切到 VISUAL_LINE；断言：层位为 VISUAL_LINE。
- R-0291｜输入：VISUAL_LINE 中按 v；期望：切到 VISUAL；断言：层位为 VISUAL。
- R-0292｜输入：VISUAL_SHIFT 中来源为 VISUAL 时按 v；期望：切到 VISUAL_LINE；断言：层位为 VISUAL_LINE。
- R-0293｜输入：VISUAL_SHIFT 中来源为 VISUAL_LINE 时按 v；期望：切到 VISUAL；断言：层位为 VISUAL。
- R-0294｜输入：G 层按非 g 键；期望：先回来源模式再重识别；断言：层位先回到来源模式且该键按来源语义执行。
- R-0295｜输入：G 层按 Esc；期望：回来源模式且不消费 Esc；断言：Esc 按来源模式规则继续处理。
- R-0296｜输入：G 层按 g；期望：执行后回来源模式；断言：层位等于来源层且只执行一次跳转。
- R-0297｜输入：D_OP 按非目标键；期望：回 NORMAL 并重识别；断言：该键按 NORMAL 语义执行且不产生删除。
- R-0298｜输入：C_OP 按非目标键；期望：回 NORMAL 并重识别；断言：该键按 NORMAL 语义执行且不进入 Insert。
- R-0299｜输入：Y_OP 按非目标键；期望：回 NORMAL 并重识别；断言：该键按 NORMAL 语义执行且不复制。
- R-0300｜输入：INDENT 按非目标键；期望：回 NORMAL 并重识别；断言：层位为 NORMAL 且该键按 NORMAL 语义执行。
- R-0301｜输入：Z_OP 按非 Z 键；期望：回 NORMAL 并重识别；断言：层位为 NORMAL 且该键按 NORMAL 语义执行。
- R-0302｜输入：Z_OP 按 Esc；期望：回 NORMAL 且 Esc 透传；断言：宿主收到一个 Esc。
- R-0303｜输入：任一操作符层按 Esc；期望：回原模式且 Esc 发给宿主；断言：宿主 Esc 按下帧数为 1。
- R-0304｜输入：VISUAL 按 d；期望：回 NORMAL；断言：层位为 NORMAL。
- R-0305｜输入：VISUAL 按 x；期望：回 NORMAL；断言：层位为 NORMAL。
- R-0306｜输入：VISUAL 按 y；期望：回 NORMAL；断言：层位为 NORMAL。
- R-0307｜输入：VISUAL 按 p；期望：回 NORMAL；断言：层位为 NORMAL。
- R-0308｜输入：VISUAL 按 c；期望：进 Insert；断言：层位为 BASE。
- R-0309｜输入：VISUAL 按 s；期望：进 Insert；断言：层位为 BASE。
- R-0310｜输入：VISUAL_LINE 按 d；期望：回 NORMAL；断言：层位为 NORMAL。
- R-0311｜输入：VISUAL_LINE 按 c；期望：进 Insert；断言：层位为 BASE。
- R-0312｜输入：NORMAL 按左 Alt；期望：不使用 LM 层；断言：layer_state 中不新增 Alt 专用层。
- R-0313｜输入：NORMAL 按左 GUI；期望：不使用 LM 层；断言：layer_state 中不新增 GUI 专用层。
- R-0314｜输入：NORMAL 按左 Alt；期望：宿主看到 Alt 按下；断言：帧 mods 含 LALT。
- R-0315｜输入：NORMAL 按左 GUI；期望：宿主看到 GUI 按下；断言：帧 mods 含 LGUI。
- R-0316｜输入：NORMAL 按左 Shift；期望：宿主看到 Shift 按下；断言：帧 mods 含 LSFT。
- R-0317｜输入：NORMAL 按左 Ctrl；期望：宿主看到 Ctrl 按下；断言：帧 mods 含 LCTL。
- R-0318｜输入：NORMAL_CTRL 层按字母 c；期望：解析为 BASE 的 c；断言：宿主收到 Ctrl+C 而不是吞键。
- R-0319｜输入：NORMAL 层数字 4 位；期望：解析为 VIM_4；断言：该位置键码等于 VIM_4。
- R-0320｜输入：NORMAL_SHIFT 层数字 4 位；期望：解析为 VIM_DOLLAR；断言：该位置键码等于 VIM_DOLLAR。
- R-0321｜输入：NORMAL 层数字 6 位；期望：解析为 VIM_6；断言：该位置键码等于 VIM_6。
- R-0322｜输入：NORMAL_SHIFT 层数字 6 位；期望：解析为 VIM_CARET；断言：该位置键码等于 VIM_CARET。
- R-0323｜输入：NORMAL_SHIFT 层等号位；期望：解析为 VIM_DOWN_HOME；断言：该位置键码等于 VIM_DOWN_HOME。
- R-0324｜输入：VISUAL_LINE 层数字 0 位；期望：解析为 KC_NO；断言：宿主零帧。
- R-0325｜输入：VISUAL_LINE 层美元符号位；期望：解析为 KC_NO；断言：宿主零帧。
- R-0326｜输入：VISUAL 层数字 3 位；期望：解析为 VIM_3；断言：该位置键码等于 VIM_3。
- R-0327｜输入：操作符层数字 3 位；期望：解析为 VIM_3；断言：该位置键码等于 VIM_3。
- R-0328｜输入：检查模式层 Shift 位；期望：为 LM 而非 KC_TRNS；断言：该位置是 LM 键码。
- R-0329｜输入：检查模式层 Ctrl 位；期望：为 LM 而非 KC_TRNS；断言：该位置是 LM 键码。
- R-0330｜输入：NORMAL 层按住 Alt 再按 c；期望：发出 BASE 的 c；断言：帧 mods 含 LALT、keys 为 C 且层位仍为 NORMAL。
- R-0331｜输入：NORMAL 层按住 GUI 再按 c；期望：发出 BASE 的 c；断言：帧 mods 含 LGUI、keys 为 C 且层位仍为 NORMAL。
- R-0332｜输入：检查 NORMAL_CTRL 层所有格；期望：没有 KC_TRNS；断言：遍历该层无 KC_TRNS。
- R-0333｜输入：检查 CAPS_HOLD 层字母与数字格；期望：没有留空；断言：遍历这些格全部为非 KC_NO 的 BASE 值。
## 第 4 组 NORMAL 层

- R-0334｜输入：NORMAL 层按 h；期望：宿主左移一格；断言：帧为 KC_LEFT 一按一松且无字母 h。
- R-0335｜输入：NORMAL 层按 j；期望：宿主下移一行；断言：帧为 KC_DOWN 一按一松。
- R-0336｜输入：NORMAL 层按 k；期望：宿主上移一行；断言：帧为 KC_UP 一按一松。
- R-0337｜输入：NORMAL 层按 l；期望：宿主右移一格；断言：帧为 KC_RGHT 一按一松。
- R-0338｜输入：NORMAL 层按 0；期望：光标到行首；断言：帧为 KC_HOME 一按一松。
- R-0339｜输入：NORMAL 层按 i；期望：行内进入插入；断言：先发 Home 再切 BASE 且只切一次。
- R-0340｜输入：NORMAL 层按 a；期望：光标右侧进入插入；断言：先发 End 再切 BASE。
- R-0341｜输入：NORMAL 层按 o；期望：下方开新行并插入；断言：帧序为 Home、Shift+Enter、Up，然后切 BASE。
- R-0342｜输入：NORMAL 层按 p；期望：粘贴；断言：帧为 Ctrl+V 和弦且只一次。
- R-0343｜输入：NORMAL 层按 u；期望：撤销一次；断言：帧为 Ctrl+Z 和弦且只一次。
- R-0344｜输入：NORMAL 层按 s；期望：改一个字符并插入；断言：帧序为 Shift+→、Ctrl+X，然后切 BASE。
- R-0345｜输入：NORMAL 层按 x；期望：删除光标处字符；断言：帧为 Delete 一按一松且无 Ctrl+X。
- R-0346｜输入：NORMAL 层按 w；期望：到下一词首；断言：帧为 Ctrl+→ 一按一松。
- R-0347｜输入：NORMAL 层按 b；期望：到上一词首；断言：帧为 Ctrl+← 一按一松。
- R-0348｜输入：NORMAL 层按 e；期望：到词尾近似位置；断言：帧为 Ctrl+→ 一按一松。
- R-0349｜输入：NORMAL 层按 d；期望：进入删除操作符层；断言：层位为 D_OP 且宿主零帧。
- R-0350｜输入：NORMAL 层按 c；期望：进入修改操作符层；断言：层位为 C_OP 且宿主零帧。
- R-0351｜输入：NORMAL 层按 y；期望：进入复制操作符层；断言：层位为 Y_OP 且宿主零帧。
- R-0352｜输入：NORMAL 层按 g；期望：进入 g 前缀层；断言：层位为 G 且宿主零帧。
- R-0353｜输入：NORMAL 层按 v；期望：进入字符选；断言：先发一次 Shift+→，再切 VISUAL。
- R-0354｜输入：NORMAL 层按 1；期望：记录计数 1；断言：宿主零帧且 count 等于 1。
- R-0355｜输入：NORMAL 层按 2；期望：记录计数 2；断言：宿主零帧且 count 等于 2。
- R-0356｜输入：NORMAL 层按 3；期望：记录计数 3；断言：宿主零帧且 count 等于 3。
- R-0357｜输入：NORMAL 层按 4；期望：记录计数 4；断言：宿主零帧且 count 等于 4。
- R-0358｜输入：NORMAL 层按 5；期望：记录计数 5；断言：宿主零帧且 count 等于 5。
- R-0359｜输入：NORMAL 层按 6；期望：记录计数 6；断言：宿主零帧且 count 等于 6。
- R-0360｜输入：NORMAL 层按 7；期望：记录计数 7；断言：宿主零帧且 count 等于 7。
- R-0361｜输入：NORMAL 层按 8；期望：记录计数 8；断言：宿主零帧且 count 等于 8。
- R-0362｜输入：NORMAL 层按 9；期望：记录计数 9；断言：宿主零帧且 count 等于 9。
- R-0363｜输入：NORMAL 层按 0 且此前 count 为 3；期望：0 是行首命令；断言：宿主收到 Home 且 count 仍为 3。
- R-0364｜输入：NORMAL 层按 q；期望：吞掉；断言：宿主零帧且层位仍为 NORMAL。
- R-0365｜输入：NORMAL 层按 r；期望：吞掉；断言：宿主零帧。
- R-0366｜输入：NORMAL 层按 t；期望：吞掉；断言：宿主零帧。
- R-0367｜输入：NORMAL 层按无 Shift 的 z；期望：吞掉；断言：宿主零帧且不进入 Z_OP。
- R-0368｜输入：NORMAL 层按单引号；期望：吞掉；断言：宿主零帧。
- R-0369｜输入：NORMAL 层按左方括号；期望：吞掉；断言：宿主零帧。
- R-0370｜输入：NORMAL 层按右方括号；期望：吞掉；断言：宿主零帧。
- R-0371｜输入：NORMAL 层按分号；期望：吞掉；断言：宿主零帧。
- R-0372｜输入：NORMAL 层按反斜杠；期望：吞掉；断言：宿主零帧。
- R-0373｜输入：NORMAL 层按 m；期望：吞掉；断言：宿主零帧。
- R-0374｜输入：NORMAL 层按 Backspace；期望：左移；断言：帧为 KC_LEFT 且无 KC_BSPC。
- R-0375｜输入：NORMAL 层按 Space；期望：右移；断言：帧为 KC_RGHT 且无 KC_SPC。
- R-0376｜输入：NORMAL 层按减号；期望：上一行行首；断言：帧序为 Up 后接 Home。
- R-0377｜输入：NORMAL 层按斜杠；期望：调用宿主查找；断言：帧为 Ctrl+F 和弦。
- R-0378｜输入：NORMAL 层按 Enter；期望：原样发送；断言：帧为 KC_ENTER 且无修饰。
- R-0379｜输入：NORMAL 层按 Tab；期望：原样发送；断言：帧为 KC_TAB 且无修饰。
- R-0380｜输入：NORMAL 层按 F1；期望：透传；断言：帧为 KC_F1 一按一松。
- R-0381｜输入：NORMAL 层按 F12；期望：透传；断言：帧为 KC_F12 一按一松。
- R-0382｜输入：NORMAL 层按音量加；期望：透传；断言：帧为 KC_VOLU。
- R-0383｜输入：NORMAL 层按亮度减；期望：透传；断言：帧为 KC_BRID。
- R-0384｜输入：NORMAL 层按媒体播放；期望：透传；断言：帧为 KC_MPLY。
- R-0385｜输入：NORMAL 层按 Esc；期望：发真 Esc 回插入；断言：帧含一个 Esc 且层位为 BASE。
- R-0386｜输入：NORMAL 层按左 Shift；期望：进入修饰层；断言：layer_state 含 NORMAL_SHIFT 且宿主 mods 含 LSFT。
- R-0387｜输入：NORMAL 层按左 Ctrl；期望：进入修饰层；断言：layer_state 含 NORMAL_CTRL 且宿主 mods 含 LCTL。
- R-0388｜输入：NORMAL 层按左 Alt；期望：走运行时透传；断言：层位仍是 NORMAL 且宿主 mods 含 LALT。
- R-0389｜输入：NORMAL 层按左 GUI；期望：走运行时透传；断言：层位仍是 NORMAL 且宿主 mods 含 LGUI。
- R-0390｜输入：NORMAL 按住 Alt 再按 h；期望：仍是左移；断言：帧 mods 含 LALT 且 keys 为 LEFT。
- R-0391｜输入：NORMAL 按住 GUI 再按 j；期望：仍是下移；断言：帧 mods 含 LGUI 且 keys 为 DOWN。
- R-0392｜输入：NORMAL 按住 Alt 再按 k；期望：仍是上移；断言：帧 mods 含 LALT 且 keys 为 UP。
- R-0393｜输入：NORMAL 按住 GUI 再按 l；期望：仍是右移；断言：帧 mods 含 LGUI 且 keys 为 RGHT。
- R-0394｜输入：NORMAL 按住 Alt 再按 d；期望：发 BASE 的 d；断言：帧 mods 含 LALT、keys 为 D，且层位仍 NORMAL。
- R-0395｜输入：NORMAL 按住 GUI 再按 v；期望：发 BASE 的 v；断言：帧 keys 为 V 且层位仍 NORMAL。
- R-0396｜输入：NORMAL 按住 Alt 再按 3；期望：发 Alt+3；断言：帧 mods 含 LALT、keys 为 3 且 count 不变。
- R-0397｜输入：NORMAL 按住 Alt 再按 g；期望：发 Alt+g；断言：帧 keys 为 G 且不进入 G 层。
- R-0398｜输入：NORMAL 按住 Alt 再按 x；期望：发 Alt+x；断言：帧 keys 为 X 且不产生 Delete。
- R-0399｜输入：NORMAL 按住 Alt 再按 q；期望：发 Alt+q；断言：帧 keys 为 Q 且不被吞。
- R-0400｜输入：NORMAL 按住 Alt 再按 Enter；期望：发 Alt+Enter；断言：帧 mods 含 LALT、keys 为 ENTER。
- R-0401｜输入：NORMAL 按住 Alt 再按 F5；期望：发 Alt+F5；断言：帧 mods 含 LALT、keys 为 F5。
- R-0402｜输入：NORMAL 按住 Alt 后松开再按 d；期望：恢复 vim 语义；断言：层位切到 D_OP。
- R-0403｜输入：NORMAL 按住 GUI 再按 w；期望：发 GUI+w；断言：帧为 LGUI+W 而不是 Ctrl+→。
- R-0404｜输入：NORMAL 按住 Shift 与 Alt 再按 d；期望：发 BASE 的大写 D；断言：帧 mods 同时含 LSFT 与 LALT、keys 为 D。
- R-0405｜输入：NORMAL 按住 Ctrl 与 Alt 再按 c；期望：发 Ctrl+Alt+C；断言：帧 mods 同时含 LCTL 与 LALT、keys 为 C。
- R-0406｜输入：NORMAL 按 3 再按 d 再按 d；期望：删除 3 行；断言：Count 保留到 D_OP 且 Shift+Down 出现 2 次。
- R-0407｜输入：NORMAL 按 d 再按 w；期望：删除到下一词首；断言：帧为 Ctrl+Shift+→ 后接 Ctrl+X。
- R-0408｜输入：NORMAL 按 d 再按 0；期望：删除到行首；断言：帧为 Shift+Home 后接 Ctrl+X。
- R-0409｜输入：NORMAL 按 d 再按 Shift+4；期望：删除到行尾；断言：帧为 Shift+End 后接 Ctrl+X。
- R-0410｜输入：NORMAL 按 d 再按 Shift+g；期望：删除到文档末；断言：帧为 Ctrl+Shift+End 后接 Ctrl+X。
- R-0411｜输入：NORMAL 按 d 再按 g 再按 g；期望：删除到文档首；断言：帧为 Ctrl+Shift+Home 后接 Ctrl+X。
- R-0412｜输入：NORMAL 按 c 再按 c；期望：修改整行；断言：帧含 Ctrl+X 且随后切 BASE。
- R-0413｜输入：NORMAL 按 y 再按 y；期望：复制整行；断言：帧为行级复制序列且末尾含 Esc。
- R-0414｜输入：NORMAL 按 Shift+z 再按 Shift+z；期望：保存；断言：帧为 Ctrl+S 一按一松。
- R-0415｜输入：NORMAL 按 Shift+z 再按 a；期望：回 NORMAL 并执行 a；断言：层位先回 NORMAL，随后发 End 并切 BASE。
- R-0416｜输入：NORMAL 按 g 再按 j；期望：回 NORMAL 并执行 j；断言：宿主收到 DOWN。
- R-0417｜输入：NORMAL 按 g 再按 v；期望：回 NORMAL 并进入字符选；断言：先回 NORMAL，再发 Shift+→ 并切 VISUAL。
- R-0418｜输入：NORMAL 按 d 再按 q；期望：回 NORMAL 且 q 仍吞；断言：层位 NORMAL 且宿主零帧。
- R-0419｜输入：NORMAL 按 d 再按 F5；期望：回 NORMAL 且 F5 透传；断言：帧为 F5 一按一松。
- R-0420｜输入：NORMAL 按 d 再按 Esc；期望：回 NORMAL 并发出该 Esc；断言：宿主 Esc 按下帧数为 1 且层位 NORMAL。
- R-0421｜输入：NORMAL 按 g 再按 Esc；期望：回 NORMAL 后按空闲规则处理；断言：宿主收到 Esc 且层位切 BASE。
- R-0422｜输入：NORMAL 按 v 后立即按 Esc；期望：退出选区；断言：宿主收到一个 Esc 且层位 NORMAL。
- R-0423｜输入：NORMAL 按 3 再按 j；期望：下移 3 行；断言：DOWN 按下帧数为 3。
- R-0424｜输入：NORMAL 按 3 再按 x；期望：删 3 个字符；断言：Delete 按下帧数为 3。
- R-0425｜输入：NORMAL 按 3 再按 u；期望：撤销 3 次；断言：Ctrl+Z 和弦帧数为 3。
- R-0426｜输入：NORMAL 按数字 3 后完成一条命令；期望：命令结束时 count 清零；断言：命令结束后 count 等于 0。
- R-0427｜输入：NORMAL 按数字 3 后按 d；期望：count 跨层保留；断言：进入 D_OP 后 count 等于 3。
- R-0428｜输入：NORMAL 记录 count 后按 Esc；期望：count 清零；断言：Esc 处理后 count 为 0。
- R-0429｜输入：NORMAL 记录 count 后切到 VISUAL；期望：count 清零；断言：切层后 count 为 0。
- R-0430｜输入：NORMAL 记录 count 后关闭 vim；期望：count 清零；断言：关闭后 count 为 0。
- R-0431｜输入：NORMAL 先按 q 再按 h；期望：后续键不受影响；断言：h 的帧为单个 LEFT tap。
- R-0432｜输入：NORMAL 按住 Shift 再按 h；期望：该格在 SHIFT 层为 KC_NO；断言：宿主零帧。
- R-0433｜输入：NORMAL 连按两次 h；期望：两次独立左移；断言：LEFT 按下帧数为 2。
- R-0434｜输入：NORMAL 按住 h 不放；期望：只发一次按下；断言：LEFT 按下帧数为 1。
- R-0435｜输入：NORMAL 按 d 后等待 10s；期望：不超时回退；断言：层位仍为 D_OP。
- R-0436｜输入：NORMAL 按 g 后等待 10s；期望：不超时回退；断言：层位仍为 G。
- R-0437｜输入：NORMAL 按 1 再按 j；期望：下移 1 行；断言：DOWN 按下帧数为 1。
- R-0438｜输入：NORMAL 按 9 再按 j；期望：下移 9 行；断言：DOWN 按下帧数为 9。
- R-0439｜输入：NORMAL 按 i 后直接 Esc；期望：空插入不补方向键；断言：Left 按下帧数为 0。
- R-0440｜输入：NORMAL 按 a 后直接 Esc；期望：空插入补一个方向键；断言：Left 按下帧数为 1。
- R-0441｜输入：NORMAL 按 Shift+a 后直接 Esc；期望：空插入补一个方向键；断言：Left 按下帧数为 1。
- R-0442｜输入：NORMAL 按 o 后直接 Esc；期望：空插入不补方向键；断言：Left 按下帧数为 0。
- R-0443｜输入：NORMAL 按 3 再按 i 输入 abc 再 Esc；期望：abc 重复 3 次；断言：字母帧总数为 3 且入口只发一次。
- R-0444｜输入：NORMAL 按 3 再按 o 输入 x 再 Esc；期望：开 3 行；断言：Shift+Enter 帧数为 3。
- R-0445｜输入：NORMAL 按 3 再按 i 输入超过 64 个键；期望：只插入一遍；断言：字母帧组数为 1 且仍补一个 Left。
- R-0446｜输入：NORMAL 按 9 再按 d 再按 d 但在动作上限处截断；期望：不产生错乱键；断言：动作数不超过 256 且 Ctrl+X 帧数为 1。
- R-0447｜输入：NORMAL 按 d 后按 w 再按 Esc；期望：删除已执行，Esc 发给宿主；断言：Ctrl+X 帧数为 1 且 Esc 帧数为 1。
- R-0448｜输入：NORMAL 按 g 后再按 w 再按 Esc；期望：回 NORMAL 执行 w，Esc 发宿主；断言：Ctrl+→ 帧存在且 Esc 帧数为 1。
- R-0449｜输入：NORMAL 按 v 再按 Shift+v；期望：切换到行选；断言：层位为 VISUAL_LINE。
- R-0450｜输入：NORMAL 按 d 后再按数字 3；期望：层位不变；断言：层位仍为 D_OP 且 count 等于 3。
- R-0451｜输入：NORMAL 层按 r 后按 h；期望：r 被吞掉且 h 正常左移；断言：宿主只有一个 LEFT tap 且没有字母 r 的帧。
- R-0452｜输入：NORMAL 层按 3 后按 q；期望：q 仍被吞掉；断言：宿主零帧且 count 仍为 3。
- R-0453｜输入：NORMAL 层按 g 后按数字 3；期望：数字按新命令重新识别；断言：层位回到 NORMAL 且 count 为 3。
## 第 5 组 SHIFT 层（大写与符号）

- R-0454｜输入：NORMAL 下按下左 Shift；期望：进入 NORMAL_SHIFT；断言：layer_state 含 NORMAL_SHIFT 位。
- R-0455｜输入：NORMAL 下按下右 Shift；期望：不进入 NORMAL_SHIFT；断言：layer_state 不含 NORMAL_SHIFT 位。
- R-0456｜输入：按下左 Shift；期望：宿主看到真实 Shift；断言：帧 mods 含 LSFT 且 keys 为空。
- R-0457｜输入：松开左 Shift；期望：退出 NORMAL_SHIFT；断言：解析回到 NORMAL。
- R-0458｜输入：NORMAL_SHIFT 层中 Shift 所在格；期望：为 KC_TRNS；断言：释放时能回退且不卡层。
- R-0459｜输入：NORMAL_SHIFT 中按 h；期望：吞掉；断言：宿主零帧。
- R-0460｜输入：NORMAL_SHIFT 中按 k；期望：吞掉；断言：宿主零帧。
- R-0461｜输入：NORMAL_SHIFT 中按 l；期望：吞掉；断言：宿主零帧。
- R-0462｜输入：D_OP 中按 Shift；期望：不切到 NORMAL_SHIFT；断言：层位仍为 D_OP。
- R-0463｜输入：C_OP 中按 Shift；期望：不切层；断言：层位仍为 C_OP。
- R-0464｜输入：G 层中按 Shift；期望：不切层；断言：层位仍为 G。
- R-0465｜输入：Z_OP 中按 Shift；期望：不切层；断言：层位仍为 Z_OP。
- R-0466｜输入：INDENT 中按 Shift；期望：不切层；断言：层位仍为 INDENT。
- R-0467｜输入：NORMAL_SHIFT 中按 Esc；期望：吞掉且不参与 Esc 判定；断言：宿主零帧。
- R-0468｜输入：NORMAL_SHIFT 中按 v；期望：进入行选；断言：层位为 VISUAL_LINE。
- R-0469｜输入：NORMAL_SHIFT 按 v 的预选；期望：选中整行；断言：帧序为 Home 后接 Shift+End。
- R-0470｜输入：NORMAL_SHIFT 中按 z；期望：进入保存前缀层；断言：层位为 Z_OP。
- R-0471｜输入：NORMAL_SHIFT 中按句点；期望：进入正向缩进；断言：层位为 INDENT 且方向为正。
- R-0472｜输入：NORMAL_SHIFT 中按逗号；期望：进入反向缩进；断言：层位为 INDENT 且方向为负。
- R-0473｜输入：NORMAL_SHIFT 中按 x；期望：删前一字符；断言：帧为 Backspace 一按一松。
- R-0474｜输入：NORMAL_SHIFT 中按 x；期望：不产生前进删除；断言：帧中没有 KC_DEL。
- R-0475｜输入：NORMAL_SHIFT 中按 d；期望：删除到行尾；断言：帧序为 Shift+End 后接 Ctrl+X。
- R-0476｜输入：NORMAL_SHIFT 中按 d 的按键帧；期望：Ctrl+X 不受物理 Shift 影响；断言：该帧 mods 为 0。
- R-0477｜输入：NORMAL_SHIFT 中按 c；期望：修改到行尾；断言：帧序为 Shift+End、Ctrl+X，然后切 BASE。
- R-0478｜输入：NORMAL_SHIFT 中按 y；期望：行级复制；断言：帧序为 Home、Home、Shift+Down、Ctrl+C、Esc、Up。
- R-0479｜输入：NORMAL_SHIFT 中按 y 的寄存器类型；期望：行级；断言：Y 的序列与 yy 逐帧相同。
- R-0480｜输入：NORMAL_SHIFT 中按 s；期望：修改整行；断言：帧序含 Ctrl+X、Shift+Enter 并切 BASE。
- R-0481｜输入：NORMAL_SHIFT 中按 s 留空行；期望：补一个 Shift+Enter 与 Left；断言：Shift+Enter 帧数为 1。
- R-0482｜输入：NORMAL_SHIFT 中按 w；期望：到下一词首；断言：帧为 Ctrl+→ 一按一松。
- R-0483｜输入：NORMAL_SHIFT 中按 b；期望：到上一词首；断言：帧为 Ctrl+← 一按一松。
- R-0484｜输入：NORMAL_SHIFT 中按 e；期望：到词尾近似；断言：帧为 Ctrl+→ 一按一松。
- R-0485｜输入：NORMAL_SHIFT 中按 j；期望：合并下一行；断言：帧序为 End、Space、Delete、Left。
- R-0486｜输入：NORMAL_SHIFT 中按 j 的光标落点；期望：停在合并后的空格；断言：最后一个动作是 Left。
- R-0487｜输入：NORMAL_SHIFT 中按 g；期望：到文档末；断言：帧为 Ctrl+End 一按一松。
- R-0488｜输入：NORMAL_SHIFT 中按 p；期望：粘贴到光标前；断言：帧为 Ctrl+V 且只一次。
- R-0489｜输入：NORMAL_SHIFT 中按 i；期望：行首插入；断言：帧为 Home 后切 BASE。
- R-0490｜输入：NORMAL_SHIFT 中按 a；期望：行尾插入；断言：帧为 End 后切 BASE。
- R-0491｜输入：NORMAL_SHIFT 中按 o；期望：上方开行插入；断言：帧序为 Home、Shift+Enter、Up，然后切 BASE。
- R-0492｜输入：NORMAL_SHIFT 中按数字 4；期望：行尾；断言：帧为 End 且无 Shift。
- R-0493｜输入：NORMAL_SHIFT 中按数字 6；期望：首个非空白；断言：帧为 Home 且无 Shift。
- R-0494｜输入：NORMAL_SHIFT 中按等号；期望：下一行行首；断言：帧序为 Down 后接 Home。
- R-0495｜输入：NORMAL_SHIFT 中按数字 1；期望：吞掉；断言：宿主零帧且无感叹号。
- R-0496｜输入：NORMAL_SHIFT 中按数字 2；期望：吞掉；断言：宿主零帧且无 at 符号。
- R-0497｜输入：NORMAL_SHIFT 中按数字 3；期望：吞掉；断言：宿主零帧且无井号。
- R-0498｜输入：NORMAL_SHIFT 中按数字 5；期望：吞掉；断言：宿主零帧且无百分号。
- R-0499｜输入：NORMAL_SHIFT 中按数字 7；期望：吞掉；断言：宿主零帧且无与号。
- R-0500｜输入：NORMAL_SHIFT 中按数字 8；期望：吞掉；断言：宿主零帧且无星号。
- R-0501｜输入：NORMAL_SHIFT 中按数字 9；期望：吞掉；断言：宿主零帧且无左括号。
- R-0502｜输入：NORMAL_SHIFT 中按数字 0；期望：吞掉；断言：宿主零帧且无右括号。
- R-0503｜输入：NORMAL_SHIFT 中按减号；期望：吞掉；断言：宿主零帧且无下划线。
- R-0504｜输入：NORMAL_SHIFT 中按分号；期望：吞掉；断言：宿主零帧且无冒号。
- R-0505｜输入：NORMAL_SHIFT 中按单引号；期望：吞掉；断言：宿主零帧且无双引号。
- R-0506｜输入：NORMAL_SHIFT 中按斜杠；期望：吞掉；断言：宿主零帧且无问号。
- R-0507｜输入：NORMAL_SHIFT 中按反斜杠；期望：吞掉；断言：宿主零帧且无竖线。
- R-0508｜输入：NORMAL_SHIFT 中按反引号；期望：吞掉；断言：宿主零帧且无波浪号。
- R-0509｜输入：NORMAL_SHIFT 中按左方括号；期望：吞掉；断言：宿主零帧且无左花括号。
- R-0510｜输入：NORMAL_SHIFT 中按右方括号；期望：吞掉；断言：宿主零帧且无右花括号。
- R-0511｜输入：NORMAL_SHIFT 中按 q；期望：吞掉；断言：宿主零帧。
- R-0512｜输入：NORMAL_SHIFT 中按 r；期望：吞掉；断言：宿主零帧。
- R-0513｜输入：NORMAL_SHIFT 中按 t；期望：吞掉；断言：宿主零帧。
- R-0514｜输入：NORMAL_SHIFT 中按 f；期望：吞掉；断言：宿主零帧。
- R-0515｜输入：NORMAL_SHIFT 中按 n；期望：吞掉；断言：宿主零帧。
- R-0516｜输入：NORMAL_SHIFT 中按 m；期望：吞掉；断言：宿主零帧。
- R-0517｜输入：NORMAL_SHIFT 中按 u；期望：吞掉；断言：宿主零帧。
- R-0518｜输入：NORMAL_SHIFT 中按 Backspace；期望：吞掉；断言：宿主零帧。
- R-0519｜输入：NORMAL_SHIFT 中按 Space；期望：吞掉；断言：宿主零帧。
- R-0520｜输入：NORMAL_SHIFT 中按 Enter；期望：吞掉；断言：宿主零帧。
- R-0521｜输入：NORMAL_SHIFT 中按 Tab；期望：吞掉；断言：宿主零帧。
- R-0522｜输入：NORMAL_SHIFT 中按左方向键；期望：吞掉；断言：宿主零帧。
- R-0523｜输入：NORMAL_SHIFT 中按右方向键；期望：吞掉；断言：宿主零帧。
- R-0524｜输入：NORMAL_SHIFT 中按上方向键；期望：吞掉；断言：宿主零帧。
- R-0525｜输入：NORMAL_SHIFT 中按下方向键；期望：吞掉；断言：宿主零帧。
- R-0526｜输入：NORMAL_SHIFT 中按 Home；期望：吞掉；断言：宿主零帧。
- R-0527｜输入：NORMAL_SHIFT 中按 End；期望：吞掉；断言：宿主零帧。
- R-0528｜输入：NORMAL_SHIFT 中按 PageUp；期望：吞掉；断言：宿主零帧。
- R-0529｜输入：VISUAL 中按 Shift；期望：进入 VISUAL_SHIFT；断言：layer_state 含 VISUAL_SHIFT 位。
- R-0530｜输入：VISUAL_LINE 中按 Shift；期望：进入同一个 VISUAL_SHIFT；断言：两种情况层位掩码相同。
- R-0531｜输入：VISUAL_SHIFT 中按 d；期望：删到行尾或删整行；断言：帧以 Shift+End 或 Ctrl+Shift+End 起始并含 Ctrl+X。
- R-0532｜输入：VISUAL_SHIFT 中按 c；期望：改到行尾并插入；断言：帧含 Ctrl+X 且层位变 BASE。
- R-0533｜输入：VISUAL_SHIFT 中按 y；期望：复制行；断言：帧为 Ctrl+C 后接 Esc。
- R-0534｜输入：VISUAL_SHIFT 中按 g；期望：扩选到文档末；断言：帧为 Ctrl+Shift+End 一按一松。
- R-0535｜输入：VISUAL_SHIFT 中按数字 4；期望：扩选到行尾；断言：帧为 Shift+End。
- R-0536｜输入：VISUAL_SHIFT 中按数字 6；期望：扩选到行首；断言：帧为 Shift+Home。
- R-0537｜输入：VISUAL_SHIFT 中按数字 5；期望：吞掉；断言：宿主零帧。
- R-0538｜输入：VISUAL_SHIFT 中按数字 1；期望：吞掉；断言：宿主零帧且 count 不变。
- R-0539｜输入：VISUAL_SHIFT 中按 h；期望：吞掉；断言：宿主零帧且层位不变。
- R-0540｜输入：VISUAL_SHIFT 中来源为字符选时按 v；期望：切到行选；断言：层位为 VISUAL_LINE。
- R-0541｜输入：VISUAL_SHIFT 中来源为行选时按 v；期望：切到字符选；断言：层位为 VISUAL。
- R-0542｜输入：VISUAL_SHIFT 中松开 Shift 且来源为字符选；期望：回 VISUAL；断言：层位为 VISUAL。
- R-0543｜输入：VISUAL_SHIFT 中松开 Shift 且来源为行选；期望：回 VISUAL_LINE；断言：层位为 VISUAL_LINE。
- R-0544｜输入：VISUAL_SHIFT 中按数字 9；期望：不改 count；断言：count 保持进入前的值。
- R-0545｜输入：VISUAL_SHIFT 中按 d；期望：动作后回 NORMAL；断言：层位为 NORMAL。
- R-0546｜输入：VISUAL_SHIFT 中按 c；期望：动作后进插入；断言：层位为 BASE。
- R-0547｜输入：VISUAL_SHIFT 中按 y；期望：动作后回 NORMAL；断言：层位为 NORMAL。
- R-0548｜输入：比较大写与小写命令键码；期望：编译期已区分；断言：VIM_D_UPPER 不等于 VIM_D。
- R-0549｜输入：检查大写命令实现；期望：不靠运行时读修饰判大小写；断言：执行表按不同键码分支且 get_mods 不参与该判断。
- R-0550｜输入：NORMAL_SHIFT 中按句点后按大于号；期望：执行缩进；断言：帧为 Tab 且层位为 INDENT。
- R-0551｜输入：NORMAL_SHIFT 中按逗号后按小于号；期望：执行反缩进；断言：帧为 Shift+Tab 且层位为 INDENT。
- R-0552｜输入：VISUAL_SHIFT 中按 Shift+4 后松开 Shift；期望：扩选到行尾并回字符选；断言：层位为 VISUAL 且帧为 Shift+End。
- R-0553｜输入：NORMAL_SHIFT 中按 e 后按 Esc；期望：e 已执行且 Esc 被吞；断言：Ctrl+→ 帧存在且 Esc 帧数为 0。
## 第 6 组 CTRL / Caps

- R-0554｜输入：NORMAL 按下左 Ctrl 后松开；期望：宿主看到 Ctrl 按下再释放；断言：两帧的 mods 分别为含 LCTL 与不含 LCTL。
- R-0555｜输入：按左 Ctrl；期望：宿主看到 Ctrl 按下；断言：帧 mods 含 LCTL。
- R-0556｜输入：松开左 Ctrl；期望：退出 NORMAL_CTRL；断言：解析回到 NORMAL。
- R-0557｜输入：NORMAL_CTRL 中按 f；期望：下翻页；断言：产生 VIM_CTRL_F 并发出 PageDown。
- R-0558｜输入：NORMAL_CTRL 中按 f；期望：发键前清掉物理 Ctrl；断言：PageDown 帧 mods 为 0。
- R-0559｜输入：NORMAL_CTRL 中按 f 后仍按住 Ctrl；期望：恢复修饰；断言：PageDown 之后的帧 mods 重新含 LCTL。
- R-0560｜输入：NORMAL_CTRL 中按 b；期望：上翻页；断言：产生 VIM_CTRL_B 并发出 PageUp。
- R-0561｜输入：NORMAL_CTRL 中按 b；期望：PageUp 不带 Ctrl；断言：该帧 mods 为 0。
- R-0562｜输入：NORMAL_CTRL 中按 c；期望：宿主收到 Ctrl+C；断言：帧 mods 含 LCTL 且 keys 为 C。
- R-0563｜输入：NORMAL_CTRL 中按 v；期望：宿主收到 Ctrl+V；断言：帧 mods 含 LCTL 且 keys 为 V。
- R-0564｜输入：NORMAL_CTRL 中按 x；期望：宿主收到 Ctrl+X；断言：帧 mods 含 LCTL 且 keys 为 X。
- R-0565｜输入：NORMAL_CTRL 中按 z；期望：宿主收到 Ctrl+Z；断言：帧 mods 含 LCTL 且 keys 为 Z。
- R-0566｜输入：NORMAL_CTRL 中按 s；期望：宿主收到 Ctrl+S；断言：帧 mods 含 LCTL 且 keys 为 S。
- R-0567｜输入：NORMAL_CTRL 中按 a；期望：宿主收到 Ctrl+A；断言：帧 mods 含 LCTL 且 keys 为 A。
- R-0568｜输入：NORMAL_CTRL 中按 d；期望：宿主收到 Ctrl+D；断言：帧 mods 含 LCTL 且 keys 为 D。
- R-0569｜输入：NORMAL_CTRL 中按 e；期望：宿主收到 Ctrl+E；断言：帧 mods 含 LCTL 且 keys 为 E。
- R-0570｜输入：NORMAL_CTRL 中按 g；期望：宿主收到 Ctrl+G；断言：帧 mods 含 LCTL 且 keys 为 G。
- R-0571｜输入：NORMAL_CTRL 中按 h；期望：宿主收到 Ctrl+H；断言：帧 keys 为 H 而不是 LEFT。
- R-0572｜输入：NORMAL_CTRL 中按 j；期望：宿主收到 Ctrl+J；断言：帧 keys 为 J 而不是 DOWN。
- R-0573｜输入：NORMAL_CTRL 中按 k；期望：宿主收到 Ctrl+K；断言：帧 keys 为 K 而不是 UP。
- R-0574｜输入：NORMAL_CTRL 中按 l；期望：宿主收到 Ctrl+L；断言：帧 keys 为 L 而不是 RGHT。
- R-0575｜输入：NORMAL_CTRL 中按 n；期望：宿主收到 Ctrl+N；断言：帧 mods 含 LCTL 且 keys 为 N。
- R-0576｜输入：NORMAL_CTRL 中按 o；期望：宿主收到 Ctrl+O；断言：帧 mods 含 LCTL 且 keys 为 O。
- R-0577｜输入：NORMAL_CTRL 中按 p；期望：宿主收到 Ctrl+P；断言：帧 mods 含 LCTL 且 keys 为 P。
- R-0578｜输入：NORMAL_CTRL 中按 q；期望：宿主收到 Ctrl+Q；断言：帧 mods 含 LCTL 且 keys 为 Q。
- R-0579｜输入：NORMAL_CTRL 中按 r；期望：宿主收到 Ctrl+R；断言：帧 mods 含 LCTL 且 keys 为 R。
- R-0580｜输入：NORMAL_CTRL 中按 t；期望：宿主收到 Ctrl+T；断言：帧 mods 含 LCTL 且 keys 为 T。
- R-0581｜输入：NORMAL_CTRL 中按 u；期望：宿主收到 Ctrl+U；断言：帧 mods 含 LCTL 且 keys 为 U。
- R-0582｜输入：NORMAL_CTRL 中按 w；期望：宿主收到 Ctrl+W；断言：帧 mods 含 LCTL 且 keys 为 W。
- R-0583｜输入：NORMAL_CTRL 中按 y；期望：宿主收到 Ctrl+Y；断言：帧 mods 含 LCTL 且 keys 为 Y。
- R-0584｜输入：NORMAL_CTRL 中按数字 1；期望：宿主收到 Ctrl+1；断言：帧 mods 含 LCTL 且 keys 为 1。
- R-0585｜输入：NORMAL_CTRL 中按 Space；期望：宿主收到 Ctrl+Space；断言：帧 mods 含 LCTL 且 keys 为 SPC。
- R-0586｜输入：NORMAL_CTRL 中按 Enter；期望：宿主收到 Ctrl+Enter；断言：帧 mods 含 LCTL 且 keys 为 ENTER。
- R-0587｜输入：NORMAL_CTRL 中按 Tab；期望：宿主收到 Ctrl+Tab；断言：帧 mods 含 LCTL 且 keys 为 TAB。
- R-0588｜输入：NORMAL_CTRL 中按 Backspace；期望：宿主收到 Ctrl+Backspace；断言：帧 mods 含 LCTL 且 keys 为 BSPC。
- R-0589｜输入：检查 NORMAL_CTRL 层所有格；期望：不出现 KC_TRNS；断言：遍历该层无 KC_TRNS。
- R-0590｜输入：NORMAL_CTRL 中按 d；期望：不进入 D_OP；断言：层位仍为 NORMAL_CTRL。
- R-0591｜输入：NORMAL_CTRL 中按 v；期望：不进入 VISUAL；断言：层位仍为 NORMAL_CTRL。
- R-0592｜输入：NORMAL_CTRL 中按左方括号；期望：透传；断言：帧 mods 含 LCTL 且 keys 为左方括号。
- R-0593｜输入：NORMAL_CTRL 中按右方括号；期望：透传；断言：帧 mods 含 LCTL 且 keys 为右方括号。
- R-0594｜输入：NORMAL_CTRL 中按斜杠；期望：透传；断言：帧 mods 含 LCTL 且 keys 为斜杠。
- R-0595｜输入：按住 Ctrl 再按 Shift 再按 c；期望：组合透传；断言：帧 mods 同时含 LCTL 与 LSFT 且 keys 为 C。
- R-0596｜输入：按住 Ctrl 与 Alt 再按 c；期望：组合透传；断言：帧 mods 同时含 LCTL 与 LALT 且 keys 为 C。
- R-0597｜输入：NORMAL_CTRL 中松开 Ctrl；期望：回 NORMAL；断言：层位为 NORMAL。
- R-0598｜输入：按住 Caps；期望：发送左 Ctrl；断言：帧 mods 含 LCTL 且 keys 为空。
- R-0599｜输入：松开 Caps；期望：释放 Ctrl；断言：宿主 mods 不再含 LCTL。
- R-0600｜输入：Caps 与 C 同按；期望：宿主收到 Ctrl+C；断言：帧 mods 含 LCTL 且 keys 为 C。
- R-0601｜输入：Caps 与 V 同按；期望：宿主收到 Ctrl+V；断言：帧 mods 含 LCTL 且 keys 为 V。
- R-0602｜输入：Caps 与 A 同按；期望：宿主收到 Ctrl+A；断言：帧 mods 含 LCTL 且 keys 为 A。
- R-0603｜输入：Caps 与 Z 同按；期望：宿主收到 Ctrl+Z；断言：帧 mods 含 LCTL 且 keys 为 Z。
- R-0604｜输入：Caps 与 X 同按；期望：宿主收到 Ctrl+X；断言：帧 mods 含 LCTL 且 keys 为 X。
- R-0605｜输入：Caps 与 S 同按；期望：宿主收到 Ctrl+S；断言：帧 mods 含 LCTL 且 keys 为 S。
- R-0606｜输入：Caps 与 F 同按；期望：宿主收到 Ctrl+F；断言：帧 mods 含 LCTL 且 keys 为 F。
- R-0607｜输入：Caps 与 H 同按；期望：宿主收到 Ctrl+H；断言：帧 keys 为 H 而不是 LEFT。
- R-0608｜输入：Caps 与数字 1 同按；期望：宿主收到 Ctrl+1；断言：帧 mods 含 LCTL 且 keys 为 1。
- R-0609｜输入：Caps 与 Space 同按；期望：宿主收到 Ctrl+Space；断言：帧 mods 含 LCTL 且 keys 为 SPC。
- R-0610｜输入：Caps 与 Enter 同按；期望：宿主收到 Ctrl+Enter；断言：帧 mods 含 LCTL 且 keys 为 ENTER。
- R-0611｜输入：Caps 与 Tab 同按；期望：宿主收到 Ctrl+Tab；断言：帧 mods 含 LCTL 且 keys 为 TAB。
- R-0612｜输入：Caps 与 Backspace 同按；期望：宿主收到 Ctrl+Backspace；断言：帧 mods 含 LCTL 且 keys 为 BSPC。
- R-0613｜输入：Caps 键自身按下与松开；期望：都放行；断言：CAPS_HOLD 层能正常开启与退出。
- R-0614｜输入：长按 Caps 500ms；期望：不重复切换；断言：LCTL 按下帧只出现一次。
- R-0615｜输入：单独按 Caps；期望：不产生 CapsLock；断言：帧中没有 KC_CAPS。
- R-0616｜输入：同时按住 Caps 与左 Ctrl 再按 c；期望：Ctrl 位不重复；断言：该帧 mods 中 LCTL 只置位一次且 keys 为 C。
- R-0617｜输入：检查 CAPS_HOLD 层字母格；期望：写 BASE 值；断言：解析结果为对应字母而非 KC_NO。
- R-0618｜输入：检查 CAPS_HOLD 层数字格；期望：写 BASE 值；断言：解析结果为对应数字。
- R-0619｜输入：检查 CAPS_HOLD 层符号格；期望：写 BASE 值；断言：解析结果为 BASE 同位置符号。
- R-0620｜输入：按住 Caps 再按 Alt 再按 c；期望：组合为 Ctrl+Alt+C；断言：帧 mods 同时含 LCTL 与 LALT、keys 为 C。
- R-0621｜输入：按住 Caps 再按 GUI 再按 c；期望：组合为 Ctrl+GUI+C；断言：帧 mods 同时含 LCTL 与 LGUI、keys 为 C。
- R-0622｜输入：Caps 按住期间按数字 3；期望：只发 Ctrl+3；断言：count 仍为 0。
- R-0623｜输入：Caps 按住期间按 d；期望：发 Ctrl+D；断言：层位仍为 CAPS_HOLD 且不进入 D_OP。
- R-0624｜输入：vim 开启时按 Fn+Caps；期望：关闭 vim；断言：vim 开关状态为关。
- R-0625｜输入：vim 关闭时按 Fn+Caps；期望：开启 vim；断言：vim 开关状态为开。
- R-0626｜输入：开启 vim；期望：从 Insert 开始；断言：层位为 BASE。
- R-0627｜输入：关闭 vim；期望：强制回到 BASE；断言：层位为 BASE 且清掉所有模式位。
- R-0628｜输入：关闭 vim 后读取 count；期望：计数已清零；断言：count 等于 0。
- R-0629｜输入：关闭 vim 后按 Caps；期望：按普通修饰处理；断言：层位不含 CAPS_HOLD 且宿主收到 LCTL。
- R-0630｜输入：关闭 vim 后按数字 1；期望：宿主收到数字 1；断言：帧 keys 为 1 且 count 仍为 0。
- R-0631｜输入：关闭 vim 后按 d；期望：宿主收到字母 d；断言：帧 keys 为 D 且层位仍 BASE。
- R-0632｜输入：关闭 vim 后按 Esc；期望：宿主收到 Esc；断言：帧含 Esc 且层位仍 BASE。
- R-0633｜输入：关闭 vim 后按数字 3 再按 j；期望：不产生计数移动；断言：帧为数字 3 与字母 j，DOWN 帧数为 0。
- R-0634｜输入：开启 vim 后单击 Caps；期望：仍为 Ctrl；断言：帧 mods 含 LCTL。
- R-0635｜输入：Fn+Caps 的 Caps 松开；期望：放行；断言：Fn 层与 vim 开关状态均无卡住。
- R-0636｜输入：vim 开关切换时按住 Fn；期望：Fn 层不受影响；断言：FN 层位保持不变。
- R-0637｜输入：关闭 vim 后按 Shift+a；期望：正常大写；断言：帧 mods 含 LSFT 且 keys 为 A。
- R-0638｜输入：关闭 vim 后按 Ctrl+C；期望：正常复制；断言：帧 mods 含 LCTL 且 keys 为 C。
## 第 7 组 VISUAL / VISUAL_LINE

- R-0639｜输入：NORMAL 按 v；期望：进入字符选；断言：层位为 VISUAL。
- R-0640｜输入：NORMAL 按 v；期望：预选光标下一个字符；断言：帧中出现恰好一次 Shift+→。
- R-0641｜输入：进入 VISUAL 后检查选区记账；期望：起点为 0、终点为 1、方向向右；断言：三个变量分别等于 0、1、右。
- R-0642｜输入：VISUAL 按 h；期望：向左扩选一格；断言：帧为 Shift+← 一按一松。
- R-0643｜输入：VISUAL 按 l；期望：向右扩选一格；断言：帧为 Shift+→ 一按一松。
- R-0644｜输入：VISUAL 按 j；期望：向下扩选一行；断言：帧为 Shift+↓ 一按一松。
- R-0645｜输入：VISUAL 按 k；期望：向上扩选一行；断言：帧为 Shift+↑ 一按一松。
- R-0646｜输入：VISUAL 按 w；期望：扩选到下一词首；断言：帧为 Ctrl+Shift+→。
- R-0647｜输入：VISUAL 按 e；期望：扩选到词尾近似；断言：帧为 Ctrl+Shift+→。
- R-0648｜输入：VISUAL 按 b；期望：扩选到上一词首；断言：帧为 Ctrl+Shift+←。
- R-0649｜输入：VISUAL 按 0；期望：扩选到行首；断言：帧为 Shift+Home。
- R-0650｜输入：VISUAL 按 ^；期望：扩选到首个非空白；断言：帧为 Shift+Home。
- R-0651｜输入：VISUAL 按 $；期望：扩选到行尾；断言：帧为 Shift+End 且不含换行。
- R-0652｜输入：VISUAL 按 Shift+g；期望：扩选到文档末；断言：帧为 Ctrl+Shift+End。
- R-0653｜输入：VISUAL 按 g 再按 g；期望：扩选到文档首；断言：帧为 Ctrl+Shift+Home。
- R-0654｜输入：VISUAL 按 d；期望：删除选区并退出；断言：帧为 Ctrl+X 且层位为 NORMAL。
- R-0655｜输入：VISUAL 按 x；期望：删除选区并退出；断言：帧为 Ctrl+X 且层位为 NORMAL。
- R-0656｜输入：VISUAL 按 y；期望：复制选区并退出；断言：帧为 Ctrl+C 后接 Esc，层位为 NORMAL。
- R-0657｜输入：VISUAL 按 c；期望：剪掉选区并插入；断言：帧为 Ctrl+X 后切 BASE。
- R-0658｜输入：VISUAL 按 s；期望：与 c 等价；断言：帧序与 c 用例逐帧相同。
- R-0659｜输入：VISUAL 按 p；期望：粘贴覆盖选区；断言：帧为 Ctrl+V 后接 Esc，层位为 NORMAL。
- R-0660｜输入：VISUAL 按 Shift+v；期望：切到行选；断言：层位为 VISUAL_LINE。
- R-0661｜输入：VISUAL 按数字 1；期望：记录计数 1 且不切层；断言：层位仍为 VISUAL 且 count 为 1。
- R-0662｜输入：VISUAL 按数字 9；期望：记录计数 9 且不切层；断言：层位仍为 VISUAL 且 count 为 9。
- R-0663｜输入：VISUAL 按 3 再按 l；期望：向右扩选 3 格；断言：Shift+→ 帧数为 3。
- R-0664｜输入：VISUAL 按 3 再按 j；期望：向下扩选 3 行；断言：Shift+↓ 帧数为 3。
- R-0665｜输入：VISUAL 按 3 再按 h；期望：向左扩选 3 格；断言：Shift+← 帧数为 3。
- R-0666｜输入：VISUAL 按 3 再按 k；期望：向上扩选 3 行；断言：Shift+↑ 帧数为 3。
- R-0667｜输入：VISUAL 按 3 再按 Shift+g；期望：计数被丢弃；断言：Ctrl+Shift+End 帧数为 1。
- R-0668｜输入：VISUAL 按 3 再按 g 再按 g；期望：计数被丢弃；断言：Ctrl+Shift+Home 帧数为 1。
- R-0669｜输入：VISUAL 按 i；期望：按非法键吞掉；断言：宿主零帧且层位仍为 VISUAL。
- R-0670｜输入：VISUAL 按 a；期望：吞掉；断言：宿主零帧且层位仍为 VISUAL。
- R-0671｜输入：VISUAL 按 Shift+z；期望：吞掉；断言：宿主零帧且不进入 Z_OP。
- R-0672｜输入：VISUAL 按大于号；期望：吞掉；断言：宿主零帧且不进入 INDENT。
- R-0673｜输入：VISUAL 按小于号；期望：吞掉；断言：宿主零帧且不进入 INDENT。
- R-0674｜输入：VISUAL 按 q；期望：吞掉；断言：宿主零帧。
- R-0675｜输入：VISUAL 按 r；期望：吞掉；断言：宿主零帧。
- R-0676｜输入：VISUAL 按 Esc；期望：退出选区；断言：层位为 NORMAL 且宿主 Esc 按下帧数为 1。
- R-0677｜输入：VISUAL 按 Esc 后继续按 h；期望：按 NORMAL 语义左移；断言：帧为 KC_LEFT。
- R-0678｜输入：VISUAL 中松开 Shift；期望：回到字符选；断言：层位为 VISUAL。
- R-0679｜输入：VISUAL 按 v；期望：按非法键吞掉；断言：宿主零帧且层位仍为 VISUAL。
- R-0680｜输入：VISUAL 动作执行完；期望：count 被清零；断言：动作后 count 为 0。
- R-0681｜输入：VISUAL 记录 count 后按 Esc；期望：未消费的计数被丢弃；断言：Esc 后 count 为 0。
- R-0682｜输入：VISUAL 按数字期间检查 pending；期望：不产生多键 pending；断言：pending 恒为 false。
- R-0683｜输入：VISUAL 按 0 且 count 为 3；期望：0 是扩选命令而不是计数；断言：帧为 Shift+Home 且 count 仍为 3。
- R-0684｜输入：VISUAL 按 h 后检查方向；期望：方向变为向左；断言：方向变量等于左。
- R-0685｜输入：VISUAL 按 3 再按 4；期望：后者覆盖前者；断言：count 等于 4。
- R-0686｜输入：VISUAL 按 Shift+g 扩选后再按 k；期望：只发反向扩选键；断言：帧序列末尾只有一个 Shift+↑ 且没有重锚的 Shift+Home。
- R-0687｜输入：VISUAL 动作上限；期望：最多 256 个按键动作；断言：动作数到 256 后不再新增。
- R-0688｜输入：VISUAL 连续扩选到上限；期望：同向移动不再扩展；断言：Shift+→ 帧数停在使总动作数不超过 256。
- R-0689｜输入：VISUAL 按 y；期望：只发一次复制；断言：Ctrl+C 帧数为 1。
- R-0690｜输入：VISUAL 按 d；期望：只发一次删除；断言：Ctrl+X 帧数为 1。
- R-0691｜输入：VISUAL 按 p；期望：不更新剪贴板；断言：帧中没有 Ctrl+C。
- R-0692｜输入：VISUAL 按 c；期望：只进入一次插入；断言：进入 BASE 的次数为 1。
- R-0693｜输入：VISUAL 按 s；期望：与 c 等价；断言：两条用例的帧序列完全相同。
- R-0694｜输入：VISUAL 按 x；期望：与 d 等价；断言：两条用例的帧序列完全相同。
- R-0695｜输入：VISUAL 按 d 后检查 Esc；期望：不额外补 Esc；断言：Esc 按下帧数为 0。
- R-0696｜输入：VISUAL 按 y 后检查 Esc；期望：补的 Esc 在复制之后；断言：Esc 帧索引大于 Ctrl+C 帧索引。
- R-0697｜输入：VISUAL 按 p 后检查 Esc；期望：补的 Esc 在粘贴之后；断言：Esc 帧索引大于 Ctrl+V 帧索引。
- R-0698｜输入：VISUAL 按 y 后立即按住 Shift；期望：回 NORMAL 后再进入 NORMAL_SHIFT；断言：层位为 NORMAL_SHIFT 且不含 VISUAL 位。
- R-0699｜输入：进入 VISUAL 时宿主已有选区；期望：不额外发编辑键；断言：除 Shift+→ 外没有编辑动作。
- R-0700｜输入：VISUAL 按 Shift+y；期望：行级复制；断言：帧含 Ctrl+C 与 Esc 且层位回 NORMAL。
- R-0701｜输入：VISUAL 按 Shift+d；期望：删除到行尾；断言：帧含 Shift+End 与 Ctrl+X。
- R-0702｜输入：VISUAL 按 Shift+c；期望：修改到行尾；断言：帧含 Ctrl+X 且层位为 BASE。
- R-0703｜输入：VISUAL 按 Shift+4；期望：扩选到行尾；断言：帧为 Shift+End。
- R-0704｜输入：VISUAL 按 Shift+6；期望：扩选到行首；断言：帧为 Shift+Home。
- R-0705｜输入：VISUAL 按 Shift+g 后按 y；期望：复制到文档末；断言：Ctrl+Shift+End 帧索引小于 Ctrl+C 帧索引。
- R-0706｜输入：VISUAL 按 Shift+x；期望：吞掉；断言：宿主零帧且层位仍为 VISUAL。
- R-0707｜输入：VISUAL 按 Shift+5；期望：吞掉；断言：宿主零帧。
- R-0708｜输入：NORMAL_SHIFT 按 v；期望：进入行选；断言：层位为 VISUAL_LINE。
- R-0709｜输入：进入 VISUAL_LINE；期望：选中整行；断言：帧序为 Home 后接 Shift+End，且各出现一次。
- R-0710｜输入：VISUAL_LINE 按 h；期望：行范围不变；断言：宿主零帧。
- R-0711｜输入：VISUAL_LINE 按 l；期望：行范围不变；断言：宿主零帧。
- R-0712｜输入：VISUAL_LINE 按 0；期望：行范围不变；断言：宿主零帧。
- R-0713｜输入：VISUAL_LINE 按 ^；期望：行范围不变；断言：宿主零帧。
- R-0714｜输入：VISUAL_LINE 按 $；期望：行范围不变；断言：宿主零帧。
- R-0715｜输入：VISUAL_LINE 按 j；期望：向下扩一行；断言：帧为 Shift+↓。
- R-0716｜输入：VISUAL_LINE 按 k；期望：向上扩一行；断言：帧为 Shift+↑。
- R-0717｜输入：VISUAL_LINE 按 w；期望：向下扩一行；断言：帧为 Shift+↓。
- R-0718｜输入：VISUAL_LINE 按 e；期望：向下扩一行；断言：帧为 Shift+↓。
- R-0719｜输入：VISUAL_LINE 按 b；期望：向上扩一行；断言：帧为 Shift+↑。
- R-0720｜输入：VISUAL_LINE 按 Shift+g；期望：扩选到文档末；断言：帧为 Ctrl+Shift+End。
- R-0721｜输入：VISUAL_LINE 按 g 再按 g；期望：扩选到文档首；断言：帧为 Ctrl+Shift+Home。
- R-0722｜输入：VISUAL_LINE 按 d；期望：删除整行；断言：帧为 Ctrl+X 且层位为 NORMAL。
- R-0723｜输入：VISUAL_LINE 按 x；期望：删除整行；断言：帧为 Ctrl+X。
- R-0724｜输入：VISUAL_LINE 按 y；期望：复制整行；断言：帧为 Ctrl+C 后接 Esc。
- R-0725｜输入：VISUAL_LINE 按 c；期望：修改整行；断言：帧序含 Ctrl+X、Shift+Enter、Left，且层位为 BASE。
- R-0726｜输入：VISUAL_LINE 按 s；期望：与 c 等价；断言：两条用例帧序列相同。
- R-0727｜输入：VISUAL_LINE 按 p；期望：粘贴覆盖；断言：帧为 Ctrl+V 后接 Esc。
- R-0728｜输入：VISUAL_LINE 按 v；期望：切回字符选；断言：层位为 VISUAL。
- R-0729｜输入：VISUAL_LINE 按数字 3；期望：记录计数；断言：层位仍为 VISUAL_LINE 且 count 为 3。
- R-0730｜输入：VISUAL_LINE 按 3 再按 j；期望：向下扩 3 行；断言：Shift+↓ 帧数为 3。
- R-0731｜输入：VISUAL_LINE 按 3 再按 k；期望：向上扩 3 行；断言：Shift+↑ 帧数为 3。
- R-0732｜输入：VISUAL_LINE 按 3 再按 Shift+g；期望：计数被丢弃；断言：Ctrl+Shift+End 帧数为 1。
- R-0733｜输入：VISUAL_LINE 按 3 再按 g 再按 g；期望：计数被丢弃；断言：Ctrl+Shift+Home 帧数为 1。
- R-0734｜输入：VISUAL_LINE 按 3 再按 h；期望：行范围不变；断言：宿主零帧。
- R-0735｜输入：VISUAL_LINE 按 Esc；期望：退出并补一个 Esc；断言：层位为 NORMAL 且 Esc 按下帧数为 1。
- R-0736｜输入：VISUAL_LINE 按 Esc 后检查 count；期望：计数被丢弃；断言：count 为 0。
- R-0737｜输入：VISUAL_LINE 按 i；期望：吞掉；断言：宿主零帧且层位仍为 VISUAL_LINE。
- R-0738｜输入：VISUAL_LINE 按 a；期望：吞掉；断言：宿主零帧。
- R-0739｜输入：VISUAL_LINE 按 q；期望：吞掉；断言：宿主零帧。
- R-0740｜输入：VISUAL_LINE 中按 Shift；期望：进入 VISUAL_SHIFT；断言：层位含 VISUAL_SHIFT。
- R-0741｜输入：VISUAL_LINE 中按 Shift+d；期望：删整行；断言：帧以 Ctrl+Shift+End 或 Shift+→ 收尾后接 Ctrl+X。
- R-0742｜输入：VISUAL_LINE 按 Shift+y；期望：复制整行；断言：帧为 Ctrl+C 后接 Esc。
- R-0743｜输入：VISUAL_LINE 按 Shift+c；期望：修改整行；断言：帧含 Ctrl+X 且层位为 BASE。
- R-0744｜输入：VISUAL_LINE 执行 y 后检查寄存器类型；期望：行级；断言：Ctrl+C 前存在把行尾换行纳入的 Shift+→。
- R-0745｜输入：VISUAL_LINE 执行 d 后检查；期望：整行被删且不留首空行；断言：Ctrl+X 前存在 Shift+→。
- R-0746｜输入：VISUAL_LINE 执行 c 后检查；期望：留一个空行；断言：帧中存在 Shift+Enter。
- R-0747｜输入：VISUAL_LINE 按 j 再按 y；期望：复制两整行；断言：Ctrl+C 前有 Shift+↓ 与把换行纳入的 Shift+→。
- R-0748｜输入：VISUAL_LINE 按 k 再按 y；期望：向上复制两整行；断言：Shift+↑ 帧数为 1 且 Ctrl+C 帧数为 1。
- R-0749｜输入：VISUAL_LINE 按 g 再按 g 再按 y；期望：从文档首复制到当前行；断言：Ctrl+Shift+Home 在 Ctrl+C 之前。
- R-0750｜输入：VISUAL_LINE 按 Shift+g 再按 y；期望：复制到文档末；断言：Ctrl+Shift+End 在 Ctrl+C 之前。
- R-0751｜输入：VISUAL_LINE 按 Shift+g 后按 Esc；期望：退出选区；断言：层位为 NORMAL 且 Esc 按下帧数为 1。
- R-0752｜输入：最后一行无换行时执行 V d；期望：仍执行整行删除；断言：Shift+→ 后接 Ctrl+X 且 Ctrl+X 帧数为 1。
- R-0753｜输入：最后一行无换行时执行 V y；期望：仍复制整行；断言：Shift+→ 后接 Ctrl+C 且 Ctrl+C 帧数为 1。
- R-0754｜输入：V 后按 v 切字符选；期望：不补重锚键；断言：帧中不出现 Shift+Home 或 Home 重锚帧且层位为 VISUAL。
- R-0755｜输入：VISUAL_LINE 动作结束；期望：光标停在活动端；断言：最后发的是活动端方向键而不回锚点。
- R-0756｜输入：V y 后按 p；期望：按行级规则在下一行新建粘贴；断言：帧序为 End 后接 Shift+Enter，再 Ctrl+V。
- R-0757｜输入：VISUAL_LINE 按 p；期望：不更新剪贴板；断言：帧中无 Ctrl+C。
- R-0758｜输入：VISUAL_LINE 按 x；期望：与 d 等价；断言：两条用例帧序列相同。
- R-0759｜输入：VISUAL_LINE 按 s 后检查层位；期望：进入插入；断言：层位为 BASE 且 Ctrl+X 帧数为 1。
## 第 8 组 操作符层 D/C/Y/INDENT/Z

- R-0760｜输入：NORMAL 按 d；期望：进入删除操作符；断言：层位为 D_OP 且宿主零帧。
- R-0761｜输入：D_OP 按 d；期望：产生删除整行命令；断言：层映射键码为 VIM_OP_DD。
- R-0762｜输入：执行 1dd；期望：删除当前行；断言：帧序为 Home、Home、Shift+End、Shift+→、Ctrl+X。
- R-0763｜输入：执行 1dd；期望：不需要向下扩行；断言：帧中没有 Shift+Down。
- R-0764｜输入：执行 3dd；期望：删除 3 行；断言：Shift+Down 帧数为 2。
- R-0765｜输入：执行 6dd；期望：删除 6 行；断言：Shift+Down 帧数为 5。
- R-0766｜输入：执行 dd；期望：只产生一次编辑；断言：Ctrl+X 帧数为 1。
- R-0767｜输入：对最后一行执行 dd；期望：能删掉该行；断言：帧中存在 Shift+→ 并且删除后无残留首空行。
- R-0768｜输入：对首行执行 dd；期望：不在开头留空行；断言：Ctrl+X 前的选区包含行尾换行。
- R-0769｜输入：对无换行的最后一行执行 dd；期望：仍执行删除；断言：Shift+→ 后接 Ctrl+X 且 Ctrl+X 帧数为 1。
- R-0770｜输入：dd 执行完；期望：回到普通模式；断言：层位为 NORMAL。
- R-0771｜输入：执行 dw；期望：删除到下一词首；断言：帧为 Ctrl+Shift+→ 重复 count 次后接 Ctrl+X。
- R-0772｜输入：dw 执行完；期望：回到普通模式；断言：层位为 NORMAL。
- R-0773｜输入：执行 db；期望：删除到上一词首；断言：帧为 Ctrl+Shift+← 后接 Ctrl+X。
- R-0774｜输入：执行 de；期望：删除到词尾近似；断言：帧为 Ctrl+Shift+→ 后接 Ctrl+X。
- R-0775｜输入：执行 dj；期望：删除到下一行；断言：帧序为 Home、Shift+Down 重复 count 次、Ctrl+X。
- R-0776｜输入：执行 dk；期望：删除到上一行；断言：帧序为 Home、Shift+Up 重复 count 次、Ctrl+X。
- R-0777｜输入：执行 dl；期望：删除当前字符；断言：帧为 Shift+→ 重复 count 次后接 Ctrl+X。
- R-0778｜输入：执行 d0；期望：删除到行首；断言：帧为 Shift+Home 后接 Ctrl+X。
- R-0779｜输入：执行 d$；期望：删除到行尾；断言：帧为 Shift+End 后接 Ctrl+X。
- R-0780｜输入：执行 dG；期望：删除到文档末；断言：帧为 Ctrl+Shift+End 后接 Ctrl+X。
- R-0781｜输入：执行 dgg；期望：删除到文档首；断言：帧为 Ctrl+Shift+Home 后接 Ctrl+X。
- R-0782｜输入：D_OP 中第一次按 g；期望：只记录第一次 g 而不执行；断言：宿主零帧且层位仍为 D_OP。
- R-0783｜输入：D_OP 中第二次按 g；期望：执行 dgg；断言：产生 VIM_OP_DGG 且 Ctrl+X 帧数为 1。
- R-0784｜输入：D_OP 中按 g 后按 j；期望：回 NORMAL 并执行 j；断言：层位先回 NORMAL 且宿主收到 DOWN。
- R-0785｜输入：D_OP 中按 g 后按 Esc；期望：回 NORMAL 并发出 Esc；断言：Esc 按下帧数为 1。
- R-0786｜输入：D_OP 按 Esc；期望：放弃删除并回 NORMAL；断言：宿主 Esc 按下帧数为 1。
- R-0787｜输入：D_OP 按 q；期望：回 NORMAL 且 q 仍吞；断言：宿主零帧且层位为 NORMAL。
- R-0788｜输入：D_OP 按 F5；期望：回 NORMAL 且 F5 透传；断言：帧为 F5 一按一松。
- R-0789｜输入：D_OP 按数字 3；期望：层位不变并更新计数；断言：层位仍为 D_OP 且 count 为 3。
- R-0790｜输入：D_OP 按 0；期望：作为 d0 目标；断言：帧为 Shift+Home 后接 Ctrl+X。
- R-0791｜输入：D_OP 按 Shift+4；期望：作为 d 到行尾；断言：帧为 Shift+End 后接 Ctrl+X。
- R-0792｜输入：D_OP 按 Shift+g；期望：作为 d 到文档末；断言：帧为 Ctrl+Shift+End 后接 Ctrl+X。
- R-0793｜输入：D_OP 无 Shift 按数字 4；期望：不产生行尾目标；断言：帧中没有 Shift+End。
- R-0794｜输入：D_OP 按 Shift 键；期望：吞掉并记录影子；断言：宿主零帧、层位仍 D_OP、影子 Shift 位为 1。
- R-0795｜输入：D_OP 松开 Shift；期望：影子清除；断言：影子 Shift 位为 0。
- R-0796｜输入：D_OP 中按 d 两次；期望：只执行一次 dd；断言：Ctrl+X 帧数为 1。
- R-0797｜输入：检查 D_OP 的 d 格；期望：只映射为 VIM_OP_DD；断言：该格键码等于 VIM_OP_DD。
- R-0798｜输入：检查 D_OP 的 q 格；期望：写 VIM_PASSTHRU；断言：该格键码等于 VIM_PASSTHRU。
- R-0799｜输入：dd 后再按 u；期望：一次撤销即可完整恢复；断言：整条 dd 只含一个 Ctrl+X。
- R-0800｜输入：执行 3dd 后检查 Ctrl+X；期望：仍是一次编辑；断言：Ctrl+X 帧数为 1。
- R-0801｜输入：dd 的选区构造；期望：先扩行再收行尾；断言：Shift+Down 的帧索引小于 Shift+End 的索引。
- R-0802｜输入：dG 执行；期望：一次删除到文档末；断言：Ctrl+X 帧数为 1 且之前有 Ctrl+Shift+End。
- R-0803｜输入：NORMAL 按 c；期望：进入修改操作符；断言：层位为 C_OP 且宿主零帧。
- R-0804｜输入：C_OP 按 c；期望：产生修改整行命令；断言：层映射键码为 VIM_OP_CC。
- R-0805｜输入：执行 cc；期望：修改整行；断言：帧含 Home、Home、Shift+End、Shift+→、Ctrl+X。
- R-0806｜输入：执行 cc；期望：留一个空行；断言：帧序在 Ctrl+X 后含 Shift+Enter 与 Left。
- R-0807｜输入：对首行、中间行、末行分别执行 cc；期望：三种位置都正确；断言：三种用例的帧序列相同。
- R-0808｜输入：cc 执行完；期望：进入插入；断言：层位为 BASE。
- R-0809｜输入：执行 cw；期望：改到下一词首；断言：帧为 Ctrl+Shift+→ 重复 count 次后接 Ctrl+X，再切 BASE。
- R-0810｜输入：执行 cb；期望：改到上一词首；断言：帧为 Ctrl+Shift+← 后接 Ctrl+X，再切 BASE。
- R-0811｜输入：执行 ce；期望：改到词尾近似；断言：帧为 Ctrl+Shift+→ 后接 Ctrl+X，再切 BASE。
- R-0812｜输入：执行 cj；期望：改到下一行；断言：帧序为 Home、Shift+Down 重复 count 次、Ctrl+X，再切 BASE。
- R-0813｜输入：执行 ck；期望：改到上一行；断言：帧序为 Home、Shift+Up 重复 count 次、Ctrl+X，再切 BASE。
- R-0814｜输入：执行 cl；期望：改当前字符；断言：帧为 Shift+→ 重复 count 次后接 Ctrl+X，再切 BASE。
- R-0815｜输入：执行 c0；期望：改到行首；断言：帧为 Shift+Home 后接 Ctrl+X，再切 BASE。
- R-0816｜输入：执行 c$；期望：改到行尾；断言：帧为 Shift+End 后接 Ctrl+X，再切 BASE。
- R-0817｜输入：执行 cG；期望：改到文档末；断言：帧为 Ctrl+Shift+End 后接 Ctrl+X，再切 BASE。
- R-0818｜输入：C_OP 中第一次按 g；期望：只记录第一次 g；断言：宿主零帧且层位仍为 C_OP。
- R-0819｜输入：C_OP 中第二次按 g；期望：执行 cgg；断言：帧为 Ctrl+Shift+Home 后接 Ctrl+X，再切 BASE。
- R-0820｜输入：C_OP 按 Esc；期望：放弃修改并回 NORMAL；断言：宿主 Esc 按下帧数为 1 且层位为 NORMAL。
- R-0821｜输入：C_OP 按非目标键；期望：回 NORMAL 并重识别；断言：该键按 NORMAL 语义执行。
- R-0822｜输入：C_OP 按 d；期望：回 NORMAL 后进入删除操作符；断言：层位最终为 D_OP。
- R-0823｜输入：C_OP 按 c 两次；期望：只执行一次 cc；断言：Ctrl+X 帧数为 1。
- R-0824｜输入：C_OP 无 Shift 按数字 4；期望：不产生行尾目标；断言：帧中没有 Shift+End。
- R-0825｜输入：C_OP 按 Shift+4；期望：作为 c 到行尾；断言：帧为 Shift+End 后接 Ctrl+X。
- R-0826｜输入：C_OP 按 Shift 键；期望：不切层；断言：层位仍为 C_OP 且宿主零帧。
- R-0827｜输入：C_OP 按数字 3；期望：更新计数；断言：层位仍为 C_OP 且 count 为 3。
- R-0828｜输入：C_OP 按 0；期望：作为 c0 目标；断言：帧为 Shift+Home 后接 Ctrl+X。
- R-0829｜输入：cc 后立刻按 Esc；期望：不补额外 Left；断言：Left 帧数等于 cc 自带的一帧。
- R-0830｜输入：C_OP 执行动作后；期望：计数清零；断言：动作后 count 为 0。
- R-0831｜输入：检查 C_OP 的 c 格；期望：只映射为 VIM_OP_CC；断言：该格键码等于 VIM_OP_CC。
- R-0832｜输入：检查 C_OP 的非目标格；期望：写 VIM_PASSTHRU；断言：该格键码等于 VIM_PASSTHRU。
- R-0833｜输入：执行 cw；期望：只进入一次插入；断言：进入 BASE 的次数为 1。
- R-0834｜输入：执行 cc；期望：无名寄存器为行级；断言：删除的选区包含行尾换行。
- R-0835｜输入：执行 3cc；期望：修改 3 行；断言：Shift+Down 帧数为 2。
- R-0836｜输入：C_OP 按 F5；期望：回 NORMAL 且 F5 透传；断言：帧为 F5 一按一松。
- R-0837｜输入：C_OP 按 q；期望：回 NORMAL 且 q 吞；断言：宿主零帧。
- R-0838｜输入：C_OP 按 g 后按 j；期望：回 NORMAL 后下移；断言：宿主收到 DOWN 且不产生修改。
- R-0839｜输入：C_OP 按 Shift+g；期望：作为 c 到文档末；断言：帧为 Ctrl+Shift+End 后接 Ctrl+X。
- R-0840｜输入：C_OP 按 Esc 后；期望：第一次 g 标志清除；断言：first_g 等于 0。
- R-0841｜输入：检查 cc 的编辑次数；期望：只有一次 Ctrl+X；断言：Ctrl+X 帧数为 1。
- R-0842｜输入：NORMAL 按 y；期望：进入复制操作符；断言：层位为 Y_OP 且宿主零帧。
- R-0843｜输入：Y_OP 按 y；期望：产生复制整行命令；断言：层映射键码为 VIM_OP_YY。
- R-0844｜输入：执行 yy；期望：复制整行；断言：帧序为 Home、Home、Shift+Down、Ctrl+C、Esc、Up。
- R-0845｜输入：yy 执行完；期望：回 NORMAL；断言：层位为 NORMAL。
- R-0846｜输入：yy 的复制帧；期望：复制后补 Esc；断言：Esc 帧索引大于 Ctrl+C 帧索引。
- R-0847｜输入：执行 yw；期望：复制到下一词首；断言：帧为 Ctrl+Shift+→ 重复 count 次后接 Ctrl+C 与 Esc。
- R-0848｜输入：执行 yb；期望：复制到上一词首；断言：帧为 Ctrl+Shift+← 后接 Ctrl+C 与 Esc。
- R-0849｜输入：执行 ye；期望：复制到词尾近似；断言：帧为 Ctrl+Shift+→ 后接 Ctrl+C 与 Esc。
- R-0850｜输入：执行 yj；期望：复制到下一行；断言：帧序为 Home、Shift+Down 重复 count 次、Ctrl+C、Esc。
- R-0851｜输入：执行 yk；期望：复制到上一行；断言：帧序为 Home、Shift+Up 重复 count 次、Ctrl+C、Esc。
- R-0852｜输入：执行 yl；期望：复制当前字符；断言：帧为 Shift+→ 重复 count 次后接 Ctrl+C 与 Esc。
- R-0853｜输入：执行 y0；期望：复制到行首；断言：帧为 Shift+Home 后接 Ctrl+C 与 Esc。
- R-0854｜输入：执行 y$；期望：复制到行尾；断言：帧为 Shift+End 后接 Ctrl+C 与 Esc。
- R-0855｜输入：执行 yG；期望：复制到文档末；断言：帧为 Ctrl+Shift+End 后接 Ctrl+C 与 Esc。
- R-0856｜输入：Y_OP 中第一次按 g；期望：只记录第一次 g；断言：宿主零帧且层位仍为 Y_OP。
- R-0857｜输入：Y_OP 中第二次按 g；期望：执行 ygg；断言：帧为 Ctrl+Shift+Home 后接 Ctrl+C 与 Esc。
- R-0858｜输入：Y_OP 按 Esc；期望：放弃复制并回 NORMAL；断言：宿主 Esc 按下帧数为 1 且层位为 NORMAL。
- R-0859｜输入：Y_OP 按非目标键；期望：回 NORMAL 并重识别；断言：该键按 NORMAL 语义执行。
- R-0860｜输入：Y_OP 按 y 两次；期望：只执行一次 yy；断言：Ctrl+C 帧数为 1。
- R-0861｜输入：Y_OP 按数字 3；期望：更新计数；断言：层位仍为 Y_OP 且 count 为 3。
- R-0862｜输入：Y_OP 按 0；期望：作为 y0 目标；断言：帧为 Shift+Home 后接 Ctrl+C 与 Esc。
- R-0863｜输入：Y_OP 按 Shift+4；期望：作为 y 到行尾；断言：帧为 Shift+End 后接 Ctrl+C 与 Esc。
- R-0864｜输入：Y_OP 按 Shift+g；期望：作为 y 到文档末；断言：帧为 Ctrl+Shift+End 后接 Ctrl+C 与 Esc。
- R-0865｜输入：Y_OP 按 Shift 键；期望：不切层；断言：层位仍为 Y_OP 且宿主零帧。
- R-0866｜输入：执行 y 类命令；期望：不修改文本；断言：帧中没有 Ctrl+X 与 Ctrl+V。
- R-0867｜输入：执行 yy；期望：只复制一次；断言：Ctrl+C 帧数为 1。
- R-0868｜输入：Y_OP 执行动作后；期望：计数清零；断言：动作后 count 为 0。
- R-0869｜输入：检查 Y_OP 的 y 格；期望：只映射为 VIM_OP_YY；断言：该格键码等于 VIM_OP_YY。
- R-0870｜输入：检查 Y_OP 的非目标格；期望：写 VIM_PASSTHRU；断言：该格键码等于 VIM_PASSTHRU。
- R-0871｜输入：Y_OP 按 d；期望：回 NORMAL 后进入删除操作符；断言：层位最终为 D_OP。
- R-0872｜输入：Y_OP 按 F5；期望：回 NORMAL 且 F5 透传；断言：帧为 F5 一按一松。
- R-0873｜输入：执行 yy 后检查寄存器类型；期望：行级；断言：Ctrl+C 前存在 Shift+→ 把换行纳入。
- R-0874｜输入：执行 yw 后检查寄存器类型；期望：字符级；断言：选区不包含换行。
- R-0875｜输入：执行 3yy；期望：复制 3 行；断言：Shift+Down 帧数为 2。
- R-0876｜输入：NORMAL_SHIFT 按大于号；期望：进入缩进操作符且方向为正；断言：层位为 INDENT 且方向变量为 1。
- R-0877｜输入：NORMAL_SHIFT 按小于号；期望：进入缩进操作符且方向为负；断言：层位为 INDENT 且方向变量为 -1。
- R-0878｜输入：INDENT 按大于号；期望：缩进当前行；断言：帧为 Tab 一按一松。
- R-0879｜输入：INDENT 按小于号；期望：反缩进当前行；断言：帧为 Shift+Tab 一按一松。
- R-0880｜输入：INDENT 按大于号；期望：使用 Tab 而不是空格；断言：帧 keys 为 TAB 且不是多个空格。
- R-0881｜输入：INDENT 按小于号；期望：使用 Shift+Tab；断言：帧 mods 含 LSFT 且 keys 为 TAB。
- R-0882｜输入：INDENT 按 w；期望：缩进到下一词首范围；断言：先按动作用选区再逐行发 Tab。
- R-0883｜输入：INDENT 按 b；期望：缩进到上一词首范围；断言：选区方向为向左且随后逐行发 Tab。
- R-0884｜输入：INDENT 按 e；期望：缩进到词尾范围；断言：随后逐行发 Tab。
- R-0885｜输入：INDENT 按 j；期望：缩进到下一行；断言：产生 VIM_OP_GT_J 且不产生 DOWN 指针移动。
- R-0886｜输入：INDENT 按 k；期望：缩进到上一行；断言：产生 VIM_OP_GT_K 且不产生 UP 指针移动。
- R-0887｜输入：执行 3 再按大于号；期望：缩进 3 行；断言：Tab 帧数为 3。
- R-0888｜输入：INDENT 按 Esc；期望：放弃并回 NORMAL；断言：宿主 Esc 按下帧数为 1。
- R-0889｜输入：INDENT 按 F5；期望：回 NORMAL 且 F5 透传；断言：帧为 F5 一按一松且层位为 NORMAL。
- R-0890｜输入：INDENT 按 j；期望：不按 NORMAL 的下移处理；断言：帧中没有 KC_DOWN 单独移动。
- R-0891｜输入：INDENT 按 k；期望：不按 NORMAL 的上移处理；断言：帧中没有 KC_UP 单独移动。
- R-0892｜输入：INDENT 按 e；期望：不按 NORMAL 的词尾移动处理；断言：帧中没有单独的 Ctrl+→。
- R-0893｜输入：INDENT 按 q；期望：吞掉；断言：宿主零帧。
- R-0894｜输入：INDENT 执行动作后；期望：计数清零；断言：动作后 count 为 0。
- R-0895｜输入：INDENT 按 Shift；期望：吞掉；断言：宿主零帧且层位仍为 INDENT。
- R-0896｜输入：INDENT 按数字 3；期望：更新计数；断言：层位仍为 INDENT 且 count 为 3。
- R-0897｜输入：从大于号进入 INDENT 后按小于号；期望：执行反缩进；断言：帧为 Shift+Tab。
- R-0898｜输入：INDENT 按 3 再按 w；期望：缩进三行范围；断言：Tab 帧数为 3。
- R-0899｜输入：NORMAL_SHIFT 按 Z；期望：进入保存操作符；断言：层位为 Z_OP 且宿主零帧。
- R-0900｜输入：Z_OP 按 Z；期望：保存；断言：帧为 Ctrl+S 一按一松。
- R-0901｜输入：ZZ 执行完；期望：回 NORMAL；断言：层位为 NORMAL。
- R-0902｜输入：Z_OP 按 Esc；期望：回 NORMAL 且 Esc 透传；断言：宿主 Esc 按下帧数为 1。
- R-0903｜输入：Z_OP 按 q；期望：回 NORMAL 且 q 吞；断言：宿主零帧。
- R-0904｜输入：Z_OP 按 F5；期望：回 NORMAL 且 F5 透传；断言：帧为 F5 一按一松。
- R-0905｜输入：Z_OP 按数字 3 再按 Z；期望：计数被丢弃；断言：Ctrl+S 帧数为 1。
- R-0906｜输入：Z_OP 按其他字母；期望：回 NORMAL 并重识别；断言：层位为 NORMAL 且该键按 NORMAL 语义执行。
- R-0907｜输入：Z_OP 按 Z 两次；期望：只保存一次；断言：Ctrl+S 帧数为 1。
- R-0908｜输入：Z_OP 执行动作后；期望：计数清零；断言：动作后 count 为 0。
- R-0909｜输入：检查 Z_OP 的 Z 格；期望：只映射为 VIM_OP_ZZ；断言：该格键码等于 VIM_OP_ZZ。
## 第 9 组 计数与执行表

- R-0910｜输入：NORMAL 按 1；期望：记录计数；断言：count 等于 1 且宿主零帧。
- R-0911｜输入：NORMAL 按 9；期望：记录计数；断言：count 等于 9 且宿主零帧。
- R-0912｜输入：NORMAL 先按 3 再按 4；期望：后按覆盖；断言：count 等于 4。
- R-0913｜输入：NORMAL 连按 3、4、5；期望：只保留最后一个；断言：count 等于 5。
- R-0914｜输入：NORMAL 先按 3 再按 4；期望：不累加；断言：count 不等于 7。
- R-0915｜输入：NORMAL 按 1 到 9 的任一数字；期望：都不产生宿主报告；断言：每次按键的帧增量为 0。
- R-0916｜输入：NORMAL 按 0；期望：作为行首命令；断言：count 不变且宿主收到 Home。
- R-0917｜输入：NORMAL 按 3 再按 j；期望：按计数重复移动；断言：DOWN 按下帧数为 3。
- R-0918｜输入：NORMAL 按 3 再按 h；期望：按计数重复移动；断言：LEFT 按下帧数为 3。
- R-0919｜输入：NORMAL 按 3 再按 k；期望：按计数重复移动；断言：UP 按下帧数为 3。
- R-0920｜输入：NORMAL 按 3 再按 l；期望：按计数重复移动；断言：RGHT 按下帧数为 3。
- R-0921｜输入：NORMAL 按 3 再按 x；期望：按计数重复删除；断言：Delete 按下帧数为 3。
- R-0922｜输入：NORMAL 按 3 再按 u；期望：按计数重复撤销；断言：Ctrl+Z 帧数为 3。
- R-0923｜输入：NORMAL 按 3 再按 w；期望：按计数重复跳词；断言：Ctrl+→ 帧数为 3。
- R-0924｜输入：NORMAL 按 3 再按 b；期望：按计数重复跳词；断言：Ctrl+← 帧数为 3。
- R-0925｜输入：NORMAL 按 3 再按 e；期望：按计数重复跳词；断言：Ctrl+→ 帧数为 3。
- R-0926｜输入：NORMAL 按 3 再按 p；期望：粘贴只执行一次；断言：Ctrl+V 帧数为 1。
- R-0927｜输入：NORMAL 按 3 再按 s；期望：计数作为范围；断言：Ctrl+X 帧数为 1 且只进入一次插入。
- R-0928｜输入：NORMAL 按 3 再按 Shift+s；期望：计数作为范围；断言：Ctrl+X 帧数为 1 且只进入一次插入。
- R-0929｜输入：NORMAL 按 3 再按 c；期望：计数作为范围；断言：进入 BASE 的次数为 1。
- R-0930｜输入：NORMAL 按 3 再按 c 再按 c；期望：修改 3 行；断言：Shift+Down 帧数为 2。
- R-0931｜输入：NORMAL 按 3 再按 Shift+c；期望：计数作为范围；断言：进入 BASE 的次数为 1。
- R-0932｜输入：NORMAL 按 3 再按 d 再按 d；期望：删除 3 行；断言：Shift+Down 帧数为 2 且 Ctrl+X 帧数为 1。
- R-0933｜输入：NORMAL 按 3 再按 y 再按 y；期望：复制 3 行；断言：Shift+Down 帧数为 2 且 Ctrl+C 帧数为 1。
- R-0934｜输入：NORMAL 按 3 再按 c 再按 c；期望：修改 3 行；断言：Ctrl+X 帧数为 1。
- R-0935｜输入：NORMAL 按 3 再按 Shift+句点；期望：缩进 3 行；断言：Tab 帧数为 3。
- R-0936｜输入：NORMAL 按 3 再按 i 输入 abc 再 Esc；期望：文本重复 3 遍；断言：字母 a、b、c 各出现 3 次。
- R-0937｜输入：NORMAL 按 3 再按 a 输入 x 再 Esc；期望：文本重复 3 遍；断言：字母 x 出现 3 次。
- R-0938｜输入：NORMAL 按 3 再按 Shift+i 输入 x 再 Esc；期望：文本重复 3 遍；断言：字母 x 出现 3 次。
- R-0939｜输入：NORMAL 按 3 再按 Shift+a 输入 x 再 Esc；期望：文本重复 3 遍；断言：字母 x 出现 3 次。
- R-0940｜输入：NORMAL 按 3 再按 o 输入 xyz 再 Esc；期望：三行内容相同；断言：字母 x、y、z 各出现 3 次。
- R-0941｜输入：NORMAL 按 3 再按 Shift+o 输入 x 再 Esc；期望：开 3 行；断言：Shift+Enter 帧数为 3。
- R-0942｜输入：NORMAL 按 3 再按 i；期望：不重发插入入口；断言：Home 帧数为 1。
- R-0943｜输入：NORMAL 按 3 再按 a；期望：不重发插入入口；断言：End 帧数为 1。
- R-0944｜输入：NORMAL 按 3 再按 Shift+i；期望：不重发入口；断言：Home 帧数为 1。
- R-0945｜输入：NORMAL 按 3 再按 Shift+a；期望：不重发入口；断言：End 帧数为 1。
- R-0946｜输入：NORMAL 按 3 再按 o；期望：每遍重发入口；断言：Home 与 Shift+Enter 帧数都为 3。
- R-0947｜输入：NORMAL 按 3 再按 Shift+o；期望：每遍重发入口；断言：Home 与 Shift+Enter 帧数都为 3。
- R-0948｜输入：按 3i 后开始录制；期望：只记录入口之后的字符；断言：录制内容不包含数字 3 与 i。
- R-0949｜输入：3i 录制过程中按退格、回车、Tab；期望：这些键都进入录制；断言：回放时同样出现这些键。
- R-0950｜输入：3i 录制完成；期望：先发第一遍再补两遍；断言：字符帧按三组顺序出现。
- R-0951｜输入：3i 退出插入；期望：补一个 Left；断言：Left 按下帧数为 1。
- R-0952｜输入：3i 录制到 65 个键；期望：放弃重放；断言：字符帧只出现一遍。
- R-0953｜输入：3i 录制溢出后退出；期望：仍补一个 Left；断言：Left 按下帧数为 1。
- R-0954｜输入：NORMAL 按 3 再按 Shift+g；期望：丢弃计数；断言：Ctrl+End 帧数为 1。
- R-0955｜输入：NORMAL 按 3 再按 g 再按 g；期望：丢弃计数；断言：Ctrl+Home 帧数为 1。
- R-0956｜输入：NORMAL 按 3 再按 Shift+z 再按 Shift+z；期望：丢弃计数；断言：Ctrl+S 帧数为 1。
- R-0957｜输入：NORMAL 按 3 再按 v；期望：丢弃计数；断言：Shift+→ 帧数为 1。
- R-0958｜输入：NORMAL 按 3 再按 Shift+v；期望：丢弃计数；断言：Home 与 Shift+End 各 1 次。
- R-0959｜输入：NORMAL 记录计数后按 Esc；期望：计数清零；断言：count 为 0。
- R-0960｜输入：NORMAL 记录计数后切模式；期望：计数清零；断言：切层后 count 为 0。
- R-0961｜输入：NORMAL 记录计数后关闭 vim；期望：计数清零；断言：count 为 0。
- R-0962｜输入：一条带计数命令执行完；期望：计数清零；断言：执行后 count 为 0。
- R-0963｜输入：NORMAL 记录计数后进入操作符层；期望：计数保留；断言：进入后 count 等于记录值。
- R-0964｜输入：检查计数上限；期望：只支持单数字 1 到 9；断言：不存在 count 大于 9 的状态。
- R-0965｜输入：按 2 再按 d 再按 3 再按 w；期望：不产生前后相乘；断言：Ctrl+Shift+→ 帧数为 3。
- R-0966｜输入：NORMAL 按 3 后进入 D_OP 再切回 NORMAL 再按 j；期望：切层已清计数；断言：DOWN 按下帧数为 1。
- R-0967｜输入：NORMAL 记录计数；期望：显示黄色提示；断言：颜色值为黄色。
- R-0968｜输入：进入操作符层；期望：不产生黄色 pending；断言：颜色沿用所属模式颜色。
- R-0969｜输入：执行 VIM_I；期望：行内插入；断言：帧为 Home 一按一松，然后进入 BASE。
- R-0970｜输入：执行 VIM_A；期望：行尾插入；断言：帧为 End 一按一松，然后进入 BASE。
- R-0971｜输入：执行 VIM_O；期望：下方开行；断言：帧序为 Home、Shift+Enter、Up，然后进入 BASE。
- R-0972｜输入：执行 VIM_P；期望：粘贴；断言：帧为 Ctrl+V 一按一松。
- R-0973｜输入：执行 VIM_U；期望：撤销 1 次；断言：Ctrl+Z 按下帧数为 1。
- R-0974｜输入：执行 VIM_S；期望：改字符并插入；断言：帧序为 Shift+→、Ctrl+X，然后进入 BASE。
- R-0975｜输入：执行 VIM_X；期望：删除字符；断言：Delete 按下帧数为 1。
- R-0976｜输入：执行 VIM_X_UPPER；期望：删前一字符；断言：Backspace 按下帧数为 1。
- R-0977｜输入：执行 VIM_W；期望：到下一词首；断言：Ctrl+→ 按下帧数为 1。
- R-0978｜输入：执行 VIM_B；期望：到上一词首；断言：Ctrl+← 按下帧数为 1。
- R-0979｜输入：执行 VIM_E；期望：词尾近似；断言：Ctrl+→ 按下帧数为 1。
- R-0980｜输入：执行 VIM_0；期望：行首；断言：帧为 Home 一按一松。
- R-0981｜输入：执行 VIM_DOLLAR；期望：行尾；断言：帧为 End 一按一松。
- R-0982｜输入：执行 VIM_CARET；期望：首个非空白；断言：帧为 Home 一按一松。
- R-0983｜输入：执行 VIM_D_UPPER；期望：删到行尾；断言：帧序为 Shift+End、Ctrl+X。
- R-0984｜输入：执行 VIM_C_UPPER；期望：改到行尾；断言：帧序为 Shift+End、Ctrl+X，然后进入 BASE。
- R-0985｜输入：执行 VIM_Y_UPPER；期望：行级复制；断言：帧序为 Home、Home、Shift+Down、Ctrl+C、Esc、Up。
- R-0986｜输入：执行 VIM_S_UPPER；期望：改整行；断言：帧序为 Home、Home、Shift+End、Shift+→、Ctrl+X、Shift+Enter、Left。
- R-0987｜输入：执行 VIM_J_UPPER；期望：合并下一行；断言：帧序为 End、Space、Delete、Left。
- R-0988｜输入：执行 VIM_P_UPPER；期望：粘贴到前面；断言：帧为 Ctrl+V 一按一松。
- R-0989｜输入：执行 VIM_I_UPPER；期望：行首插入；断言：帧为 Home 一按一松。
- R-0990｜输入：执行 VIM_A_UPPER；期望：行尾插入；断言：帧为 End 一按一松。
- R-0991｜输入：执行 VIM_O_UPPER；期望：上方开行；断言：帧序为 Home、Shift+Enter、Up。
- R-0992｜输入：执行 VIM_W_UPPER；期望：到下一词首；断言：帧为 Ctrl+→ 一按一松。
- R-0993｜输入：执行 VIM_B_UPPER；期望：到上一词首；断言：帧为 Ctrl+← 一按一松。
- R-0994｜输入：执行 VIM_E_UPPER；期望：词尾近似；断言：帧为 Ctrl+→ 一按一松。
- R-0995｜输入：执行 VIM_G_UPPER；期望：到文档末；断言：帧为 Ctrl+End 一按一松。
- R-0996｜输入：执行 VIM_GG；期望：到文档首；断言：帧为 Ctrl+Home 一按一松。
- R-0997｜输入：执行 VIM_GG_VIS；期望：扩选到文档首；断言：帧为 Ctrl+Shift+Home 一按一松。
- R-0998｜输入：执行 VIM_GG_VLINE；期望：行选扩到文档首；断言：帧为 Ctrl+Shift+Home 一按一松。
- R-0999｜输入：执行 VIM_OP_DD 且计数为 1；期望：删一行；断言：帧序为 Home、Home、Shift+End、Shift+→、Ctrl+X。
- R-1000｜输入：执行 VIM_OP_DW；期望：删到下一词首；断言：帧为 Ctrl+Shift+→ 后接 Ctrl+X。
- R-1001｜输入：执行 VIM_OP_DB；期望：删到上一词首；断言：帧为 Ctrl+Shift+← 后接 Ctrl+X。
- R-1002｜输入：执行 VIM_OP_DE；期望：删到词尾；断言：帧为 Ctrl+Shift+→ 后接 Ctrl+X。
- R-1003｜输入：执行 VIM_OP_DJ；期望：删到下一行；断言：帧序为 Home、Shift+Down、Ctrl+X。
- R-1004｜输入：执行 VIM_OP_DK；期望：删到上一行；断言：帧序为 Home、Shift+Up、Ctrl+X。
- R-1005｜输入：执行 VIM_OP_DL；期望：删当前字符；断言：帧为 Shift+→ 后接 Ctrl+X。
- R-1006｜输入：执行 VIM_OP_D0；期望：删到行首；断言：帧为 Shift+Home 后接 Ctrl+X。
- R-1007｜输入：执行 VIM_OP_DDOL；期望：删到行尾；断言：帧为 Shift+End 后接 Ctrl+X。
- R-1008｜输入：执行 VIM_OP_DG；期望：删到文档末；断言：帧为 Ctrl+Shift+End 后接 Ctrl+X。
- R-1009｜输入：执行 VIM_OP_DGG；期望：删到文档首；断言：帧为 Ctrl+Shift+Home 后接 Ctrl+X。
- R-1010｜输入：执行 C 系列任一命令；期望：结构与 D 系列相同；断言：末尾 Ctrl+X 之后进入 BASE。
- R-1011｜输入：执行 Y 系列任一命令；期望：结构为复制；断言：Ctrl+X 被替换为 Ctrl+C 且末尾补 Esc。
- R-1012｜输入：执行 VIM_V；期望：进入字符选；断言：帧为 Shift+→ 后切 VISUAL。
- R-1013｜输入：执行 VIM_VLINE；期望：进入行选；断言：帧序为 Home、Shift+End 后切 VISUAL_LINE。
- R-1014｜输入：执行 VIM_VIS_D；期望：删除选区；断言：帧为 Ctrl+X 且层位回 NORMAL。
- R-1015｜输入：执行 VIM_VIS_X；期望：删除选区；断言：帧为 Ctrl+X 且层位回 NORMAL。
- R-1016｜输入：执行 VIM_VIS_Y；期望：复制选区；断言：帧为 Ctrl+C 后接 Esc。
- R-1017｜输入：执行 VIM_VIS_C；期望：剪选区并插入；断言：帧为 Ctrl+X 且层位为 BASE。
- R-1018｜输入：执行 VIM_VIS_S；期望：剪选区并插入；断言：帧为 Ctrl+X 且层位为 BASE。
- R-1019｜输入：执行 VIM_VIS_P；期望：粘贴覆盖；断言：帧为 Ctrl+V 后接 Esc。
- R-1020｜输入：执行 VIM_OP_GT；期望：缩进；断言：帧为 Tab 一按一松。
- R-1021｜输入：执行 VIM_OP_LT；期望：反缩进；断言：帧为 Shift+Tab 一按一松。
- R-1022｜输入：执行 VIM_OP_ZZ；期望：保存；断言：帧为 Ctrl+S 一按一松。
- R-1023｜输入：执行 VIM_1 到 VIM_9 中任一；期望：只记录计数；断言：宿主零帧。
- R-1024｜输入：执行 VIM_CTRL_F；期望：下翻页；断言：帧序为清修饰、PageDown、恢复修饰。
- R-1025｜输入：执行 VIM_CTRL_B；期望：上翻页；断言：帧序为清修饰、PageUp、恢复修饰。
- R-1026｜输入：检查执行表覆盖；期望：键码表中的每个 VIM 码都有条目；断言：未命中条目的 VIM 码数量为 0。
- R-1027｜输入：glue 收到未登记键码；期望：不产生任何报告；断言：宿主零帧且不崩溃。
- R-1028｜输入：检查执行表顺序；期望：每条序列的键顺序固定；断言：同一命令两次执行帧序列相同。
- R-1029｜输入：比较不同模式同名命令的键码；期望：拆成两个键码；断言：VIM_DOLLAR 不等于可视专用键码。
- R-1030｜输入：检查可视移动实现；期望：使用专用可视键码；断言：可视层不直接静态映射方向键。
- R-1031｜输入：执行多行选择；期望：Shift 保持按住；断言：连续帧的 mods 都含 LSFT 直到显式释放。
- R-1032｜输入：执行同一键重复；期望：每次都有完整按下与松开；断言：key_n 产生 n 组配对帧。
- R-1033｜输入：执行修饰加键；期望：合成一份报告；断言：该帧同时含 mods 与 keys，没有拆成两帧。
- R-1034｜输入：命令执行前检查修饰；期望：先清物理修饰；断言：清修饰帧索引小于第一个命令键帧。
- R-1035｜输入：命令执行后检查修饰；期望：恢复物理修饰；断言：末帧 mods 等于命令前快照。
- R-1036｜输入：检查发键模型；期望：没有队列；断言：注入返回后帧数不再增长。
- R-1037｜输入：检查键数预算；期望：每条命令键数可算；断言：期望帧数与实测帧数相等。
- R-1038｜输入：检查带计数命令键数；期望：等于单次键数乘计数；断言：3j 帧数为单次帧数的 3 倍。
## 第 10 组 运行时影子（Alt / GUI / 鼠标 / dgg）

- R-1039｜输入：按下左 Ctrl；期望：影子记录左 Ctrl；断言：影子 LCTL 位为 1。
- R-1040｜输入：松开左 Ctrl；期望：影子清除左 Ctrl；断言：影子 LCTL 位为 0。
- R-1041｜输入：按下右 Ctrl；期望：影子记录右 Ctrl；断言：影子 RCTL 位为 1 且 LCTL 位为 0。
- R-1042｜输入：按下左 Shift 再按右 Shift；期望：两位独立；断言：影子 LSFT 与 RSFT 同时为 1。
- R-1043｜输入：按下左 Alt；期望：只记录左 Alt；断言：影子 LALT 为 1 且 RALT 为 0。
- R-1044｜输入：按下右 GUI；期望：只记录右 GUI；断言：影子 RGUI 为 1 且 LGUI 为 0。
- R-1045｜输入：按下被吞掉的 Caps；期望：影子仍记录 Ctrl；断言：影子 LCTL 为 1。
- R-1046｜输入：按下 LM 修饰；期望：影子记录该修饰；断言：影子对应位为 1。
- R-1047｜输入：被吞掉 Ctrl 后读取系统修饰；期望：系统看不到；断言：get_mods 不含 LCTL 而影子含 LCTL。
- R-1048｜输入：在按键事件入口更新影子；期望：按物理位置识别修饰键；断言：矩阵位置对应修饰表时置位。
- R-1049｜输入：按住修饰时切层再松开；期望：松开仍能清位；断言：影子对应位变为 0。
- R-1050｜输入：执行 TO 切层；期望：影子不被清除；断言：切层前后影子值相同。
- R-1051｜输入：LM 释放；期望：影子清除该修饰；断言：影子对应位为 0。
- R-1052｜输入：vim 关闭时按修饰；期望：影子仍更新；断言：影子值随按压变化。
- R-1053｜输入：开机初始化；期望：影子为空；断言：影子所有位为 0。
- R-1054｜输入：同时按住左 Shift 与左 Ctrl 再松开其中一个；期望：只清对应位；断言：另一个位保持为 1。
- R-1055｜输入：同时按住三个修饰；期望：影子位数为 3；断言：影子置位计数等于 3。
- R-1056｜输入：修饰键被重映射到别的层；期望：仍按物理位置记入影子；断言：影子值与层解析结果无关。
- R-1057｜输入：做组合判断前；期望：先读影子；断言：判定函数参数包含影子快照。
- R-1058｜输入：更新影子；期望：不产生宿主报告；断言：帧增量为 0。
- R-1059｜输入：更新影子；期望：不改变层状态；断言：layer_state 前后相同。
- R-1060｜输入：Insert 下按左 Shift 再按 Esc；期望：输出波浪号；断言：帧含 Shift 与反引号键。
- R-1061｜输入：Insert 下按右 Shift 再按 Esc；期望：输出反引号；断言：帧不含 Shift 且 keys 为反引号。
- R-1062｜输入：D_OP 中按住 Shift 再按 4；期望：按行尾目标执行；断言：帧为 Shift+End 后接 Ctrl+X。
- R-1063｜输入：D_OP 中无 Shift 按 4；期望：不执行行尾目标；断言：帧中没有 Shift+End。
- R-1064｜输入：MOUSE 中按住 Shift 再按 J；期望：滚轮向下；断言：帧为滚轮下键码且不含指针下键码。
- R-1065｜输入：MOUSE 中按住 Shift 再按 K；期望：滚轮向上；断言：帧为滚轮上键码且不含指针上键码。
- R-1066｜输入：NORMAL 按住左 Alt 再按 c；期望：发 BASE 的 c；断言：帧 mods 含 LALT 且 keys 为 C。
- R-1067｜输入：NORMAL 按住左 GUI 再按 c；期望：发 BASE 的 c；断言：帧 mods 含 LGUI 且 keys 为 C。
- R-1068｜输入：NORMAL 同时按住 Alt 与 GUI 再按 c；期望：发 BASE 的 c；断言：帧 mods 同时含 LALT 与 LGUI。
- R-1069｜输入：NORMAL 按住 Alt 再按 h；期望：仍是方向键；断言：帧 mods 含 LALT 且 keys 为 LEFT。
- R-1070｜输入：NORMAL 按住 GUI 再按 j；期望：仍是方向键；断言：帧 mods 含 LGUI 且 keys 为 DOWN。
- R-1071｜输入：NORMAL 按住 Alt 再按 k；期望：仍是方向键；断言：帧 mods 含 LALT 且 keys 为 UP。
- R-1072｜输入：NORMAL 按住 GUI 再按 l；期望：仍是方向键；断言：帧 mods 含 LGUI 且 keys 为 RGHT。
- R-1073｜输入：NORMAL 按住 Alt 再按数字 3；期望：发 Alt+3；断言：帧 mods 含 LALT 且 keys 为 3。
- R-1074｜输入：NORMAL 按住 Alt 再按 d；期望：不进入删除操作符；断言：层位仍为 NORMAL。
- R-1075｜输入：NORMAL 按住 Alt 再按 v；期望：不进入字符选；断言：层位仍为 NORMAL。
- R-1076｜输入：NORMAL 按住 Alt 再按 g；期望：不进入 G 层；断言：层位仍为 NORMAL。
- R-1077｜输入：NORMAL 按住 Alt 再按 Enter；期望：发 Alt+Enter；断言：帧 mods 含 LALT 且 keys 为 ENTER。
- R-1078｜输入：NORMAL 按住 Alt 再按 F5；期望：发 Alt+F5；断言：帧 mods 含 LALT 且 keys 为 F5。
- R-1079｜输入：NORMAL 按住 Alt 再按 d 后再松开 Alt；期望：松开后不残留 Alt；断言：释放帧 mods 不含 LALT 且下一次按 d 进入 D_OP。
- R-1080｜输入：NORMAL 按住 GUI 再按 q；期望：不再吞键；断言：帧 keys 为 Q。
- R-1081｜输入：NORMAL 按住 Shift 与 Alt 再按 d；期望：发大写 D；断言：帧 mods 同时含 LSFT 与 LALT。
- R-1082｜输入：NORMAL 按住 Ctrl 与 Alt 再按 c；期望：发 Ctrl+Alt+C；断言：帧 mods 同时含 LCTL 与 LALT。
- R-1083｜输入：NORMAL 按住 Alt 再按 Space；期望：发 Alt+Space；断言：帧 mods 含 LALT 且 keys 为 SPC。
- R-1084｜输入：NORMAL 按住 Alt 再按 Backspace；期望：发 Alt+Backspace；断言：帧 mods 含 LALT 且 keys 为 BSPC。
- R-1085｜输入：NORMAL 按住 GUI 再按 x；期望：发 GUI+x；断言：帧 mods 含 LGUI 且 keys 为 X。
- R-1086｜输入：NORMAL 按住 Alt 再按右方向键；期望：透传方向键；断言：帧 mods 含 LALT 且 keys 为 RGHT。
- R-1087｜输入：NORMAL 按住 Alt 再按数字 3 之后按 j；期望：数字与 j 都不进入 vim 逻辑；断言：count 仍为 0。
- R-1088｜输入：NORMAL 按住 Alt 时执行按键；期望：不命中执行表；断言：执行表命中计数为 0。
- R-1089｜输入：NORMAL 按住 Alt 时发送一个字符；期望：只发一个 tap；断言：按键帧数为 2。
- R-1090｜输入：MOUSE 中按 h；期望：指针左移；断言：帧为 KC_MS_LEFT。
- R-1091｜输入：MOUSE 中按 l；期望：指针右移；断言：帧为 KC_MS_RIGHT。
- R-1092｜输入：MOUSE 中按 j；期望：指针下移；断言：帧为 KC_MS_DOWN。
- R-1093｜输入：MOUSE 中按 k；期望：指针上移；断言：帧为 KC_MS_UP。
- R-1094｜输入：MOUSE 中按上方向键；期望：滚轮上；断言：帧为滚轮上键码。
- R-1095｜输入：MOUSE 中按下方向键；期望：滚轮下；断言：帧为滚轮下键码。
- R-1096｜输入：MOUSE 中按 Space；期望：左键单击；断言：帧为 KC_MS_BTN1 一按一松。
- R-1097｜输入：MOUSE 中按 Enter；期望：右键；断言：帧为 KC_MS_BTN2 一按一松。
- R-1098｜输入：MOUSE 中按左 Shift；期望：吞掉并记影子；断言：宿主零帧且影子 LSFT 为 1。
- R-1099｜输入：MOUSE 中松开左 Shift；期望：影子清除；断言：影子 LSFT 为 0。
- R-1100｜输入：MOUSE 中按 Ctrl；期望：退出并重识别 Ctrl；断言：层位回来源且帧含 LCTL。
- R-1101｜输入：MOUSE 中按 Alt；期望：退出并重识别 Alt；断言：层位回来源且帧含 LALT。
- R-1102｜输入：MOUSE 中按 GUI；期望：退出并重识别 GUI；断言：层位回来源且帧含 LGUI。
- R-1103｜输入：MOUSE 中按 q；期望：退出并重识别 q；断言：层位回来源且该键未被吞。
- R-1104｜输入：MOUSE 中按其他键退出；期望：先释放所有鼠标键；断言：退出前存在鼠标键松开帧。
- R-1105｜输入：从 NORMAL 进入 MOUSE 后退出；期望：回 NORMAL；断言：层位为 NORMAL。
- R-1106｜输入：从 VISUAL 进入 MOUSE 后退出；期望：回 VISUAL；断言：层位为 VISUAL。
- R-1107｜输入：右 Alt 短按两次；期望：进入再退出；断言：两次后层位回到进入前。
- R-1108｜输入：右 Alt 长按；期望：当普通修饰；断言：宿主收到 RAlt 且影子 RALT 为 1。
- R-1109｜输入：MOUSE 中右 Alt 按下；期望：不触发修饰键退出规则；断言：层位仍为 MOUSE。
- R-1110｜输入：MOUSE 中同时按住左右 Shift 再按 J；期望：滚轮向下；断言：只发一个滚轮下键码。
- R-1111｜输入：MOUSE 中按住 Shift 再按 Space；期望：仍执行左键；断言：帧含 KC_MS_BTN1。
- R-1112｜输入：D_OP 中按住 Shift 再按 g；期望：执行 dG；断言：帧为 Ctrl+Shift+End 后接 Ctrl+X。
- R-1113｜输入：D_OP 中无 Shift 按 g；期望：只记第一次 g；断言：宿主零帧且 first_g 为 1。
- R-1114｜输入：D_OP 中连续按两次无 Shift 的 g；期望：执行 dgg；断言：帧为 Ctrl+Shift+Home 后接 Ctrl+X。
- R-1115｜输入：dgg 执行完；期望：第一次 g 标志清除；断言：first_g 为 0。
- R-1116｜输入：C_OP 中连续按两次 g；期望：执行 cgg；断言：帧含 Ctrl+Shift+Home 且层位为 BASE。
- R-1117｜输入：Y_OP 中连续按两次 g；期望：执行 ygg；断言：帧含 Ctrl+Shift+Home 与 Ctrl+C。
- R-1118｜输入：D_OP 中按 g 后按 Esc；期望：清除第一次 g；断言：first_g 为 0 且回 NORMAL。
- R-1119｜输入：D_OP 中按住 Shift 再按 4 后松开 Shift 再按 4；期望：第二次不按行尾处理；断言：第二次帧中没有 Shift+End。
- R-1120｜输入：影子变化；期望：不影响计数；断言：影子置位前后 count 不变。
- R-1121｜输入：检查层总数；期望：影子能力不额外占层；断言：层总数仍为 16。
- R-1122｜输入：测试读取影子；期望：存在只读查询接口；断言：查询函数不改变影子值。
## 第 11 组 Esc 四情况与宽限期

- R-1123｜输入：Insert 且在宽限窗口外按 Esc 0ms；期望：回 NORMAL 且不发键；断言：层位 NORMAL 且宿主零帧。
- R-1124｜输入：Insert 且在宽限窗口外按 Esc 10ms；期望：回 NORMAL；断言：宿主零帧。
- R-1125｜输入：Insert 且在宽限窗口外按 Esc 100ms；期望：回 NORMAL；断言：宿主零帧。
- R-1126｜输入：Insert 且在宽限窗口外按 Esc 199ms；期望：回 NORMAL；断言：宿主零帧。
- R-1127｜输入：Insert 且在宽限窗口外按 Esc 200ms；期望：回 NORMAL；断言：宿主零帧。
- R-1128｜输入：Insert 且在宽限窗口外按 Esc 250ms；期望：回 NORMAL；断言：宿主零帧。
- R-1129｜输入：Insert 且在宽限窗口内按 Esc 0ms；期望：发真 Esc 并留在 Insert；断言：宿主 Esc 一按一松且层位仍 BASE。
- R-1130｜输入：Insert 且在宽限窗口内按 Esc 100ms；期望：发真 Esc；断言：宿主 Esc 按下帧数为 1。
- R-1131｜输入：Insert 且在宽限窗口内按 Esc 199ms；期望：发真 Esc；断言：Esc 按下帧数为 1。
- R-1132｜输入：Insert 且在宽限窗口内按 Esc 200ms；期望：按规格回 NORMAL；断言：层位 NORMAL 且宿主零帧。
- R-1133｜输入：Insert 且在宽限窗口内按 Esc 201ms；期望：回 NORMAL；断言：宿主零帧。
- R-1134｜输入：NORMAL 空闲按 Esc；期望：发真 Esc 并进入 Insert；断言：帧含一个 Esc 且层位 BASE。
- R-1135｜输入：NORMAL 空闲按 Esc 0ms；期望：发真 Esc；断言：Esc 按下帧数为 1。
- R-1136｜输入：NORMAL 空闲长按 Esc 500ms；期望：仍发真 Esc；断言：Esc 按下帧数为 1。
- R-1137｜输入：NORMAL 空闲按 Esc；期望：以松开时刻开启 3s 窗口；断言：窗口起点等于该次 release 时间戳。
- R-1138｜输入：窗口内再按 Esc；期望：发真 Esc 并重置窗口；断言：第二个 Esc 帧存在且窗口起点更新。
- R-1139｜输入：窗口过期后按 Esc；期望：按 Insert 规则处理；断言：回 NORMAL 且宿主零帧。
- R-1140｜输入：从 i 进入 Insert 后按 Esc；期望：不进入宽限；断言：回 NORMAL 且零帧。
- R-1141｜输入：从 a 进入 Insert 后按 Esc；期望：不进入宽限；断言：回 NORMAL 且零帧。
- R-1142｜输入：从 o 进入 Insert 后按 Esc；期望：不进入宽限；断言：回 NORMAL 且零帧。
- R-1143｜输入：从大写 I 进入 Insert 后按 Esc；期望：不进入宽限；断言：回 NORMAL 且零帧。
- R-1144｜输入：从大写 A 进入 Insert 后按 Esc；期望：不进入宽限；断言：回 NORMAL 且零帧。
- R-1145｜输入：从大写 O 进入 Insert 后按 Esc；期望：不进入宽限；断言：回 NORMAL 且零帧。
- R-1146｜输入：开机即为 Insert 时按 Esc；期望：不进入宽限；断言：回 NORMAL 且零帧。
- R-1147｜输入：Caps 开启 vim 后按 Esc；期望：不进入宽限；断言：回 NORMAL 且零帧。
- R-1148｜输入：Esc 按下事件；期望：始终被吞；断言：按下帧不存在于宿主。
- R-1149｜输入：Esc 松开且判定不发键；期望：松开也被吞；断言：松开帧不存在于宿主。
- R-1150｜输入：一次不匹配的 Esc 松开；期望：正常放行；断言：该松开帧存在且不报错。
- R-1151｜输入：Esc 判定；期望：在松开事件内完成；断言：松开注入返回后层位已确定。
- R-1152｜输入：Esc 判定；期望：不依赖周期钩子；断言：不推进时钟时判定结果不变。
- R-1153｜输入：Esc 按住期间按其他键；期望：不取消判定；断言：松开结果与单独按 Esc 相同。
- R-1154｜输入：Esc 按下时左 Shift 已按住；期望：快照记录左 Shift；断言：按下时快照变量为左 Shift。
- R-1155｜输入：Esc 按下时右 Shift 已按住；期望：快照记录右 Shift；断言：按下时快照变量为右 Shift。
- R-1156｜输入：先松左 Shift 再松 Esc 且按下时左 Shift 在位；期望：仍判为左 Shift 组合；断言：输出波浪号。
- R-1157｜输入：先松右 Shift 再松 Esc 且按下时右 Shift 在位；期望：仍判为右 Shift 组合；断言：输出反引号且帧不含 Shift。
- R-1158｜输入：先松 Esc 再松 Shift；期望：Esc 判定不受随后松开影响；断言：输出与快照一致。
- R-1159｜输入：Esc 按下后 vim 被关闭；期望：丢弃本次判定；断言：松开后宿主零帧。
- R-1160｜输入：Esc 按下后 vim 关闭又开启；期望：仍丢弃；断言：宿主零帧且层位 BASE。
- R-1161｜输入：按住 Fn 时按 Esc；期望：不进入本节判定；断言：Esc 层规则不执行。
- R-1162｜输入：Fn+Esc 短按；期望：无功能；断言：宿主零帧且不触发 reset。
- R-1163｜输入：Fn+Esc 按住 2.9s；期望：不触发 reset；断言：reset 调用计数为 0。
- R-1164｜输入：Fn+Esc 按住 3.0s；期望：触发 EEPROM reset；断言：reset 调用计数为 1。
- R-1165｜输入：Fn+Esc 触发 reset；期望：不发送 Esc；断言：宿主零帧。
- R-1166｜输入：Insert 下左 Shift+Esc；期望：输出波浪号；断言：帧含 Shift 与反引号键码。
- R-1167｜输入：Insert 下右 Shift+Esc；期望：输出反引号；断言：帧不含 Shift 且 keys 为反引号。
- R-1168｜输入：右 Shift+Esc 输出；期望：右 Shift 被剥离；断言：该帧 mods 为 0。
- R-1169｜输入：左 Shift+Esc 输出；期望：保留 Shift；断言：该帧 mods 含 LSFT。
- R-1170｜输入：NORMAL 下按住 Shift 再按 Esc；期望：该 Esc 被 SHIFT 层吞掉；断言：宿主零帧且层位仍为 NORMAL_SHIFT。
- R-1171｜输入：VISUAL 按 Esc；期望：退出选区；断言：层位 NORMAL 且 Esc 按下帧数为 1。
- R-1172｜输入：VISUAL_LINE 按 Esc；期望：退出选区；断言：层位 NORMAL 且 Esc 按下帧数为 1。
- R-1173｜输入：D_OP 按 Esc；期望：退出操作符并回原模式；断言：Esc 按下帧数为 1。
- R-1174｜输入：C_OP 按 Esc；期望：退出并回原模式；断言：Esc 按下帧数为 1。
- R-1175｜输入：Y_OP 按 Esc；期望：退出并回原模式；断言：Esc 按下帧数为 1。
- R-1176｜输入：INDENT 按 Esc；期望：退出并回原模式；断言：Esc 按下帧数为 1。
- R-1177｜输入：Z_OP 按 Esc；期望：退出并按非 vim 键透传；断言：宿主 Esc 按下帧数为 1。
- R-1178｜输入：从 NORMAL 进入 G 后按 Esc；期望：回 NORMAL 后按空闲规则处理；断言：宿主收到 Esc 且层位 BASE。
- R-1179｜输入：从 VISUAL 进入 G 后按 Esc；期望：回 VISUAL 后退出选区；断言：层位 NORMAL 且 Esc 帧数为 1。
- R-1180｜输入：宽限窗口内再按 Esc；期望：重置计时器；断言：重置后 2999ms 内仍判宽限。
- R-1181｜输入：Esc 处理完成；期望：计数被清除；断言：count 为 0。
- R-1182｜输入：Esc 处理完成；期望：不残留多键状态；断言：pending 为 false。
- R-1183｜输入：Esc 处理；期望：不影响 Fn 层；断言：按住 Fn 时 FN 层位保持不变。
- R-1184｜输入：BASE 层按 Shift+Esc；期望：输出波浪号；断言：帧含 Shift 与反引号键码。
- R-1185｜输入：Esc 松开未匹配按下；期望：不被误吞；断言：该帧正常发出。
- R-1186｜输入：连续快速按两次 Esc 在窗口内；期望：第二次仍为真 Esc；断言：Esc 按下帧数为 2。
- R-1187｜输入：操作符层按 Esc 后再按 Esc；期望：每次各发一个 Esc；断言：总计 Esc 按下帧数为 2。
- R-1188｜输入：Esc 判定使用的时间；期望：只用 Esc 自身 press 与 release；断言：其他键时间戳不参与计算。
- R-1189｜输入：只注入孤儿 Esc 松开；期望：正常放行；断言：帧中存在 Esc 松开且无异常。
## 第 12 组 边界、变异、流程

- R-1190｜输入：尝试声明第 17 层；期望：构建失败；断言：编译返回非零。
- R-1191｜输入：把某个 LM 层号设为 16；期望：配置校验拒绝；断言：初始化返回错误。
- R-1192｜输入：让两个层字段取相同值；期望：启动校验失败；断言：校验函数返回非零。
- R-1193｜输入：计数插入录制 64 个键；期望：仍可重放；断言：重放次数等于 count。
- R-1194｜输入：计数插入录制 65 个键；期望：放弃重放；断言：文本只出现一遍。
- R-1195｜输入：一条命令需要 257 个按键动作；期望：截断在 256；断言：动作计数不超过 256。
- R-1196｜输入：可视模式到达 256 动作后继续同向移动；期望：不再扩展；断言：动作数保持 256 且无错乱键。
- R-1197｜输入：同时按住 8 个键；期望：消费栈记录全部；断言：栈深为 8。
- R-1198｜输入：同时按住 9 个键；期望：第 9 个不入栈但仍放行；断言：栈深为 8 且该键帧存在。
- R-1199｜输入：一帧超过 6 个普通键；期望：分帧发送；断言：每帧非修饰键不超过 6 个。
- R-1200｜输入：检查发键实现；期望：无队列；断言：注入返回后帧数不再增长。
- R-1201｜输入：检查 glue 发键路径；期望：不使用阻塞等待；断言：等待函数调用计数为 0。
- R-1202｜输入：检查构建配置；期望：不启用严格层释放；断言：STRICT_LAYER_RELEASE 未定义。
- R-1203｜输入：检查按键处理；期望：不使用绕过缓存的接口；断言：process_record_nocache 调用次数为 0。
- R-1204｜输入：某格写 KC_NO；期望：吞键；断言：宿主零帧且不穿透到下层。
- R-1205｜输入：某格写 KC_TRNS；期望：穿透；断言：解析结果等于下一层同位置键码。
- R-1206｜输入：操作符层非目标格写 VIM_PASSTHRU；期望：回退并重识别；断言：原键不丢失。
- R-1207｜输入：NORMAL 层按非 vim 功能键；期望：透传；断言：帧含原键码。
- R-1208｜输入：NORMAL 层按其他字母；期望：吞掉；断言：宿主零帧。
- R-1209｜输入：修饰层某格留空；期望：不得出现该留空；断言：检查后留空格数量为 0。
- R-1210｜输入：计数超过 9；期望：不存在该状态；断言：count 的最大值为 9。
- R-1211｜输入：尝试使用多位计数；期望：不支持；断言：连按两个数字后 count 只等于后一个。
- R-1212｜输入：G 或 gg 带计数；期望：计数被丢弃；断言：跳转命令只执行一次。
- R-1213｜输入：按 3 再按 d 再按 2 再按 w；期望：计数被后按数字覆盖；断言：Ctrl+Shift+→ 帧数为 2。
- R-1214｜输入：对无换行末行执行 dd；期望：仍执行删除；断言：Ctrl+X 帧数为 1 且 Shift+→ 帧存在。
- R-1215｜输入：可视模式动作数达上限；期望：不丢键错乱；断言：帧序列前缀正确且后续无动作。
- R-1216｜输入：鼠标短按与长按的 200ms 边界；期望：200ms 判长按；断言：恰好 200ms 时走长按分支。
- R-1217｜输入：Esc 宽限的 3000ms 边界；期望：3000ms 判过期；断言：恰好 3000ms 时回 NORMAL。
- R-1218｜输入：右 Shift 加字母；期望：不进入 NORMAL_SHIFT；断言：层位仍为 NORMAL。
- R-1219｜输入：检查 CAPS_HOLD 层字母格；期望：全部填 BASE 值；断言：留空格数量为 0。
- R-1220｜输入：删除 dd 的 Shift+→ 收尾；期望：用例失败；断言：变异体运行返回非零。
- R-1221｜输入：删除发键前的清修饰；期望：D 用例失败；断言：变异体运行返回非零。
- R-1222｜输入：把计数改成累加；期望：计数用例失败；断言：变异体运行返回非零。
- R-1223｜输入：把 200ms 改成 201ms；期望：边界用例失败；断言：变异体运行返回非零。
- R-1224｜输入：把 32 位计时改成 16 位；期望：回绕用例失败；断言：变异体运行返回非零。
- R-1225｜输入：删除 Esc 宽限逻辑；期望：宽限用例失败；断言：变异体运行返回非零。
- R-1226｜输入：让右 Shift 也进入 SHIFT 层；期望：右 Shift 用例失败；断言：变异体运行返回非零。
- R-1227｜输入：把 NORMAL_CTRL 普通键改成 KC_TRNS；期望：Ctrl 组合用例失败；断言：变异体运行返回非零。
- R-1228｜输入：把 CAPS_HOLD 层留空；期望：Caps 组合用例失败；断言：变异体运行返回非零。
- R-1229｜输入：让 Alt 组合被吞；期望：Alt 透传用例失败；断言：变异体运行返回非零。
- R-1230｜输入：让鼠标 Shift+J 发指针而不是滚轮；期望：滚轮用例失败；断言：变异体运行返回非零。
- R-1231｜输入：让第二次 g 不执行 dgg；期望：dgg 用例失败；断言：变异体运行返回非零。
- R-1232｜输入：让数字发到宿主；期望：零帧用例失败；断言：变异体运行返回非零。
- R-1233｜输入：让 TO 不清旧层；期望：互斥用例失败；断言：变异体运行返回非零。
- R-1234｜输入：把 dd 改成循环删除；期望：单次编辑用例失败；断言：变异体运行返回非零。
- R-1235｜输入：删除 y 末尾的 Esc；期望：残留选区用例失败；断言：变异体运行返回非零。
- R-1236｜输入：让 cc 不留空行；期望：cc 用例失败；断言：变异体运行返回非零。
- R-1237｜输入：让空插入也补 Left；期望：空插入用例失败；断言：变异体运行返回非零。
- R-1238｜输入：删除 64 键上限；期望：溢出用例失败；断言：变异体运行返回非零。
- R-1239｜输入：让 Ctrl+f 不清 Ctrl；期望：翻页用例失败；断言：变异体运行返回非零。
- R-1240｜输入：把非目标格改成 KC_NO；期望：重识别用例失败；断言：变异体运行返回非零。
- R-1241｜输入：让 q 直接透传；期望：吞键用例失败；断言：变异体运行返回非零。
- R-1242｜输入：把层号写死在代码里；期望：配置用例失败；断言：变异体运行返回非零。
- R-1243｜输入：让影子不更新；期望：Shift+J 用例失败；断言：变异体运行返回非零。
- R-1244｜输入：让 d$ 不查影子；期望：d$ 用例失败；断言：变异体运行返回非零。
- R-1245｜输入：让橙色窗口改用 16 位计时；期望：65.5s 假橙用例失败；断言：变异体运行返回非零。
- R-1246｜输入：让 Space 长按不进入拖动；期望：拖动用例失败；断言：变异体运行返回非零。
- R-1247｜输入：让鼠标退出不释放按键；期望：残留按键用例失败；断言：变异体运行返回非零。
- R-1248｜输入：让 Esc 按下不被吞；期望：零帧用例失败；断言：变异体运行返回非零。
- R-1249｜输入：让 Esc 松开不配对吞；期望：孤儿事件用例失败；断言：变异体运行返回非零。
- R-1250｜输入：执行测试驱动流程；期望：先写失败测试再实现；断言：首次运行失败计数大于 0 且失败原因为功能缺失。
- R-1251｜输入：制造红灯；期望：不得靠故意写错断言；断言：断言期望与规格一致。
- R-1252｜输入：检查测试规则；期望：包含先红后绿、帧感知、变异门禁；断言：三项都有对应用例。
- R-1253｜输入：合并多份规则；期望：不去重保留并集；断言：合并后条数等于各份条数之和。
- R-1254｜输入：同一行为出现不同期望；期望：按规格裁决；断言：冲突条目附有裁决说明。
- R-1255｜输入：评审规则覆盖；期望：逐分支核对；断言：未覆盖分支数为 0。
- R-1256｜输入：评审发现缺一个分支；期望：判定不通过并补写；断言：评审结论为不通过。
- R-1257｜输入：补写后再评审；期望：重新核对全部分支；断言：产生新的评审结论。
- R-1258｜输入：每轮开发；期望：三个子代理独立产出同一件事；断言：产出份数为 3。
- R-1259｜输入：实现未通过测试；期望：回到实现步骤重写；断言：不进入发布步骤。
- R-1260｜输入：运行 make test；期望：全部通过；断言：失败计数为 0。
- R-1261｜输入：运行 make glue-test；期望：全部通过；断言：失败计数为 0。
- R-1262｜输入：运行矩阵测试；期望：没有新增失败；断言：NEW-FAIL 计数为 0。
- R-1263｜输入：修改行为；期望：先改文档；断言：文档变更时间早于代码变更。
- R-1264｜输入：修改规格文档；期望：先经人工确认；断言：确认记录存在后再提交。
- R-1265｜输入：规格确认后修改完成；期望：立即提交；断言：工作区无未提交改动。
- R-1266｜输入：检查键数预算；期望：每条命令键数写入断言；断言：断言中存在键数常量。
- R-1267｜输入：带计数命令；期望：键数等于单次键数乘计数；断言：断言数值等于乘积。
- R-1268｜输入：验证过程；期望：不使用 sleep 等待；断言：测试总耗时稳定。
- R-1269｜输入：测试可复现性；期望：不依赖真实时钟与随机数；断言：连续运行结果一致。
- R-1270｜输入：规则编号；期望：独立且连续；断言：编号无重复且从 R-0001 开始。

RULES: total=1270 groups=12



---

# 稿 B（1497 条）

# qmk-vim-fn 测试规则（16 层架构独立稿）

本规则集是完整、自包含的测试规则：每条有独立编号、单一输入条件、明确期望与可断言的判定点；只描述“输入 → 期望 → 断言什么”，不依赖任何外部文档或旧架构概念。

约定：宿主指被键盘控制的电脑；零帧指一个键都不发（连空报告都不发）；一帧指一份宿主报告，含修饰掩码与按键集合；影子指固件自记的物理修饰状态；glue 指把专用键码翻译成真实按键序列的执行层；计数指 glue 里记录的单数字。


## 一、宿主帧模型与断言规范（107 条）

- R-0001 一次 vim_emit_key 调用产生两帧，按下帧含该键、抬起帧无键；断言帧数为二且两帧键集合分别为该键与空集。
- R-0002 一次 vim_emit_chord 调用的按下报告只占一帧，该帧同时含修饰与键；断言不存在修饰帧与键帧的拆分且修饰掩码等于入参。
- R-0003 被吞掉的按键不产生任何宿主帧；断言该键按下与抬起前后帧计数完全不变。
- R-0004 空报告与零帧不同，空报告仍计一帧；断言显式发送空报告时帧计数加一。
- R-0005 每条宿主帧必须含修饰掩码、按键集合、注入时刻三个字段；断言读取任一帧时三字段均可取值。
- R-0006 帧序列断言必须从第一帧开始逐帧比较；断言失败信息给出首个不一致帧的序号。
- R-0007 只比较最后一帧的断言视为无效；断言每个用例检查完整帧序列。
- R-0008 每个按下帧必须存在同键抬起帧；断言整段序列中按下与抬起计数相等。
- R-0009 序列中不得出现没有对应按下的抬起帧；断言孤儿抬起帧数量为零。
- R-0010 glue 发键前必须清掉用户按着的全部物理修饰；断言宿主帧的修饰掩码不含用户按住的 Ctrl 位。
- R-0011 glue 发键后必须恢复用户修饰；断言命令结束时系统修饰状态恢复为用户原状态。
- R-0012 修饰键与普通键必须合并成同一份按下报告；断言 Ctrl+V 的按下报告只有一帧而不是两帧。
- R-0013 连续发同一键时每遍必须有完整按下与抬起；断言重复三次产生六帧且按抬交替。
- R-0014 断言必须使用符号键码而不是数值；断言源码中不存在裸十六进制键码比较。
- R-0015 断言失败必须同时打印期望帧序列与实际帧序列；断言输出同时包含两者。
- R-0016 每个失败用例必须把实际帧序列写入证据文件；断言证据文件存在且非空。
- R-0017 测试输入必须建模为物理位置、按下抬起、注入时刻三元组；断言测试驱动只接受该结构。
- R-0018 测试时钟必须由用例显式推进；断言同一用例重复运行时帧时间戳完全一致。
- R-0019 测试禁止用真实 sleep 等待；断言用例执行时间不随注入时长增长。
- R-0020 断言只检查固件发出的报告；断言不引入编辑器或宿主应用依赖。
- R-0021 层状态断言与帧断言必须分开书写；断言两类断言各有独立失败信息。
- R-0022 每个用例必须显式声明前置层与前置计数；断言前置状态由测试框架设置成功。
- R-0023 每个用例必须断言最终层与最终计数；断言结束状态与帧序列同等重要。
- R-0024 用例必须先断言帧序列再断言内部状态；断言顺序颠倒视为违规。
- R-0025 每个用例必须引用至少一条规则编号；断言用例元数据中的规则编号非空。
- R-0026 变异门禁要求关键断言在实现被破坏时必须失败；断言变异体运行结果为红。
- R-0027 零帧用例必须配一个会产生帧的对照用例；断言对照用例帧数大于零。
- R-0028 宿主帧只在调用发键接口时产生；断言读取计时器不增加帧计数。
- R-0029 层切换本身不产生宿主帧；断言切层前后帧计数不变。
- R-0030 影子更新本身不产生宿主帧；断言按下修饰只更新影子时帧计数不变。
- R-0031 消费栈压入与弹出不产生宿主帧；断言吞键路径帧计数不变。
- R-0032 断言时长必须用注入时钟差值；断言不使用系统墙上时间。
- R-0033 修饰断言必须按位掩码比较；断言不把修饰集合转成字符串比较。
- R-0034 同一帧内按键按集合语义比较；断言不要求集合内部排列顺序。
- R-0035 跨帧按键按有序语义比较；断言不把整个序列当集合比较。
- R-0036 同一帧内不得出现重复按键；断言每帧按键集合大小等于按键个数。
- R-0037 帧时间戳必须非降序；断言任意相邻两帧时间戳差值不小于零。
- R-0038 一条命令的最后一帧必须是抬起帧；断言命令结束时没有仍按下的键。
- R-0039 命令执行中途不得插入空报告；断言连续发键之间没有空帧。
- R-0040 透传路径必须让宿主收到原始键码；断言透传帧键码等于该物理键在 BASE 层的键码。
- R-0041 吞键路径必须让宿主完全收不到该键；断言吞键用例帧序列中不出现该键码。
- R-0042 部分吞部分透传的用例必须分别断言；断言被吞键无帧、被透传键有帧。
- R-0043 计数输入不得产生宿主帧；断言按一到九后帧计数不变。
- R-0044 VIM 专用键码不得泄漏给宿主；断言所有宿主帧键码都在真实 HID 键码集合内。
- R-0045 宿主帧模型必须支持六键无冲语义；断言一帧内最多六个非修饰键。
- R-0046 宿主帧模型必须表达左右修饰区别；断言左 Shift 与右 Shift 的掩码不同。
- R-0047 每条报告必须有唯一序号；断言序号从零开始连续递增。
- R-0048 断言必须区分没有发键与发了空报告；断言两种情况帧计数不同。
- R-0049 用例期望帧序列必须写成常量表；断言期望值不通过调用被测代码生成。
- R-0050 断言辅助函数不得吞掉失败；断言比较失败时向上抛出。
- R-0051 断言字符串必须包含规则编号；断言失败输出可直接定位到规则。
- R-0052 每个用例必须有唯一名称；断言名称在测试集中不重复。
- R-0053 测试集必须按规则分组组织；断言每组至少有一个用例。
- R-0054 每个用例必须能在无网络无外设环境运行；断言测试进程不打开设备节点。
- R-0055 期望帧数必须写成可计算算式；断言不使用魔数。
- R-0056 命令键数预算必须写进断言；断言三行删除的帧数等于单次帧数乘三加固定开销。
- R-0057 断言必须覆盖命令的第一帧与最后一帧；断言不只检查中间帧。
- R-0058 长命令必须断言中间无截断；断言九行删除的 Ctrl+X 恰好出现一次。
- R-0059 多动作命令必须断言动作顺序；断言 Home 出现在 Shift+Down 之前。
- R-0060 断言必须校验修饰与键的配对；断言不存在期望无 Shift 却带 Shift 的 Home 帧。
- R-0061 测试报告必须给出通过数、失败数、跳过数；断言跳过数为零才算全绿。
- R-0062 跳过的用例不算通过；断言最终判定只统计真正执行的用例。
- R-0063 断言必须与实现解耦；断言不直接读取 glue 内部静态变量，规则明确要求时除外。
- R-0064 需要读内部状态的断言必须通过公开测试钩子；断言不靠修改源码插桩。
- R-0065 读取计数不得改变计数；断言连续两次读取结果相同。
- R-0066 读取影子不得改变影子；断言读取前后掩码一致。
- R-0067 读取层状态不得触发层解析；断言读取前后 layer_state 不变。
- R-0068 用例输入事件必须按时间严格递增；断言注入器拒绝时间倒序事件。
- R-0069 同一时刻允许按下多个键；断言同时间戳事件按注入顺序处理。
- R-0070 同一物理键未抬起时不得再次按下；断言注入器拒绝重复按下。
- R-0071 未按下的键不得产生抬起事件；断言注入器拒绝孤儿抬起。
- R-0072 用例必须抬起所有按下的键；断言用例结束时按下集合为空。
- R-0073 残留按下必须让用例失败；断言残留检测在读帧之前执行。
- R-0074 帧序列断言必须允许声明前缀匹配；断言前缀匹配只用于明确标注的用例。
- R-0075 前缀匹配用例必须额外断言总帧数；断言不允许无限长序列通过前缀匹配。
- R-0076 零帧路径必须有正例与反例；断言正例帧数为零、反例大于零。
- R-0077 每个分支至少有一个正常用例和一个边界用例；断言分支覆盖表无空缺。
- R-0078 断言必须写明期望修饰掩码常量；断言不使用无修饰这种模糊描述。
- R-0079 恰好一次必须实现为计数等于一；断言不用存在性判断替代计数。
- R-0080 至少一次必须显式标注；断言默认使用精确计数。
- R-0081 报告顺序断言必须区分按下帧与抬起帧；断言不把两者合并成一个事件。
- R-0082 Shift+Enter 必须合并在同一份按下报告；断言不出现先 Shift 帧后 Enter 帧的拆分。
- R-0083 Ctrl+Shift+End 必须合并在同一份按下报告；断言该报告同时含 Ctrl 与 Shift。
- R-0084 Ctrl+X 必须合并在同一份按下报告；断言该报告只含一个非修饰键。
- R-0085 发键接口返回时帧必须已经产生；断言调用返回时帧计数已更新。
- R-0086 发键接口不得延迟到下一次扫描；断言两次扫描之间没有新增帧。
- R-0087 发键接口不得排队；断言连续调用产生的帧按调用顺序排列。
- R-0088 一条命令的帧数不得超过二百五十六个动作对应的帧数；断言超限用例被拒绝或截断。
- R-0089 达到动作上限时必须停止扩展而不是丢键错乱；断言超限后剩余帧仍完整按抬。
- R-0090 断言必须校验没有悬空修饰；断言命令结束后所有修饰位回到用户物理状态。
- R-0091 用户按住 Alt 时命令帧不得含 Alt；断言命令帧修饰掩码不含 Alt。
- R-0092 用户按住 GUI 时命令帧不得含 GUI；断言命令帧修饰掩码不含 GUI。
- R-0093 命令帧不得含用户按住的 Shift；断言大写命令帧的 Shift 只来自命令自身。
- R-0094 命令帧不得含用户按住的 Ctrl；断言 Ctrl+F 命令帧的 Ctrl 位为零。
- R-0095 断言必须校验宿主帧键码不是层键码；断言帧键码不等于任何 VIM 常量。
- R-0096 断言必须校验帧键码不是透明或空键码；断言这两类值不出现在帧里。
- R-0097 断言必须校验没有把物理位置当键码发出；断言帧键码不等于矩阵行列编码。
- R-0098 测试驱动必须支持按物理位置发送按键；断言同一位置在不同层解析出不同键码。
- R-0099 测试驱动必须支持按下与抬起使用不同层；断言松开事件仍按按下时缓存层匹配。
- R-0100 断言必须覆盖按下与抬起跨层切换的场景；断言 release 不因层变化丢失。
- R-0101 帧序列断言必须包含报告数量；断言帧数与报告数一致。
- R-0102 断言必须校验同一命令内帧时间差为零；断言不为每个动作推进时钟。
- R-0103 断言必须校验跨命令帧时间戳可区分；断言两条命令之间的帧时间戳不同。
- R-0104 断言必须校验命令不修改测试时钟；断言命令执行前后时钟读数一致。
- R-0105 每条规则至少被一个用例引用；断言覆盖报告中无孤立规则。
- R-0106 用例与规则的映射必须可机器读取；断言映射文件能被解析。
- R-0107 帧模型或断言规范的变更必须先改文档再改测试；断言提交含对应文档变更。

## 二、时间确定性（200ms / 3s / 32bit）（98 条）

- R-0108 右 Alt 按下后零毫秒不产生任何帧；断言此刻帧计数不变。
- R-0109 右 Alt 按下后一百毫秒抬起判定为短按；断言不产生 RAlt 帧且层切到 MOUSE。
- R-0110 右 Alt 按下后一百九十九毫秒抬起仍为短按；断言不产生 RAlt 帧。
- R-0111 右 Alt 按下后恰好二百毫秒抬起为长按；断言产生 RAlt 按下与抬起两帧。
- R-0112 右 Alt 按下后二百零一毫秒抬起为长按；断言不切换鼠标模式。
- R-0113 右 Alt 长按在二百毫秒到达时补发按下帧；断言该次扫描后出现 RAlt 按下帧。
- R-0114 右 Alt 长按在二百毫秒前不得提前发按下帧；断言一百九十九毫秒扫描后仍无帧。
- R-0115 右 Alt 短按切换鼠标模式只发生一次；断言连续短按两次进出各一次。
- R-0116 右 Alt 长按抬起后不切换模式；断言层保持进入前的层。
- R-0117 右 Alt 长按期间按其它键按普通 RAlt 组合处理；断言产生 RAlt 与键的合帧。
- R-0118 鼠标 Space 短按产生一次左键单击；断言按下与抬起各一帧。
- R-0119 鼠标 Space 长按二百毫秒后进入拖动；断言该时刻补发左键按下且保持按下。
- R-0120 鼠标 Space 在一百九十九毫秒抬起不进入拖动；断言只有一次完整单击。
- R-0121 鼠标 Space 在二百毫秒抬起按拖动处理；断言左键按下帧已发出且随后抬起。
- R-0122 鼠标 Space 拖动期间移动指针不松开左键；断言左键按下状态持续。
- R-0123 Fn 加 Esc 按住二千九百九十九毫秒不触发 EEPROM reset；断言 reset 计数为零。
- R-0124 Fn 加 Esc 按住恰好三千毫秒触发 EEPROM reset；断言 reset 计数为一。
- R-0125 Fn 加 Esc 按住三千零一毫秒触发且只触发一次；断言 reset 计数为一。
- R-0126 Fn 加 Esc 在三千毫秒前松开不触发；断言 reset 计数为零。
- R-0127 Fn 加 Esc 触发后继续按住不重复触发；断言 reset 计数仍为一。
- R-0128 Esc 宽限期窗口长度恰好三千毫秒；断言二千九百九十九毫秒内再按仍发真 Esc。
- R-0129 Esc 宽限期在三千毫秒整过期；断言三千毫秒时按 Esc 走 Insert 规则回 Normal。
- R-0130 Esc 宽限期在三千零一毫秒已过期；断言不残留窗口状态。
- R-0131 宽限期起点为 Normal 空闲 Esc 的判定完成时刻；断言以该 release 时刻加三千毫秒计算过期。
- R-0132 宽限期内再按 Esc 后窗口重置；断言新过期时刻为第二次 release 加三千毫秒。
- R-0133 宽限期内第二次 Esc 仍发真 Esc；断言宿主收到一个 Esc 帧对。
- R-0134 宽限期内第二次 Esc 不切换模式；断言层仍为 BASE。
- R-0135 宽限期过期后按 Esc 回到 Normal；断言层切到 NORMAL 且零帧。
- R-0136 宽限期内的 Esc 判定仍看按下到抬起时长；断言二百五十毫秒长按走 Normal 分支。
- R-0137 Insert 宽限窗口内短于二百毫秒发真 Esc；断言宿主收到 Esc 且层保持 BASE。
- R-0138 Insert 宽限窗口内恰好二百毫秒走长按分支；断言层切到 NORMAL 且零帧。
- R-0139 Insert 宽限窗口内一百九十九毫秒走短按分支；断言宿主收到 Esc。
- R-0140 Insert 宽限窗口内二百零一毫秒走长按分支；断言清空窗口。
- R-0141 Insert 宽限窗口外任意时长都切 Normal；断言零毫秒与五千毫秒结果相同。
- R-0142 Esc 判定只使用 press 与 release 两个时刻；断言中间注入其它按键不改变结果。
- R-0143 Esc 按住期间按其它键不取消判定；断言 release 仍按原 press 时刻计算时长。
- R-0144 Esc press 与 release 之间关闭 vim 则丢弃判定；断言 release 被吞且无帧。
- R-0145 关闭 vim 后 Esc release 不得切换模式；断言层保持 BASE。
- R-0146 三十二位计时器在六五五三五毫秒处不回绕；断言该差值为六五五三五。
- R-0147 三十二位计时器在六五五三六毫秒处不回绕；断言该差值计算正确且窗口仍过期。
- R-0148 三十二位计时器在六五五三七毫秒处不回绕；断言差值等于六五五三七而不是一。
- R-0149 三十二位计时器在二的三十二次方减一毫秒处不回绕；断言差值计算无溢出。
- R-0150 三十二位计时器跨二的三十二次方回绕后仍正确；断言回绕后的窗口判定与回绕前一致。
- R-0151 三秒窗口在六五五三六毫秒回绕点不得复活；断言回绕后按 Esc 不回宽限分支。
- R-0152 二百毫秒判定在六五五三六毫秒回绕点不得误判；断言右 Alt 短按仍为短按。
- R-0153 计时比较必须用无符号减法；断言不使用有符号差值比较。
- R-0154 计时读取必须使用三十二位接口；断言代码中不出现十六位 timer_read。
- R-0155 计时差值必须使用三十二位接口；断言代码中不出现十六位 timer_elapsed。
- R-0156 窗口状态必须保存三十二位时间戳；断言结构体字段宽度为三十二位。
- R-0157 窗口过期判断必须包含等号边界；断言三千毫秒整判为过期。
- R-0158 长按判断必须包含等号边界；断言二百毫秒整判为长按。
- R-0159 短按判断必须是严格小于；断言一百九十九毫秒判为短按。
- R-0160 注入时钟必须能设置为任意三十二位值；断言可从零与接近回绕值开始。
- R-0161 注入时钟推进必须只影响后续事件；断言已发生事件的时长不变。
- R-0162 同一用例内时钟只能前进；断言注入器拒绝回退时钟。
- R-0163 时钟回绕用例必须显式记录起点；断言用例元数据含起始时间戳。
- R-0164 时钟精度必须为毫秒；断言一毫秒差异可被区分。
- R-0165 时长计算不得使用浮点；断言断言代码中无浮点比较。
- R-0166 时长断言必须写成整数毫秒；断言期望值为二百或三千的整数。
- R-0167 按住六万毫秒不改变结果；断言六十秒后松开仍按长按处理。
- R-0168 按住一小时不溢出；断言三千六百万毫秒的差值仍正确。
- R-0169 按住跨多个六五五三六毫秒周期仍正确；断言二十万毫秒的差值为二十万。
- R-0170 宽限期窗口最多只有一个；断言不存在两个并行窗口。
- R-0171 开启新窗口必须覆盖旧窗口；断言旧过期时刻被替换。
- R-0172 关闭 vim 必须清除窗口；断言窗口时间戳归零。
- R-0173 清除窗口不得产生帧；断言清窗前后帧计数不变。
- R-0174 窗口状态不得影响 Insert 以外的模式；断言 Normal 按 Esc 不读窗口。
- R-0175 窗口状态不得影响 Visual 的 Esc；断言 Visual 按 Esc 补一个 Esc 而不看窗口。
- R-0176 窗口状态不得影响操作符层 Esc；断言操作符层 Esc 原样透传。
- R-0177 二百毫秒判定不得影响普通键时序；断言普通键按下立即产生帧。
- R-0178 二百毫秒判定只对右 Alt 与鼠标 Space 生效；断言左 Alt 按下立即发帧。
- R-0179 二百毫秒判定只对鼠标模式内的 Space 生效；断言 BASE 层 Space 立即发帧。
- R-0180 鼠标模式退出必须清除二百毫秒计时状态；断言退出后右 Alt 立即按普通修饰处理。
- R-0181 鼠标模式退出必须清除拖动状态；断言退出后不存在按下的左键。
- R-0182 鼠标模式退出必须清除滚轮状态；断言退出后滚轮无残留。
- R-0183 时间判定不得依赖按键顺序以外的状态；断言同一时刻序列结果确定。
- R-0184 两个键在同一毫秒按下必须按注入顺序处理；断言处理顺序与注入顺序一致。
- R-0185 同一毫秒的 press 与 release 时长为零；断言零时长按短按处理。
- R-0186 零时长 Esc 在 Insert 宽限窗口内发真 Esc；断言宿主收到 Esc。
- R-0187 零时长 Esc 在 Normal 空闲发真 Esc 并开窗；断言窗口起点为该时刻。
- R-0188 计时器初始化前不得读取；断言启动阶段窗口状态为零。
- R-0189 开机时不得开启宽限窗口；断言开机后第一次 Insert 按 Esc 走普通切换。
- R-0190 开机时橙灯不得点亮；断言开机后颜色为绿。
- R-0191 vim 开启时必须重置计时状态；断言开启瞬间窗口为零且无长按挂起。
- R-0192 vim 关闭时必须重置计时状态；断言关闭瞬间无挂起判定。
- R-0193 层切换不得重置宽限窗口；断言切到 Visual 再回 Normal 窗口仍有效。
- R-0194 计数输入不得重置宽限窗口；断言宽限期内按数字后仍发真 Esc。
- R-0195 命令执行不得重置宽限窗口；断言宽限期内执行命令后窗口仍按原时刻过期。
- R-0196 断言必须记录每次窗口开启与过期；断言证据中含时间轴事件。
- R-0197 断言必须验证窗口过期只发生一次；断言过期事件计数为一。
- R-0198 断言必须验证长按补发只发生一次；断言多次扫描不重复发按下。
- R-0199 断言必须验证短按释放不补发按下；断言短按路径无 RAlt 帧。
- R-0200 断言必须验证长按释放发抬起；断言长按抬起帧存在且只有一帧。
- R-0201 断言必须验证短按不产生按下帧却产生层切换；断言层变化与帧变化分离。
- R-0202 断言必须验证扫描周期可配置且结果一致；断言十毫秒与五十毫秒周期结果相同。
- R-0203 断言必须验证扫描延迟不改变边界归属；断言二百一十毫秒才发现超时仍按二百毫秒判定。
- R-0204 断言必须验证时钟源单调；断言两次读取差值非负。
- R-0205 时间相关规则变更必须先更新本节再改测试；断言测试提交含对应规则修订。

## 三、16 层与触发方式（183 条）

- R-0206 固件必须定义恰好十六个模式层枚举；断言枚举数量为十六且无重复值。
- R-0207 十六层名称必须是 BASE、NORMAL、VISUAL、VISUAL_LINE、MOUSE、FN、NORMAL_SHIFT、VISUAL_SHIFT、NORMAL_CTRL、CAPS_HOLD、G、D_OP、C_OP、Y_OP、INDENT、Z_OP；断言名称集合完全相等。
- R-0208 层号必须来自 vim_cfg 字段而不是硬编码；断言修改配置后每层实际生效编号随之改变。
- R-0209 vim_cfg 中十六个层号字段必须两两不同；断言启动检查在重复时失败。
- R-0210 十六个层号必须都在零到十五之间；断言越界配置启动失败。
- R-0211 LM 使用的层号必须不超过十五；断言 NORMAL_SHIFT、VISUAL_SHIFT、NORMAL_CTRL、CAPS_HOLD 四个字段均不超过十五。
- R-0212 总层数不得超过十六；断言配置十七层时编译或启动失败。
- R-0213 BASE 层必须由配置指定且默认为零；断言开机后 layer_state 只有 BASE 位。
- R-0214 开机后 vim 必须关闭；断言启动后模式为 Insert 且颜色为红。
- R-0215 vim 开启后必须从 Insert 起；断言开启后 layer_state 为 BASE。
- R-0216 NORMAL 层必须由 TO 进入；断言按 Esc 后 layer_state 只有 NORMAL 位。
- R-0217 TO 必须清掉所有层位再设目标；断言切层后旧层位为零。
- R-0218 两个模式层不得同时置位；断言任意时刻模式层位数不超过一。
- R-0219 修饰层必须用 LM 叠加；断言 NORMAL 下按左 Shift 后 NORMAL 与 NORMAL_SHIFT 同时置位。
- R-0220 修饰层松开必须自动回退；断言松开左 Shift 后只剩 NORMAL 位。
- R-0221 修饰层不得用 TO 进入；断言按 Shift 不清除 NORMAL 位。
- R-0222 VISUAL 必须由 VIM_V 进入且先预选一字符；断言按 v 后先出现 Shift+右方向键帧再切层。
- R-0223 VISUAL_LINE 必须由 VIM_VLINE 进入且先选整行；断言按 V 后先出现 Home 与 Shift+End 帧再切层。
- R-0224 MOUSE 必须由右 Alt 短按或 TO 进入；断言短按后 layer_state 只有 MOUSE 位。
- R-0225 MOUSE 退出必须回到进入前记录的层；断言从 NORMAL 进入再退出回 NORMAL。
- R-0226 FN 必须由按住 Fn 键进入；断言按住 Fn 后 FN 层位置位。
- R-0227 FN 层必须优先于 vim；断言 Fn 按住期间按 d 不进入 D_OP。
- R-0228 Fn 按住期间 vim 不得执行 TO；断言层状态只含 FN 或 FN 叠加 BASE。
- R-0229 松开 Fn 后必须恢复正常 vim 行为；断言松开后按 d 进入 D_OP。
- R-0230 G 层必须由 g 进入且只有一层；断言进入后 layer_state 只有 G 位。
- R-0231 G 层必须按当前模式分支；断言 NORMAL 下 g 后 g 发 Ctrl+Home。
- R-0232 G 层在 VISUAL 下 g 后 g 发 Ctrl+Shift+Home；断言帧为扩选到文档首。
- R-0233 G 层在 VISUAL_LINE 下 g 后 g 发 Ctrl+Shift+Home；断言帧为整行扩选。
- R-0234 G 层非 g 键必须回原模式并重新识别；断言 g 后按 w 回 NORMAL 并执行 w 的语义。
- R-0235 G 层 Esc 必须回原模式且不消费；断言 Esc 继续按该模式 Esc 规则处理。
- R-0236 G 层回退不得有超时；断言等待十秒后按 g 仍执行 gg。
- R-0237 D_OP 必须由 NORMAL 的 d 进入；断言按 d 后 layer_state 只有 D_OP 位。
- R-0238 C_OP 必须由 NORMAL 的 c 进入；断言按 c 后 layer_state 只有 C_OP 位。
- R-0239 Y_OP 必须由 NORMAL 的 y 进入；断言按 y 后 layer_state 只有 Y_OP 位。
- R-0240 INDENT 必须由 NORMAL_SHIFT 的右尖括号或左尖括号进入；断言 Shift+句点后进入 INDENT 并记录方向。
- R-0241 Z_OP 必须由 NORMAL_SHIFT 的 Z 进入；断言 Shift+z 后 layer_state 只有 Z_OP 位。
- R-0242 CAPS_HOLD 必须由按住 Caps 进入；断言按住 Caps 后 CAPS_HOLD 位与真实左 Ctrl 同时生效。
- R-0243 CAPS_HOLD 必须用 LM 且带左 Ctrl 修饰；断言按住 Caps 的帧含左 Ctrl 位。
- R-0244 每个模式层必须能从其进入键到达；断言十六层可达性表中无孤立层。
- R-0245 每个模式层必须有明确回退路径；断言十六层回退表中无缺失项。
- R-0246 NORMAL 层必须能由 BASE 的 Esc 进入；断言从 Insert 按 Esc 后到 NORMAL。
- R-0247 NORMAL 必须能由 VISUAL 的 Esc 进入；断言 Visual 按 Esc 后到 NORMAL。
- R-0248 NORMAL 必须能由操作符层 Esc 进入；断言 D_OP 按 Esc 后到 NORMAL。
- R-0249 BASE 必须能由 NORMAL 空闲 Esc 进入；断言 Normal 按 Esc 后到 BASE。
- R-0250 BASE 必须能由 i、a、o、I、A、O 进入；断言六个入口都切到 BASE。
- R-0251 BASE 必须能由 c、s、C、S、cc 进入；断言修改类命令结束后到 BASE。
- R-0252 MOUSE 必须能由任意模式进入并回原模式；断言从 VISUAL 进入鼠标退出后回 VISUAL。
- R-0253 Fn 按住期间不得发生 TO；断言执行命令不丢 FN 位。
- R-0254 修饰层必须能叠在任意模式层上；断言 VISUAL 下按 Shift 进入 VISUAL_SHIFT。
- R-0255 修饰层叠加不得改变模式层身份；断言 VISUAL_SHIFT 激活时 VISUAL 位仍在。
- R-0256 层切换必须丢弃未完成的操作符；断言 d 后切模式再按 w 不执行 dw。
- R-0257 层切换必须丢弃未完成的前缀；断言 g 后切模式再按 g 不执行 gg。
- R-0258 进入操作符层必须保留计数；断言按三再按 d 后计数仍为三。
- R-0259 切到 NORMAL、VISUAL、VISUAL_LINE、MOUSE 必须清计数；断言切层后计数为零。
- R-0260 Esc 必须清计数；断言按三再按 Esc 后计数为零。
- R-0261 vim 关闭必须清计数；断言关闭后计数为零。
- R-0262 命令执行完必须清计数；断言三 j 执行后计数归零。
- R-0263 切层不得产生宿主帧；断言 TO 前后帧计数不变。
- R-0264 LM 进入不得额外产生宿主帧；断言按左 Shift 只产生真实修饰帧。
- R-0265 LM 的真实修饰必须发给宿主；断言 NORMAL 下按住左 Shift 产生 Shift 帧。
- R-0266 NORMAL_SHIFT 只能由左 Shift 触发；断言右 Shift 不置位该层。
- R-0267 VISUAL_SHIFT 只能由左 Shift 触发；断言右 Shift 在 VISUAL 不置位该层。
- R-0268 CAPS_HOLD 只能由 Caps 触发；断言左 Ctrl 不置位该层。
- R-0269 NORMAL_CTRL 只能由左 Ctrl 触发；断言 Caps 不置位该层。
- R-0270 左 Ctrl 在 NORMAL 下必须进入 NORMAL_CTRL；断言按下后该层位置位。
- R-0271 左 Ctrl 在 VISUAL 下不得进入 NORMAL_CTRL；断言 VISUAL 按 Ctrl 不置位该层。
- R-0272 右 Ctrl 不得进入 NORMAL_CTRL；断言右 Ctrl 按 f 不发 PageDown。
- R-0273 需要 Shift 的字符只在对应 SHIFT 层映射；断言 NORMAL 层四与六位不是美元与尖号。
- R-0274 NORMAL 层四与六位必须是计数；断言按四与六分别记录计数四与六。
- R-0275 NORMAL_SHIFT 层四与六位必须是美元与尖号；断言 Shift+四与 Shift+六发 End 与 Home。
- R-0276 非 SHIFT 层不得漏出 Shift 字符；断言 NORMAL 按 Shift+四不产生字符四帧。
- R-0277 计数与符号不得共用物理位置；断言同层同位只有一个映射。
- R-0278 NORMAL 层必须在 z、句点、逗号、j、s、v、g 位置只映射 vim 语义；断言这些位置不产生原字符帧。
- R-0279 NORMAL_SHIFT 必须把一、二、三、五、七、八、九、零写空键码；断言这些位置吞掉。
- R-0280 VISUAL_SHIFT 必须把一到九与零写空键码；断言 Shift 加数字在 VISUAL 无帧。
- R-0281 NORMAL_CTRL 未定义键必须显式写 BASE 值；断言 Ctrl+C 发 Ctrl+C 而不是被空键码挡住。
- R-0282 NORMAL_CTRL 不得用透明键码作为透传实现；断言层表中该层无透明项。
- R-0283 CAPS_HOLD 字母与数字位必须显式写 BASE 值；断言 Caps+C 发 Ctrl+C。
- R-0284 CAPS_HOLD 不得留空键位；断言 Caps 加字母全部可透传。
- R-0285 层表必须覆盖全部物理键位；断言每层键位数等于键盘矩阵键数。
- R-0286 层表不得含越界键码；断言所有键码在三十二位无符号范围内且非保留值。
- R-0287 层表不得含执行表之外的专用键码；断言专用键码集合是执行表键码集合的子集。
- R-0288 层映射不得直接发多键序列；断言层表值全是单键码。
- R-0289 层映射不得含宏动作；断言层表中无宏类型项。
- R-0290 层映射不得含延时；断言层表中无等待类动作。
- R-0291 TO 目标必须是模式层；断言配置检查拒绝 TO 到修饰层。
- R-0292 LM 目标必须是修饰层；断言配置检查拒绝 LM 到模式层。
- R-0293 G 层必须是单层且按模式分支；断言层枚举中只有一个 G。
- R-0294 不得存在 NORMAL_G、VISUAL_G、VISUAL_LINE_G 三个独立层；断言枚举里没有这三个名字。
- R-0295 不得存在 VISUAL_LINE_SHIFT 层；断言行选的 Shift 由 VISUAL_SHIFT 与影子共同处理。
- R-0296 行选下的 Shift 符号必须由影子判断；断言行选下 Shift+四不发字符帧。
- R-0297 层总数必须可被静态断言验证；断言编译期存在层数检查。
- R-0298 修改任一层号后全套规则仍应通过；断言参数化测试对两组不同层号配置都运行。
- R-0299 两组配置必须覆盖层号零与十五；断言其中一组把某层设为十五。
- R-0300 层号十五的 LM 必须正常工作；断言该 LM 能进层并回退。
- R-0301 层号零的 BASE 必须正常工作；断言 BASE 为零时打字正常。
- R-0302 层号非连续配置必须正常工作；断言层号零、二、五、九、十五的配置通过。
- R-0303 层号乱序配置必须正常工作；断言层号与枚举顺序无关。
- R-0304 层号重复必须在启动时被发现；断言重复配置触发断言失败。
- R-0305 层号越界必须在编译期或启动时被发现；断言配置十六时失败。
- R-0306 层状态必须是十六位；断言 layer_state_t 的宽度为十六。
- R-0307 不得启用三十二位层状态宏；断言编译配置中该宏未定义。
- R-0308 层状态读取必须用位操作；断言不使用数组下标存模式。
- R-0309 模式层必须用层移动语义；断言切层后只有目标位。
- R-0310 修饰层必须用层开关语义；断言修饰层不改变模式层位。
- R-0311 层叠加顺序必须确定；断言同一组按键产生相同 layer_state。
- R-0312 层解析必须按最高活动层；断言修饰层键码优先于模式层。
- R-0313 修饰层未显式定义的键必须回落到模式层；断言 NORMAL_SHIFT 的 Esc 位按 NORMAL 的 Esc 判定处理。
- R-0314 修饰层显式空键码必须吞掉而不是回落；断言 NORMAL_SHIFT 白名单外字母无帧。
- R-0315 修饰层显式 BASE 值必须发 BASE 键；断言 NORMAL_CTRL 的 c 发 c。
- R-0316 模式层空键码必须吞掉；断言 NORMAL 的 q 无帧。
- R-0317 模式层未定义键必须透传；断言 NORMAL 的 F5 透传。
- R-0318 透传键不得经过 glue；断言 F5 帧直接由键盘固件发出。
- R-0319 吞掉键必须进消费栈；断言 NORMAL 的 q 抬起被吞。
- R-0320 透传键不得进消费栈；断言 F5 抬起正常发出。
- R-0321 层切换后消费栈仍按物理位置匹配；断言跨层松开不产生孤儿帧。
- R-0322 层切换不得清空消费栈；断言切换后旧按下仍能配对。
- R-0323 层切换不得改变已按下键的解析；断言松开用按下时缓存层。
- R-0324 不得开启严格层释放宏；断言编译配置中该宏未定义。
- R-0325 不得使用不缓存的按键处理接口；断言源码中无该调用。
- R-0326 消费栈深度必须为八；断言同时吞八个键后第九个不再压入。
- R-0327 消费栈满时必须放行而不是挤掉旧项；断言第九个键的松开正常发出。
- R-0328 消费栈必须后进先出；断言乱序松开时按栈顶匹配。
- R-0329 消费栈必须按物理位置匹配；断言同键码不同位置不互相抵消。
- R-0330 层键码必须唯一；断言不存在两个层使用同一专用键码表示不同语义。
- R-0331 同一专用键码在不同层出现必须语义相同；断言美元键码在两个 SHIFT 层都表示行尾。
- R-0332 同一语义在不同模式必须用不同键码；断言可视移动用可视专用键码而不是方向键。
- R-0333 可视移动不得用静态层映射；断言 VISUAL 层 h 位是可视专用键码。
- R-0334 可视移动键码必须能被计数重复；断言三 l 产生三次 Shift+右方向键。
- R-0335 层映射必须能表达按住连续移动；断言 NORMAL 的 h 位是原生左方向键。
- R-0336 NORMAL 的 h、j、k、l 必须是原生方向键；断言层表值为左、下、上、右。
- R-0337 glue 必须把原生方向键归一化为专用移动键码；断言收到原生左方向键等价于专用 h。
- R-0338 归一化不得影响透传；断言 BASE 的方向键仍原样发出。
- R-0339 归一化不得作用于 x 与 X；断言删除字符专用键码不来自原生 Delete 归一化。
- R-0340 操作符层必须同时接受原键与方向键；断言 dl 与 d 加右方向键都产生同一目标。
- R-0341 操作符层方向键归一化必须在层解析后执行；断言 D_OP 收到原生右方向键映射为操作符删字符。
- R-0342 层表必须为每个操作符目标提供专用键码；断言 D_OP 的十个目标各有唯一键码。
- R-0343 C_OP 与 D_OP 目标位置必须一致；断言同一物理位置在两层的动作目标相同。
- R-0344 Y_OP 与 D_OP 目标位置必须一致；断言同一物理位置在两层的动作目标相同。
- R-0345 INDENT 层目标位置必须与操作符层一致；断言 w、b、e、j、k 位置相同。
- R-0346 Z_OP 只接受 Z；断言 Z_OP 内其它字母回 NORMAL。
- R-0347 Z_OP 的 Z 必须映射保存专用键码；断言按 Z 后执行 Ctrl+S。
- R-0348 前缀层必须只接受前缀键；断言 G 层内非 g 键回退。
- R-0349 前缀层必须支持 Esc 退出；断言 G 层 Esc 回 NORMAL。
- R-0350 前缀层退出必须重新识别触发键；断言 g 后按 x 执行删除字符语义。
- R-0351 前缀层退出不得吞掉触发键；断言 g 后按 F5 透传 F5。
- R-0352 操作符层退出必须重新识别触发键；断言 d 后按 x 执行删除字符。
- R-0353 操作符层退出不得执行半条命令；断言 d 后按 x 只删一个字符。
- R-0354 操作符层 Esc 必须原样发送；断言 d 后 Esc 宿主收到一次 Esc。
- R-0355 可视层退出必须补一个 Esc；断言 Visual 按 Esc 宿主收到一个 Esc 帧对。
- R-0356 可视动作后退回必须确定；断言 y 后回 NORMAL、c 后到 BASE。
- R-0357 鼠标退出必须重新识别触发键；断言鼠标内按 a 退出后插入 a。
- R-0358 鼠标退出必须松开所有鼠标状态；断言退出帧后无按下的鼠标键。
- R-0359 Fn 层键位不得经过 vim 执行表；断言 Fn+一 发 F1 而不是计数一。
- R-0360 Fn 层修饰键必须吞掉；断言 Fn 加左 Shift 不产生 Shift 帧。
- R-0361 Fn 层自身释放必须放行；断言松开 Fn 后层关闭。
- R-0362 Fn 层按住切层键必须放行；断言 Fn 加切层键不导致层卡住。
- R-0363 Fn 层未定义键必须吞掉；断言 Fn+q 无帧。
- R-0364 Fn 层不得触发 vim 的 Esc 判定；断言 Fn+Esc 短按无帧。
- R-0365 Fn+Esc 长按必须触发 EEPROM reset；断言三秒后 reset 计数为一。
- R-0366 Fn+Caps 必须触发 vim 开关；断言按一次开启再按一次关闭。
- R-0367 vim 开关不得产生宿主帧；断言开关前后帧计数不变。
- R-0368 vim 开关开启必须切到 BASE；断言开启后 layer_state 为 BASE。
- R-0369 vim 开关关闭必须切回 BASE 并清计数；断言关闭后计数为零。
- R-0370 vim 开关关闭必须禁用所有专用键码；断言关闭后按 d 发字符 d。
- R-0371 层配置必须集中在一个头文件；断言十六个字段都在 vim_cfg 结构体中。
- R-0372 层配置必须两两不同且可校验；断言未初始化或重复配置无法通过构建。
- R-0373 层配置必须可在测试中替换；断言测试能注入自定义配置。
- R-0374 层配置替换后不得改变行为语义；断言两组配置的帧序列相同。
- R-0375 十六层清单必须与执行表键码清单交叉校验；断言每层用到的键码都在执行表中登记。
- R-0376 Fn 层数字零键必须发 F10；断言 Fn+零 产生 F10 帧。
- R-0377 Fn 层减号必须发 F11；断言 Fn+减号 产生 F11 帧。
- R-0378 Fn 层等号必须发 F12；断言 Fn+等号 产生 F12 帧。
- R-0379 Fn 层左方向键必须发音量减；断言 Fn+左 产生音量减帧。
- R-0380 Fn 层右方向键必须发音量加；断言 Fn+右 产生音量加帧。
- R-0381 Fn 层上方向键必须发亮度加；断言 Fn+上 产生亮度加帧。
- R-0382 Fn 层下方向键必须发亮度减；断言 Fn+下 产生亮度减帧。
- R-0383 Fn 层空格必须发电量查询；断言 Fn+空格 产生电量键帧。
- R-0384 Fn 层 Q、W、E、R 必须分别发蓝牙一、蓝牙二、蓝牙三、二点四 G；断言四个厂商键各一帧。
- R-0385 Fn 层 L 必须发休眠；断言 Fn+L 产生休眠键帧。
- R-0386 Fn 层 T 必须切换到有线模式；断言 Fn+T 产生厂商有线切换帧。
- R-0387 固件不得含通用多键状态机；断言操作符与前缀行为只由当前层与执行表表达。
- R-0388 glue 只允许一个计数变量与一个 dgg 首击标志；断言不存在操作符待决队列或通用状态枚举。

## 四、NORMAL 层（144 条）

- R-0389 NORMAL 层 h 位映射原生左方向键；断言按 h 产生左方向键帧。
- R-0390 NORMAL 层 j 位映射原生下方向键；断言按 j 产生下方向键帧。
- R-0391 NORMAL 层 k 位映射原生上方向键；断言按 k 产生上方向键帧。
- R-0392 NORMAL 层 l 位映射原生右方向键；断言按 l 产生右方向键帧。
- R-0393 按住 h 必须连续移动；断言按住五百毫秒宿主收到多次左方向键重复。
- R-0394 NORMAL 层零位映射 Home；断言按零产生 Home 帧。
- R-0395 NORMAL 层四位映射计数四；断言按四只记计数不发帧。
- R-0396 NORMAL 层六位映射计数六；断言按六只记计数不发帧。
- R-0397 NORMAL 层一、二、三、五、七、八、九位映射计数；断言各键只记计数。
- R-0398 NORMAL 层 x 位映射删除字符专用键码；断言按 x 产生 Delete 帧对。
- R-0399 NORMAL 层不得存在大写 X 位；断言 Shift+x 走大写删除专用键码。
- R-0400 NORMAL 层 i 位映射插入行首专用键码；断言按 i 发 Home 后切 BASE。
- R-0401 NORMAL 层 a 位映射插入行尾专用键码；断言按 a 发 End 后切 BASE。
- R-0402 NORMAL 层 o 位映射下方开行专用键码；断言按 o 发 Home、Shift+Enter、Up 后切 BASE。
- R-0403 NORMAL 层 p 位映射粘贴专用键码；断言按 p 发 Ctrl+V。
- R-0404 NORMAL 层不得存在大写 P 位；断言 Shift+p 走大写粘贴专用键码。
- R-0405 NORMAL 层 u 位映射撤销专用键码；断言按 u 发 Ctrl+Z。
- R-0406 NORMAL 层 s 位映射改字符专用键码；断言按 s 发 Shift+右方向键与 Ctrl+X 后切 BASE。
- R-0407 NORMAL 层 w 位映射前进词专用键码；断言按 w 发 Ctrl+右方向键。
- R-0408 NORMAL 层 b 位映射后退词专用键码；断言按 b 发 Ctrl+左方向键。
- R-0409 NORMAL 层 e 位映射词尾专用键码；断言按 e 发 Ctrl+右方向键。
- R-0410 NORMAL 层 v 位映射进入字符选专用键码；断言按 v 先发 Shift+右方向键再切 VISUAL。
- R-0411 NORMAL 层 g 位映射 TO 到 G 层；断言按 g 后 layer_state 为 G。
- R-0412 NORMAL 层 d 位映射 TO 到 D_OP；断言按 d 后 layer_state 为 D_OP。
- R-0413 NORMAL 层 c 位映射 TO 到 C_OP；断言按 c 后 layer_state 为 C_OP。
- R-0414 NORMAL 层 y 位映射 TO 到 Y_OP；断言按 y 后 layer_state 为 Y_OP。
- R-0415 NORMAL 层 q 位必须为空键码；断言按 q 宿主零帧。
- R-0416 NORMAL 层 r 位必须为空键码；断言按 r 宿主零帧。
- R-0417 NORMAL 层 t 位必须为空键码；断言按 t 宿主零帧。
- R-0418 NORMAL 层 m 位必须为空键码；断言按 m 宿主零帧。
- R-0419 NORMAL 层 f 位必须为空键码；断言按 f 宿主零帧。
- R-0420 NORMAL 层 z 位必须为空键码；断言按 z 宿主零帧。
- R-0421 NORMAL 层句点位必须为空键码；断言按句点宿主零帧。
- R-0422 NORMAL 层逗号位必须为空键码；断言按逗号宿主零帧。
- R-0423 NORMAL 层 j 位不得产生字符 j；断言整段序列无字符 j 帧。
- R-0424 NORMAL 层 s 位不得产生字符 s；断言按 s 只产生命令帧。
- R-0425 NORMAL 层 v 位不得产生字符 v；断言按 v 无字符 v 帧。
- R-0426 NORMAL 层 d 位不得产生字符 d；断言按 d 无字符 d 帧。
- R-0427 NORMAL 层未列字母一律吞掉；断言未列字母全部零帧。
- R-0428 NORMAL 层未列符号一律吞掉；断言分号、引号、方括号、反斜杠全部零帧。
- R-0429 NORMAL 层 Backspace 映射左移；断言按退格产生左方向键帧。
- R-0430 NORMAL 层 Space 映射右移；断言按空格产生右方向键帧。
- R-0431 NORMAL 层减号映射上一行行首；断言按减号产生上方向键与 Home 帧。
- R-0432 NORMAL 层斜杠映射 Ctrl+F；断言按斜杠产生 Ctrl+F 帧对。
- R-0433 NORMAL 层 Enter 必须透传；断言按回车宿主收到回车。
- R-0434 NORMAL 层 Tab 必须透传；断言按 Tab 宿主收到 Tab。
- R-0435 NORMAL 层 F5 必须透传；断言按 F5 宿主收到 F5。
- R-0436 NORMAL 层音量键必须透传；断言按音量加宿主收到音量加。
- R-0437 NORMAL 层左 Shift 必须进入 NORMAL_SHIFT；断言按左 Shift 后该层位置位。
- R-0438 NORMAL 层左 Shift 本身必须发给宿主；断言按住期间宿主帧含 Shift。
- R-0439 NORMAL 层右 Shift 不得进入 NORMAL_SHIFT；断言右 Shift 按下后层状态不含该层。
- R-0440 NORMAL 层左 Ctrl 必须进入 NORMAL_CTRL；断言按左 Ctrl 后该层位置位。
- R-0441 NORMAL 层右 Ctrl 不得进入 NORMAL_CTRL；断言右 Ctrl+f 不发 PageDown。
- R-0442 NORMAL 层 Alt 按下不得进入专用层；断言按住 Alt 后 layer_state 仍只有 NORMAL。
- R-0443 NORMAL 层按住 Alt 时字母必须发 BASE 值；断言 Alt+c 发 Alt+c。
- R-0444 NORMAL 层按住 Alt 时 h 必须仍发方向键；断言 Alt+h 发 Alt+左方向键。
- R-0445 NORMAL 层按住 GUI 时字母必须发 BASE 值；断言 GUI+c 发 GUI+c。
- R-0446 NORMAL 层按住 GUI 时 h 必须仍发方向键；断言 GUI+h 发 GUI+左方向键。
- R-0447 NORMAL 层按住 Alt 时数字必须发 BASE 值；断言 Alt+三 发 Alt+三且计数为零。
- R-0448 NORMAL 层按住 Alt 时 x 必须发 BASE 值；断言 Alt+x 发 Alt+x 且不产生 Delete 帧。
- R-0449 NORMAL 层按住 Alt 时 d 必须发 BASE 值；断言 Alt+d 发 Alt+d 且层仍为 NORMAL。
- R-0450 NORMAL 层按住 Alt 时符号必须发 BASE 值；断言 Alt+斜杠 发 Alt+斜杠。
- R-0451 NORMAL 层按住 GUI 时方向键必须仍带 GUI；断言 GUI+j 发 GUI+下方向键。
- R-0452 NORMAL 层 Alt 单独按下不得发送；断言 Alt 按下后无帧。
- R-0453 NORMAL 层 Alt 松开不得有残留；断言松开后下一帧无 Alt 位。
- R-0454 NORMAL 层 Esc 必须走 Esc 判定；断言按 Esc 发真 Esc 并切 BASE。
- R-0455 NORMAL 层 Esc 判定不得产生额外帧；断言只产生一个 Esc 帧对。
- R-0456 NORMAL 层 Esc 必须开启三秒窗口；断言窗口时间戳非零。
- R-0457 NORMAL 层 Esc 后颜色必须转橙；断言状态色为橙。
- R-0458 NORMAL 层窗口过期后颜色必须转绿；断言三秒后状态色为绿。
- R-0459 NORMAL 层无计数时黄灯不得亮；断言颜色为蓝。
- R-0460 NORMAL 层有计数时黄灯必须亮；断言按三后颜色为黄。
- R-0461 NORMAL 层计数被命令消费后黄灯必须灭；断言三 j 后颜色回蓝。
- R-0462 NORMAL 层计数被 Esc 清除后黄灯必须灭；断言三后 Esc 颜色回蓝。
- R-0463 NORMAL 层不得产生多键待决状态；断言按三后待决标志为假。
- R-0464 NORMAL 层数字后按数字必须覆盖；断言三后按五得计数五。
- R-0465 NORMAL 层数字后按零必须得 Home 且清计数；断言三后按零发 Home 且计数为零。
- R-0466 NORMAL 层数字后按 G 必须丢计数；断言三后按 G 只到文档末一次。
- R-0467 NORMAL 层数字后按 gg 必须丢计数；断言三后按 gg 只到文档首一次。
- R-0468 NORMAL 层数字后按 ZZ 必须丢计数；断言三后按 Z 再 Z 只保存一次。
- R-0469 NORMAL 层数字后按 v 必须丢计数；断言三后按 v 进入 VISUAL 且计数为零。
- R-0470 NORMAL 层数字后按 V 必须丢计数；断言三后按 V 进入 VISUAL_LINE 且计数为零。
- R-0471 NORMAL 层数字后按 x 必须重复删除；断言三 x 产生三组 Delete 帧。
- R-0472 NORMAL 层数字后按 u 必须重复撤销；断言三 u 产生三组 Ctrl+Z。
- R-0473 NORMAL 层数字后按 p 必须粘贴三次；断言三 p 产生三组 Ctrl+V。
- R-0474 NORMAL 层数字后按 i 必须录制三次插入；断言三 i 后重放两遍文本。
- R-0475 NORMAL 层数字后按 o 必须开三行；断言三 o 每遍重发入口。
- R-0476 NORMAL 层数字后按 d 再按 d 必须删三行；断言三 dd 选择五行后删除。
- R-0477 NORMAL 层数字后按 d 再按 w 必须删三个词；断言三 dw 产生三次 Ctrl+Shift+右方向键。
- R-0478 NORMAL 层数字后按右尖括号再按右尖括号必须缩进三行；断言三连按产生三次 Tab。
- R-0479 NORMAL 层数字后按 y 再按 y 必须复制三行；断言三 yy 选区覆盖三行。
- R-0480 NORMAL 层数字后按 c 再按 c 必须改三行；断言三 cc 留一个空行并进 BASE。
- R-0481 NORMAL 层数字后按 Z 必须先记录计数再丢弃；断言三 Z 后按 Z 只保存一次。
- R-0482 NORMAL 层数字后按 g 再按 g 必须丢计数；断言三 gg 到文档首一次。
- R-0483 NORMAL 层数字后按 f 无效果；断言三 f 零帧且计数保留到下一命令。
- R-0484 NORMAL 层数字后按 Esc 必须清计数；断言 Esc 后计数为零。
- R-0485 NORMAL 层按住 h 时按数字不得打断移动；断言方向键持续且计数被记录。
- R-0486 NORMAL 层同时按 h 与 l 必须都发出；断言两方向键帧都存在。
- R-0487 NORMAL 层 h 与 j 的帧顺序必须按按下顺序；断言先按先发。
- R-0488 NORMAL 层按键超时不得影响映射；断言按住一秒后松开仍只产生一次按下帧。
- R-0489 NORMAL 层不得自动重复计数；断言长按三只记一次计数。
- R-0490 NORMAL 层不得把字母原样漏出；断言随机按二十个命令键后无字母帧。
- R-0491 NORMAL 层不得把符号原样漏出；断言随机按十个符号后无符号帧。
- R-0492 NORMAL 层必须能被重复进入；断言连续 Esc 两次后状态确定。
- R-0493 NORMAL 层从 BASE 进入后立即生效；断言进入后的第一个 h 发方向键。
- R-0494 NORMAL 层进入不得额外产生帧；断言按 Esc 切 NORMAL 时帧仅来自 Esc 规则。
- R-0495 NORMAL 层退出到 BASE 后按键恢复正常；断言 i 后按 h 发字符 h。
- R-0496 NORMAL 层退出到 Visual 后按键按 Visual 解析；断言 v 后按 h 发 Shift+左方向键。
- R-0497 NORMAL 层退出到操作符层后按键按操作符解析；断言 d 后按 w 发操作符目标。
- R-0498 NORMAL 层内按 Shift 后必须立即生效；断言 Shift+x 发 Backspace 而不是 Delete。
- R-0499 NORMAL 层内 Shift 松开必须立即回退；断言松开后按 x 又发 Delete。
- R-0500 NORMAL 层内 Shift 与 Ctrl 同按必须叠加；断言 Ctrl+Shift+f 发 PageDown 且无 Shift。
- R-0501 NORMAL 层内 Caps 按住必须等价 Ctrl；断言 Caps+c 发 Ctrl+C。
- R-0502 NORMAL 层内 Caps 按住时字母必须按 BASE 发；断言 Caps+h 发 Ctrl+h。
- R-0503 NORMAL 层内 Caps 按住时数字必须按 BASE 发；断言 Caps+一 发 Ctrl+一。
- R-0504 NORMAL 层内 Caps 松开后必须立即恢复；断言松开后按 c 进入 C_OP。
- R-0505 NORMAL 层内 vim 关闭必须立即回 BASE；断言关闭后按 h 发字符 h。
- R-0506 NORMAL 层内 vim 关闭必须清计数；断言关闭后计数为零。
- R-0507 NORMAL 层必须支持按住 Shift 再按 v 进入行选；断言 Shift+v 进入 VISUAL_LINE。
- R-0508 NORMAL 层必须支持按住 Shift 再按 z 进入 Z_OP；断言 Shift+z 后层为 Z_OP。
- R-0509 NORMAL 层必须支持 Shift+句点进入 INDENT；断言 Shift+句点后层为 INDENT。
- R-0510 NORMAL 层必须支持 Shift+逗号进入 INDENT；断言 Shift+逗号后层为 INDENT。
- R-0511 NORMAL 层必须支持 Shift+四发美元；断言 Shift+四产生 End 帧。
- R-0512 NORMAL 层必须支持 Shift+六发尖号；断言 Shift+六产生 Home 帧。
- R-0513 NORMAL 层必须支持 Shift+等号到下一行行首；断言产生 Down 与 Home 帧。
- R-0514 NORMAL 层不得响应 Shift+Esc 的波浪号分支；断言 NORMAL 下 Shift+Esc 发 Esc。
- R-0515 NORMAL 层必须支持 Ctrl+f 翻页；断言 Ctrl+f 发 PageDown。
- R-0516 NORMAL 层必须支持 Ctrl+b 翻页；断言 Ctrl+b 发 PageUp。
- R-0517 NORMAL 层不得把 Ctrl+f 发成 Ctrl+PageDown；断言帧中无 Ctrl 位。
- R-0518 NORMAL 层不得把 Ctrl+b 发成 Ctrl+PageUp；断言帧中无 Ctrl 位。
- R-0519 NORMAL 层内 Ctrl 加其它字母必须透传 BASE 值；断言 Ctrl+c 发 Ctrl+c。
- R-0520 NORMAL 层内 Ctrl 加数字必须透传；断言 Ctrl+一 发 Ctrl+一。
- R-0521 NORMAL 层内 Ctrl 加符号必须透传；断言 Ctrl+斜杠 发 Ctrl+斜杠。
- R-0522 NORMAL 层内 Alt 加字母必须透传；断言 Alt+a 发 Alt+a。
- R-0523 NORMAL 层内 GUI 加数字必须透传；断言 GUI+一 发 GUI+一。
- R-0524 NORMAL 层内 Alt 与 GUI 同按必须都透传；断言组合帧含两位。
- R-0525 NORMAL 层内 Ctrl 与 Alt 同按必须都透传；断言组合帧含两位。
- R-0526 NORMAL 层内的命令不得把 Alt 带进帧；断言 Alt+d 后 dd 帧无 Alt。
- R-0527 NORMAL 层内的命令不得把 GUI 带进帧；断言 GUI+d 后 dd 帧无 GUI。
- R-0528 鼠标模式的状态色必须为青；断言进入鼠标后颜色为青。
- R-0529 vim 关闭的状态色必须为红；断言关闭后颜色为红。
- R-0530 操作符层必须沿用所属模式的颜色；断言进入 D_OP 后颜色仍为蓝。
- R-0531 前缀层必须沿用所属模式的颜色；断言进入 G 层后颜色仍为蓝。
- R-0532 计数黄不得覆盖 VISUAL 与 VISUAL_LINE 的颜色；断言可视下按数字仍为紫或洋红。

## 五、SHIFT 层（大写与符号）（126 条）

- R-0533 NORMAL_SHIFT 只能由左 Shift 触发；断言右 Shift 按下不置位该层。
- R-0534 左 Shift 按下必须同时置位 NORMAL_SHIFT 并发出 Shift；断言两者都成立。
- R-0535 松开左 Shift 必须回退 NORMAL；断言层状态只剩 NORMAL。
- R-0536 Shift 层必须按物理位置映射；断言 Shift+四使用数字四位而不是美元符号。
- R-0537 Shift+d 映射大写删除专用键码；断言产生 Shift+End 与 Ctrl+X。
- R-0538 Shift+c 映射大写修改专用键码；断言产生 Shift+End 与 Ctrl+X 并进 BASE。
- R-0539 Shift+y 映射大写复制专用键码；断言执行行级复制序列。
- R-0540 Shift+s 映射大写修改整行专用键码；断言执行整行修改序列。
- R-0541 Shift+w 映射大写前进词专用键码；断言产生 Ctrl+右方向键。
- R-0542 Shift+b 映射大写后退词专用键码；断言产生 Ctrl+左方向键。
- R-0543 Shift+e 映射大写词尾专用键码；断言产生 Ctrl+右方向键。
- R-0544 Shift+j 映射合并行专用键码；断言产生 End、Space、Delete、左方向键。
- R-0545 Shift+g 映射文档末专用键码；断言产生 Ctrl+End。
- R-0546 Shift+p 映射大写粘贴专用键码；断言产生 Ctrl+V。
- R-0547 Shift+i 映射大写行首插入专用键码；断言产生 Home 并进 BASE。
- R-0548 Shift+a 映射大写行尾插入专用键码；断言产生 End 并进 BASE。
- R-0549 Shift+o 映射大写上方开行专用键码；断言产生 Home、Shift+Enter、Up 并进 BASE。
- R-0550 Shift+x 映射大写删除前一字符专用键码；断言产生 Backspace。
- R-0551 Shift+v 映射进入行选专用键码；断言产生 Home、Shift+End 并进 VISUAL_LINE。
- R-0552 Shift+z 映射 TO 到 Z_OP；断言进入 Z_OP 层。
- R-0553 Shift+句点映射 TO 到 INDENT 且方向为缩进；断言进入 INDENT 且方向为加。
- R-0554 Shift+逗号映射 TO 到 INDENT 且方向为反缩进；断言进入 INDENT 且方向为减。
- R-0555 Shift+四映射美元专用键码；断言产生 End。
- R-0556 Shift+六映射尖号专用键码；断言产生 Home。
- R-0557 Shift+等号映射下一行行首专用键码；断言产生 Down 与 Home。
- R-0558 Shift+一必须为空键码；断言 Shift+一零帧。
- R-0559 Shift+二必须为空键码；断言 Shift+二不产生 at 字符帧。
- R-0560 Shift+三必须为空键码；断言 Shift+三不产生井号帧。
- R-0561 Shift+五必须为空键码；断言 Shift+五不产生百分号帧。
- R-0562 Shift+七必须为空键码；断言 Shift+七不产生与号帧。
- R-0563 Shift+八必须为空键码；断言 Shift+八不产生星号帧。
- R-0564 Shift+九必须为空键码；断言 Shift+九不产生左括号帧。
- R-0565 Shift+零必须为空键码；断言 Shift+零不产生右括号帧。
- R-0566 Shift+减号必须为空键码；断言 Shift+减号不产生下划线帧。
- R-0567 Shift+左方括号必须为空键码；断言 Shift+左方括号不产生花括号帧。
- R-0568 Shift+右方括号必须为空键码；断言 Shift+右方括号不产生右花括号帧。
- R-0569 Shift+分号必须为空键码；断言 Shift+分号不产生冒号帧。
- R-0570 Shift+引号必须为空键码；断言 Shift+引号不产生双引号帧。
- R-0571 Shift+斜杠必须为空键码；断言 Shift+斜杠不产生问号帧。
- R-0572 Shift+反斜杠必须为空键码；断言 Shift+反斜杠不产生竖线帧。
- R-0573 Shift+反引号必须为空键码；断言 Shift+反引号不产生波浪号帧。
- R-0574 Shift+白名单外字母必须吞掉；断言 Shift+q 零帧。
- R-0575 Shift+白名单外字母不得漏出大写；断言 Shift+q 不产生 Q 帧。
- R-0576 Shift+h 不提供；断言 Shift+h 零帧。
- R-0577 Shift+k 不提供；断言 Shift+k 零帧。
- R-0578 Shift+l 不提供；断言 Shift+l 零帧。
- R-0579 Shift+u 不提供；断言 Shift+u 零帧。
- R-0580 Shift+r 不提供；断言 Shift+r 零帧。
- R-0581 Shift+f 不提供；断言 Shift+f 零帧。
- R-0582 Shift+t 不提供；断言 Shift+t 零帧。
- R-0583 Shift+m 不提供；断言 Shift+m 零帧。
- R-0584 Shift+n 不提供；断言 Shift+n 零帧。
- R-0585 Shift+d 的帧必须先清 Shift；断言 Ctrl+X 帧不含 Shift 位。
- R-0586 Shift+x 的帧必须不含 Shift；断言 Backspace 帧无 Shift。
- R-0587 Shift+j 的帧必须不含 Shift；断言 Space 帧无 Shift。
- R-0588 Shift+s 的帧必须不含 Shift；断言 Ctrl+X 帧无 Shift。
- R-0589 Shift+y 的帧必须不含 Shift；断言 Ctrl+C 帧无 Shift。
- R-0590 Shift+c 的帧必须不含 Shift；断言 Ctrl+X 帧无 Shift。
- R-0591 Shift+w 的帧不得带 Shift；断言 Ctrl+右方向键帧无 Shift。
- R-0592 Shift+b 的帧不得带 Shift；断言 Ctrl+左方向键帧无 Shift。
- R-0593 Shift+e 的帧不得带 Shift；断言 Ctrl+右方向键帧无 Shift。
- R-0594 Shift+g 的帧不得带 Shift；断言 Ctrl+End 帧无 Shift。
- R-0595 Shift+p 的帧不得带 Shift；断言 Ctrl+V 帧无 Shift。
- R-0596 Shift+i 的帧不得带 Shift；断言 Home 帧无 Shift。
- R-0597 Shift+a 的帧不得带 Shift；断言 End 帧无 Shift。
- R-0598 Shift+o 的 Shift+Enter 帧只允许该和弦自带 Shift；断言其余帧无 Shift。
- R-0599 Shift+o 的后续 Up 帧必须无 Shift；断言 Up 帧无 Shift。
- R-0600 Shift+X 的删除不得变成前进删除；断言大写删除发 Backspace。
- R-0601 Shift+Delete 不得透传；断言白名单外零帧。
- R-0602 Shift+Home 必须零帧；断言 NORMAL_SHIFT 的 Home 位为空键码。
- R-0603 Shift+End 必须零帧；断言 NORMAL_SHIFT 的 End 位为空键码。
- R-0604 Shift+方向键必须零帧；断言 NORMAL_SHIFT 的方向键位为空键码。
- R-0605 Shift+Esc 在 NORMAL_SHIFT 中不得产生波浪号；断言只按 Esc 规则处理。
- R-0606 Shift+Esc 在 NORMAL_SHIFT 中仍归 Esc 判定；断言二百五十毫秒时长时切 BASE。
- R-0607 NORMAL_SHIFT 内 Ctrl+f 必须发 PageDown；断言 Ctrl 层叠加生效。
- R-0608 NORMAL_SHIFT 内 Ctrl+c 必须透传；断言发 Ctrl+c。
- R-0609 NORMAL_SHIFT 内 Alt 必须透传 BASE 值；断言 Alt+d 发 Alt+d。
- R-0610 NORMAL_SHIFT 内 GUI 必须透传 BASE 值；断言 GUI+d 发 GUI+d。
- R-0611 NORMAL_SHIFT 内数字除四与六外必须吞掉；断言 Shift+五零帧。
- R-0612 NORMAL_SHIFT 内四与六不得当计数；断言 Shift+四不改变计数。
- R-0613 NORMAL_SHIFT 内按四后计数必须保持原值；断言计数未被覆盖。
- R-0614 NORMAL_SHIFT 内按 D 后必须回 NORMAL；断言层状态只剩 NORMAL。
- R-0615 NORMAL_SHIFT 内按 C 后必须进 BASE；断言层状态为 BASE。
- R-0616 NORMAL_SHIFT 内按 S 后必须进 BASE；断言层状态为 BASE。
- R-0617 NORMAL_SHIFT 内按 V 后必须进 VISUAL_LINE；断言层状态为 VISUAL_LINE。
- R-0618 NORMAL_SHIFT 内按 Z 后必须进 Z_OP；断言层状态为 Z_OP。
- R-0619 NORMAL_SHIFT 内按右尖括号后必须进 INDENT；断言层状态为 INDENT。
- R-0620 NORMAL_SHIFT 内按左尖括号后必须进 INDENT；断言层状态为 INDENT。
- R-0621 NORMAL_SHIFT 内按 z 后再按 z 必须保存；断言 Ctrl+S 出现一次。
- R-0622 NORMAL_SHIFT 内按 z 后按非 z 必须回 NORMAL；断言层状态为 NORMAL。
- R-0623 NORMAL_SHIFT 内按句点后再按句点必须缩进；断言 Tab 出现。
- R-0624 NORMAL_SHIFT 内按逗号后再按逗号必须反缩进；断言 Shift+Tab 出现。
- R-0625 NORMAL_SHIFT 内按 d 后再按 d 必须删整行；断言 Ctrl+X 出现一次。
- R-0626 NORMAL_SHIFT 内按 c 后再按 c 必须改整行；断言进 BASE 且留空行。
- R-0627 NORMAL_SHIFT 内按 y 后再按 y 必须复制整行；断言 Ctrl+C 与 Esc 出现。
- R-0628 NORMAL_SHIFT 内按 g 后再按 g 必须到文档末；断言 Ctrl+End 出现。
- R-0629 NORMAL_SHIFT 内按 x 后再按数字必须重删；断言三大写 X 产生三次 Backspace。
- R-0630 NORMAL_SHIFT 内数字与 x 的先后必须可识别；断言三 X 与 X 三结果不同。
- R-0631 NORMAL_SHIFT 内再按 Shift 不得重复进层；断言层状态仍只有该层。
- R-0632 双击左 Shift 不得触发 Caps Lock；断言 Caps 状态不变。
- R-0633 左 Shift 与右 Shift 同按不得重复进层；断言只置位一次。
- R-0634 左 Shift 按下必须先于字母生效；断言同刻注入时按注入顺序处理。
- R-0635 左 Shift 松开后字母必须立即按 NORMAL 解析；断言松开后按 d 进 D_OP。
- R-0636 左 Shift 松开事件不得被吞；断言宿主收到 Shift 抬起。
- R-0637 左 Shift 在 BASE 层必须正常发 Shift；断言 BASE 下 Shift+a 发 A。
- R-0638 左 Shift 在 VISUAL 层必须进入 VISUAL_SHIFT；断言 VISUAL 下 Shift 置位该层。
- R-0639 右 Shift 在 VISUAL 层不得进入 VISUAL_SHIFT；断言层状态不含该层。
- R-0640 NORMAL_SHIFT 必须能被 Esc 打断；断言 Shift+Esc 后层状态按判定变化。
- R-0641 NORMAL_SHIFT 必须能被 vim 关闭打断；断言关闭后层状态为 BASE。
- R-0642 NORMAL_SHIFT 内不得残留计数；断言命令完成后计数为零。
- R-0643 NORMAL_SHIFT 内 Shift+四不得把 Shift 带进 End 帧；断言 End 帧无 Shift。
- R-0644 NORMAL_SHIFT 内 Shift+六不得把 Shift 带进 Home 帧；断言 Home 帧无 Shift。
- R-0645 NORMAL_SHIFT 内 Shift+等号的 Down 帧不得带 Shift；断言 Down 帧无 Shift。
- R-0646 NORMAL_SHIFT 内 Shift+等号的 Home 帧不得带 Shift；断言 Home 帧无 Shift。
- R-0647 NORMAL_SHIFT 内的 Esc 时长必须用按下快照；断言先松 Shift 后松 Esc 仍判 Shift 按下。
- R-0648 NORMAL_SHIFT 层必须存在且键位数完整；断言该层键位数等于键盘键数。
- R-0649 NORMAL_SHIFT 层除 Esc 位外不得含透明键码；断言白名单外全是空键码。
- R-0650 NORMAL_SHIFT 层不得含未登记键码；断言键码都在执行表内。
- R-0651 NORMAL_SHIFT 的行为必须与左 Shift 绑定而不是字符绑定；断言换键盘布局后仍按位置工作。
- R-0652 右 Shift 加字母必须临时补左 Shift；断言右 Shift+a 发大写 A。
- R-0653 右 Shift 加数字仅在 Insert 下发 F1 到 F10；断言 Insert 下右 Shift+一发 F1。
- R-0654 右 Shift 加减号在 Insert 下必须发 F11；断言产生 F11 帧。
- R-0655 右 Shift 加等号在 Insert 下必须发 F12；断言产生 F12 帧。
- R-0656 右 Shift 本身不得发出；断言按下与抬起均无 Shift 帧。
- R-0657 Normal 与 Visual 下右 Shift 加数字必须零帧；断言数字被裁为计数且无帧。
- R-0658 松开右 Shift 必须撤下补出的左 Shift；断言后续帧无 Shift。

## 六、CTRL / Caps（90 条）

- R-0659 NORMAL_CTRL 由左 Ctrl 的 LM 进入；断言按住左 Ctrl 后该层位置位。
- R-0660 NORMAL_CTRL 的 f 映射翻页下专用键码；断言执行时清 Ctrl 发 PageDown。
- R-0661 NORMAL_CTRL 的 b 映射翻页上专用键码；断言执行时清 Ctrl 发 PageUp。
- R-0662 翻页下专用键码的帧不得含 Ctrl；断言 PageDown 帧的 Ctrl 位为零。
- R-0663 翻页上专用键码的帧不得含 Ctrl；断言 PageUp 帧的 Ctrl 位为零。
- R-0664 Ctrl+f 不得产生 Ctrl+PageDown；断言帧中无 Ctrl 位。
- R-0665 Ctrl+b 不得产生 Ctrl+PageUp；断言帧中无 Ctrl 位。
- R-0666 NORMAL_CTRL 不得把 f 直接映射原生 PageDown；断言层表值为专用键码。
- R-0667 NORMAL_CTRL 不得把 b 直接映射原生 PageUp；断言层表值为专用键码。
- R-0668 NORMAL_CTRL 的 c 必须显式写 BASE 值；断言 Ctrl+c 发 Ctrl+c。
- R-0669 NORMAL_CTRL 的 v 必须显式写 BASE 值；断言 Ctrl+v 发 Ctrl+v。
- R-0670 NORMAL_CTRL 的 x 必须显式写 BASE 值；断言 Ctrl+x 发 Ctrl+x。
- R-0671 NORMAL_CTRL 的 z 必须显式写 BASE 值；断言 Ctrl+z 发 Ctrl+z。
- R-0672 NORMAL_CTRL 的 a 必须显式写 BASE 值；断言 Ctrl+a 发 Ctrl+a。
- R-0673 NORMAL_CTRL 的 s 必须显式写 BASE 值；断言 Ctrl+s 发 Ctrl+s。
- R-0674 NORMAL_CTRL 的 d 必须显式写 BASE 值；断言 Ctrl+d 发 Ctrl+d。
- R-0675 NORMAL_CTRL 的 y 必须显式写 BASE 值；断言 Ctrl+y 发 Ctrl+y。
- R-0676 NORMAL_CTRL 的 h 必须显式写 BASE 值；断言 Ctrl+h 发 Ctrl+h 而不是 Ctrl+左方向键。
- R-0677 NORMAL_CTRL 的 j 必须显式写 BASE 值；断言 Ctrl+j 发 Ctrl+j。
- R-0678 NORMAL_CTRL 的 k 必须显式写 BASE 值；断言 Ctrl+k 发 Ctrl+k。
- R-0679 NORMAL_CTRL 的 l 必须显式写 BASE 值；断言 Ctrl+l 发 Ctrl+l。
- R-0680 NORMAL_CTRL 的数字必须显式写 BASE 值；断言 Ctrl+一 发 Ctrl+一。
- R-0681 NORMAL_CTRL 的符号必须显式写 BASE 值；断言 Ctrl+斜杠 发 Ctrl+斜杠。
- R-0682 NORMAL_CTRL 不得使用透明键码；断言层表中无透明项。
- R-0683 NORMAL_CTRL 未显式写值的键必须在测试中枚举；断言全部位置都有值。
- R-0684 NORMAL_CTRL 必须覆盖全部键位；断言键位数等于键盘键数。
- R-0685 松开左 Ctrl 必须回 NORMAL；断言层状态只剩 NORMAL。
- R-0686 左 Ctrl 在 BASE 层必须正常发 Ctrl；断言 BASE 下 Ctrl+c 发 Ctrl+c。
- R-0687 左 Ctrl 在 VISUAL 层不得进入 NORMAL_CTRL；断言层状态不含该层。
- R-0688 左 Ctrl 在 VISUAL_LINE 层不得进入 NORMAL_CTRL；断言层状态不含该层。
- R-0689 左 Ctrl 在 MOUSE 层必须触发退出；断言按下 Ctrl 退出鼠标模式。
- R-0690 左 Ctrl 在 FN 层必须按 Fn 规则吞掉；断言 Fn+Ctrl 无帧。
- R-0691 右 Ctrl 不得进入 NORMAL_CTRL；断言右 Ctrl+f 发 Ctrl+f。
- R-0692 Ctrl+Shift+f 必须仍发 PageDown；断言帧无 Ctrl 与 Shift。
- R-0693 Ctrl+Shift+b 必须仍发 PageUp；断言帧无 Ctrl 与 Shift。
- R-0694 Ctrl+Alt+f 必须仍发 PageDown；断言帧无三位修饰。
- R-0695 Ctrl+GUI+f 必须仍发 PageDown；断言帧无三位修饰。
- R-0696 Ctrl 加数字在 NORMAL_CTRL 下不得记计数；断言 Ctrl+三 不发帧且计数为零。
- R-0697 Ctrl 加字母不得触发层切换；断言 Ctrl+d 不进入 D_OP。
- R-0698 Ctrl+g 不得进入 G 层；断言层状态仍为 NORMAL_CTRL 叠加。
- R-0699 Ctrl+Esc 必须走 Esc 判定；断言产生 Esc 帧并回 BASE。
- R-0700 Ctrl+Esc 不得触发 Ctrl 层特殊行为；断言无 PageDown 或 PageUp。
- R-0701 Ctrl+Backspace 必须透传；断言发 Ctrl+Backspace。
- R-0702 Ctrl+Space 必须透传；断言发 Ctrl+Space。
- R-0703 Caps 单击必须等价左 Ctrl；断言按住期间宿主帧含左 Ctrl。
- R-0704 Caps 按下必须进入 CAPS_HOLD；断言该层位置位。
- R-0705 Caps 松开必须释放左 Ctrl；断言松开帧后 Ctrl 位为零。
- R-0706 Caps+C 必须发 Ctrl+C；断言帧含 Ctrl 与 c。
- R-0707 Caps+V 必须发 Ctrl+V；断言帧含 Ctrl 与 v。
- R-0708 Caps+Z 必须发 Ctrl+Z；断言帧含 Ctrl 与 z。
- R-0709 Caps+A 必须发 Ctrl+A；断言帧含 Ctrl 与 a。
- R-0710 Caps+F 必须发 Ctrl+F；断言帧含 Ctrl 与 f。
- R-0711 Caps 加数字必须发 Ctrl 加数字；断言帧含 Ctrl 与一。
- R-0712 Caps 加方向键必须发 Ctrl 加方向键；断言帧含 Ctrl 与方向键。
- R-0713 Caps+Enter 必须发 Ctrl+Enter；断言帧含 Ctrl 与 Enter。
- R-0714 Caps+Tab 必须发 Ctrl+Tab；断言帧含 Ctrl 与 Tab。
- R-0715 CAPS_HOLD 层字母位必须填 BASE 值；断言 Caps+c 的键码为 c。
- R-0716 CAPS_HOLD 层数字位必须填 BASE 值；断言 Caps+一 的键码为一。
- R-0717 CAPS_HOLD 层符号位必须填 BASE 值；断言 Caps+斜杠 的键码为斜杠。
- R-0718 CAPS_HOLD 层不得留空键码；断言全部键位有值。
- R-0719 CAPS_HOLD 层不得使用透明键码；断言层表中无透明项。
- R-0720 CAPS_HOLD 层的修饰必须是左 Ctrl；断言按下帧含左 Ctrl 而非右 Ctrl。
- R-0721 Caps 双击不得锁定 Caps Lock；断言双击后不产生 CapsLock 帧。
- R-0722 Caps 长按不得产生重复字符；断言按住一秒只产生一次 Ctrl 按下。
- R-0723 Caps 与左 Ctrl 同按不得重复 Ctrl；断言只出现一次 Ctrl 按下。
- R-0724 Caps 与右 Ctrl 同按必须发两个 Ctrl；断言左右 Ctrl 位都存在。
- R-0725 Caps 在 vim 关闭时必须恢复普通 Caps；断言关闭后按 Caps 发 CapsLock。
- R-0726 Caps 在 vim 关闭时不得进入 CAPS_HOLD；断言层状态不含该层。
- R-0727 Caps 在 Fn 按住时必须触发 vim 开关；断言按 Fn+Caps 后 vim 状态翻转。
- R-0728 Fn+Caps 开启必须从 BASE 起；断言开启后层状态为 BASE。
- R-0729 Fn+Caps 关闭必须强制 BASE 并清计数；断言关闭后计数为零。
- R-0730 Fn+Caps 不得产生字符帧；断言开关前后只有层与状态变化。
- R-0731 Fn+Caps 长按不得重复切换；断言按住一秒只切换一次。
- R-0732 Fn+Caps 必须优先于 Caps 的 Ctrl 语义；断言组合只触发开关。
- R-0733 Caps 在 MOUSE 层必须触发退出；断言按下 Caps 退出鼠标模式。
- R-0734 Caps 退出鼠标后必须重新识别为 Ctrl；断言退出后按 c 发 Ctrl+c。
- R-0735 Caps 在 VISUAL 层必须保持 Ctrl 语义；断言 Caps+c 发 Ctrl+c。
- R-0736 Caps 在 VISUAL 层不得触发动作；断言不删除选区。
- R-0737 Caps 在 VISUAL_LINE 层必须保持 Ctrl 语义；断言 Caps+y 发 Ctrl+y。
- R-0738 Caps 在操作符层必须保持 Ctrl 语义；断言 d 后 Caps+c 发 Ctrl+c。
- R-0739 Caps 按住时操作符层目标位被 BASE 值覆盖；断言 d 后按 d 发 Ctrl+d 而不是删除整行。
- R-0740 Caps 在 G 层必须保持 Ctrl 语义；断言 g 后 Caps+g 发 Ctrl+g 而不是执行 gg。
- R-0741 Caps 在 Z_OP 必须保持 Ctrl 语义；断言 Z 后 Caps+z 执行 Ctrl+z。
- R-0742 Caps 在 INDENT 必须保持 Ctrl 语义；断言右尖括号后 Caps 加右尖括号发 Ctrl 组合而不是缩进。
- R-0743 Caps 的 Ctrl 必须能被影子识别；断言 Esc 组合中 Caps 状态可见。
- R-0744 Caps 的 Ctrl 不得泄漏为 CapsLock；断言整段序列无 CapsLock 帧。
- R-0745 Caps 松开后不得残留 Ctrl；断言下一字符帧无 Ctrl 位。
- R-0746 Caps 状态必须在 vim 关闭时清理；断言关闭后无挂起 Ctrl。
- R-0747 Caps 必须支持与 Alt 组合；断言 Caps+Alt+c 发 Ctrl+Alt+c。
- R-0748 Caps 必须支持与 GUI 组合；断言 Caps+GUI+c 发 Ctrl+GUI+c。

## 七、VISUAL / VISUAL_LINE（150 条）

- R-0749 按 v 必须先发 Shift+右方向键再切 VISUAL；断言帧顺序为预选帧在前、层变为 VISUAL 在后。
- R-0750 v 的预选必须恰好一个字符；断言只出现一次 Shift+右方向键。
- R-0751 VISUAL 层 h 映射可视左移专用键码；断言产生 Shift+左方向键。
- R-0752 VISUAL 层 j 映射可视下移专用键码；断言产生 Shift+下方向键。
- R-0753 VISUAL 层 k 映射可视上移专用键码；断言产生 Shift+上方向键。
- R-0754 VISUAL 层 l 映射可视右移专用键码；断言产生 Shift+右方向键。
- R-0755 VISUAL 层 w 映射可视前进词专用键码；断言产生 Ctrl+Shift+右方向键。
- R-0756 VISUAL 层 e 映射可视词尾专用键码；断言产生 Ctrl+Shift+右方向键。
- R-0757 VISUAL 层 b 映射可视后退词专用键码；断言产生 Ctrl+Shift+左方向键。
- R-0758 VISUAL 层零映射可视行首专用键码；断言产生 Shift+Home。
- R-0759 VISUAL 层尖号映射可视首非空白专用键码；断言产生 Shift+Home。
- R-0760 VISUAL 层美元映射可视行尾专用键码；断言产生 Shift+End。
- R-0761 VISUAL 层 G 映射可视文档末专用键码；断言产生 Ctrl+Shift+End。
- R-0762 VISUAL 层 g 映射 TO 到 G 层；断言进入 G 层。
- R-0763 VISUAL 层 d 映射可视删除专用键码；断言产生 Ctrl+X 并回 NORMAL。
- R-0764 VISUAL 层 x 映射可视删除专用键码；断言产生 Ctrl+X 并回 NORMAL。
- R-0765 VISUAL 层 y 映射可视复制专用键码；断言产生 Ctrl+C 与 Esc 并回 NORMAL。
- R-0766 VISUAL 层 c 映射可视修改专用键码；断言产生 Ctrl+X 并进 BASE。
- R-0767 VISUAL 层 s 映射可视修改专用键码；断言产生 Ctrl+X 并进 BASE。
- R-0768 VISUAL 层 p 映射可视粘贴专用键码；断言产生 Ctrl+V 与 Esc 并回 NORMAL。
- R-0769 VISUAL 层大写 V 映射 TO 到 VISUAL_LINE；断言切到行选。
- R-0770 VISUAL 层 Esc 必须回 NORMAL；断言层变 NORMAL。
- R-0771 VISUAL 层 Esc 必须恰好补一个 Esc；断言 Esc 帧对数量为一。
- R-0772 VISUAL 层非法字母必须吞掉；断言按 q 零帧且层仍为 VISUAL。
- R-0773 VISUAL 层非法符号必须吞掉；断言按分号零帧且层仍为 VISUAL。
- R-0774 VISUAL 层数字必须是计数；断言按三只记计数不退出。
- R-0775 VISUAL 层数字不得当非法键；断言按三后层仍为 VISUAL。
- R-0776 VISUAL 层三 l 必须扩选三格；断言 Shift+右方向键出现三次。
- R-0777 VISUAL 层三 j 必须扩选三行；断言 Shift+下方向键出现三次。
- R-0778 VISUAL 层三 w 必须扩选三个词；断言 Ctrl+Shift+右方向键出现三次。
- R-0779 VISUAL 层九 l 必须扩选九格；断言 Shift+右方向键出现九次。
- R-0780 VISUAL 层计数后按 Esc 必须丢弃计数；断言 Esc 后计数为零。
- R-0781 VISUAL 层计数后按 d 必须按计数删；断言 Ctrl+X 前选区覆盖三格。
- R-0782 VISUAL 层不得产生多键待决状态；断言任意时刻待决标志为假。
- R-0783 VISUAL 层左 Shift 必须进入 VISUAL_SHIFT；断言该层位置位。
- R-0784 VISUAL 层右 Shift 不得进入 VISUAL_SHIFT；断言层状态不含该层。
- R-0785 VISUAL 层 Ctrl 不得进入 NORMAL_CTRL；断言层状态不含该层。
- R-0786 VISUAL 层 Ctrl+c 必须透传；断言发 Ctrl+c。
- R-0787 VISUAL 层 Alt 必须透传 BASE 值；断言 Alt+c 发 Alt+c。
- R-0788 VISUAL 层 GUI 必须透传 BASE 值；断言 GUI+c 发 GUI+c。
- R-0789 VISUAL 层 Alt+h 必须仍为扩选；断言 Alt+h 发 Alt+Shift+左方向键。
- R-0790 VISUAL 层 GUI+h 必须仍为扩选；断言 GUI+h 发 GUI+Shift+左方向键。
- R-0791 VISUAL 层 Shift+四必须扩选到行尾；断言可视行尾专用键码执行。
- R-0792 VISUAL 层 Shift+六必须扩选到行首；断言 Shift+Home 执行。
- R-0793 VISUAL 层 Shift+g 必须扩选到文档末；断言 Ctrl+Shift+End 执行。
- R-0794 VISUAL 层 Shift+v 必须切行选；断言层变 VISUAL_LINE。
- R-0795 VISUAL 层 Shift+d 必须删到行尾；断言 Ctrl+X 出现。
- R-0796 VISUAL 层 Shift+c 必须改到行尾；断言进 BASE。
- R-0797 VISUAL 层 Shift+y 必须复制行；断言 Ctrl+C 与 Esc 出现。
- R-0798 VISUAL 层按 g 后按 g 必须扩选到文档首；断言 Ctrl+Shift+Home 出现。
- R-0799 VISUAL 层按 g 后按非 g 必须回 VISUAL 并重新识别；断言按 w 执行扩选。
- R-0800 VISUAL 层按 g 后按 Esc 必须回 VISUAL；断言层变 VISUAL。
- R-0801 VISUAL 层按 g 后按 d 必须执行删除；断言 Ctrl+X 出现。
- R-0802 VISUAL 层进入后选区方向必须为右；断言首次移动向右扩。
- R-0803 VISUAL 层 h 后方向必须变左；断言后续 h 继续向左扩。
- R-0804 VISUAL 层 l 后方向必须变右；断言后续 l 继续向右扩。
- R-0805 VISUAL 层的锚点必须在进入时固定；断言多次移动后锚点不变。
- R-0806 VISUAL 层的光标必须随移动变化；断言每步光标更新。
- R-0807 VISUAL 层的动作必须先补齐选区再执行；断言 d 前有补选帧。
- R-0808 VISUAL 层的 y 必须后补 Esc；断言 Esc 帧在 Ctrl+C 之后。
- R-0809 VISUAL 层的 p 必须后补 Esc；断言 Esc 帧在 Ctrl+V 之后。
- R-0810 VISUAL 层的 p 不得更新宿主剪贴板；断言无 Ctrl+C 帧。
- R-0811 VISUAL 层的 d 不得写剪贴板；断言无 Ctrl+C 帧。
- R-0812 VISUAL 层的 c 不得写剪贴板；断言无 Ctrl+C 帧。
- R-0813 VISUAL 层的 y 必须写剪贴板；断言存在 Ctrl+C 帧。
- R-0814 VISUAL 层动作后必须回到确定模式；断言 d、x、y、p 回 NORMAL。
- R-0815 VISUAL 层动作 c 与 s 必须回 BASE；断言层状态为 BASE。
- R-0816 VISUAL 层进入不得清计数；断言进入前的计数被带入选区。
- R-0817 VISUAL 层退出必须清计数；断言 Esc 后计数为零。
- R-0818 VISUAL 层 vim 关闭必须回 BASE；断言关闭后层为 BASE。
- R-0819 按大写 V 必须先发 Home 与 Shift+End 再切 VISUAL_LINE；断言帧顺序正确。
- R-0820 大写 V 的整行选择必须恰好一次 Home 与一次 Shift+End；断言各出现一次。
- R-0821 VISUAL_LINE 层 h 必须零帧；断言按 h 不产生帧且仍在行选。
- R-0822 VISUAL_LINE 层 l 必须零帧；断言按 l 不产生帧。
- R-0823 VISUAL_LINE 层零必须零帧；断言按零不产生帧。
- R-0824 VISUAL_LINE 层尖号必须零帧；断言按尖号不产生帧。
- R-0825 VISUAL_LINE 层美元必须零帧；断言按美元不产生帧。
- R-0826 VISUAL_LINE 层 j 映射可视下移专用键码；断言产生 Shift+下方向键。
- R-0827 VISUAL_LINE 层 k 映射可视上移专用键码；断言产生 Shift+上方向键。
- R-0828 VISUAL_LINE 层 w 映射可视下移专用键码；断言产生 Shift+下方向键。
- R-0829 VISUAL_LINE 层 e 映射可视下移专用键码；断言产生 Shift+下方向键。
- R-0830 VISUAL_LINE 层 b 映射可视上移专用键码；断言产生 Shift+上方向键。
- R-0831 VISUAL_LINE 层 G 映射可视文档末专用键码；断言产生 Ctrl+Shift+End。
- R-0832 VISUAL_LINE 层 g 映射 TO 到 G 层；断言进入 G 层。
- R-0833 VISUAL_LINE 层 d 映射可视删除专用键码；断言 Ctrl+X 后回 NORMAL。
- R-0834 VISUAL_LINE 层 x 映射可视删除专用键码；断言 Ctrl+X 后回 NORMAL。
- R-0835 VISUAL_LINE 层 y 映射可视复制专用键码；断言 Ctrl+C 与 Esc 后回 NORMAL。
- R-0836 VISUAL_LINE 层 c 映射可视修改专用键码；断言进 BASE。
- R-0837 VISUAL_LINE 层 s 映射可视修改专用键码；断言进 BASE。
- R-0838 VISUAL_LINE 层 p 映射可视粘贴专用键码；断言 Ctrl+V 与 Esc 后回 NORMAL。
- R-0839 VISUAL_LINE 层 v 映射 TO 到 VISUAL；断言切回字符选。
- R-0840 VISUAL_LINE 层 Shift+v 必须经 VISUAL_SHIFT 切回 VISUAL；断言层变 VISUAL 而不是零帧。
- R-0841 VISUAL_LINE 层 Esc 必须回 NORMAL 并补一个 Esc；断言 Esc 帧对数量为一。
- R-0842 VISUAL_LINE 层非法字母必须吞掉；断言按 q 零帧。
- R-0843 VISUAL_LINE 层数字必须是计数；断言按三只记计数。
- R-0844 VISUAL_LINE 层三 j 必须扩三行；断言 Shift+下方向键出现三次。
- R-0845 VISUAL_LINE 层三 k 必须扩三行；断言 Shift+上方向键出现三次。
- R-0846 VISUAL_LINE 层三 d 必须删三行；断言选区覆盖三行后 Ctrl+X。
- R-0847 VISUAL_LINE 层三 y 必须复制三行；断言 Ctrl+C 前选区覆盖三行。
- R-0848 VISUAL_LINE 层左 Shift 必须进入 VISUAL_SHIFT；断言该层位置位。
- R-0849 VISUAL_LINE 层右 Shift 不得进层；断言层状态不含该层。
- R-0850 VISUAL_LINE 层 Shift+四不得改变行范围；断言行选下不产生字符扩选帧。
- R-0851 VISUAL_LINE 层 Shift+d 必须删整行；断言 Ctrl+X 后回 NORMAL。
- R-0852 VISUAL_LINE 层 Shift+y 必须复制整行；断言 Ctrl+C 与 Esc。
- R-0853 VISUAL_LINE 层 Shift+c 必须改整行；断言进 BASE。
- R-0854 VISUAL_LINE 层 Shift+g 必须扩到文档末；断言 Ctrl+Shift+End。
- R-0855 VISUAL_LINE 层按 g 后按 g 必须扩到文档首；断言 Ctrl+Shift+Home。
- R-0856 VISUAL_LINE 层按 g 后按非 g 必须回行选重新识别；断言按 j 扩一行。
- R-0857 VISUAL_LINE 层的动作必须补 Shift+右方向键纳入换行；断言动作前出现该帧。
- R-0858 VISUAL_LINE 的 y 必须产生行级寄存器；断言 Ctrl+C 前选区包含换行。
- R-0859 VISUAL_LINE 的 d 必须删整行；断言 Ctrl+X 前后行数减一。
- R-0860 VISUAL_LINE 的 c 与 s 必须等价；断言两者帧序列完全相同。
- R-0861 VISUAL_LINE 的大写 V 再按 y 必须行级；断言行级寄存器标志置位。
- R-0862 VISUAL_LINE 的大写 V 再按 d 必须真删整行；断言不残留空行，末行除外。
- R-0863 VISUAL_LINE 的末行无换行必须留空行；断言该文档化偏差成立。
- R-0864 VISUAL_LINE 的末行复制必须少一个换行；断言该文档化偏差成立。
- R-0865 VISUAL_LINE 的 G 后反向移动必须出错；断言该文档化偏差被测试记录。
- R-0866 VISUAL_LINE 的 v 切换后宿主选区仍为整行；断言该文档化偏差成立。
- R-0867 VISUAL 的 w、e、b 必须按词近似；断言帧为 Ctrl+Shift 加方向键。
- R-0868 VISUAL 的动作后光标必须停在活动端；断言该文档化偏差成立。
- R-0869 VISUAL 的三 G 必须丢弃计数；断言只执行一次 Ctrl+Shift+End。
- R-0870 VISUAL_LINE 的三 G 必须丢弃计数；断言只执行一次。
- R-0871 VISUAL 的一条命令最多二百五十六个动作；断言超限后停止扩展。
- R-0872 VISUAL_LINE 的一条命令最多二百五十六个动作；断言超限后停止扩展。
- R-0873 VISUAL 达上限后同向移动不得丢键；断言剩余帧仍完整。
- R-0874 VISUAL 与 VISUAL_LINE 的切换必须保持选区；断言切换后仍有选区。
- R-0875 VISUAL 与 VISUAL_LINE 的颜色必须不同；断言紫与洋红分别对应。
- R-0876 VISUAL 的待决状态恒为假；断言按数字后仍为假。
- R-0877 VISUAL_LINE 的待决状态恒为假；断言按数字后仍为假。
- R-0878 VISUAL 的非法键不得退出可视；断言按 i 留在 VISUAL。
- R-0879 VISUAL_LINE 的非法键不得退出可视；断言按 i 留在 VISUAL_LINE。
- R-0880 VISUAL 的 Z 必须非法；断言按 Shift+z 零帧且留在 VISUAL。
- R-0881 VISUAL 的左尖括号与右尖括号必须非法；断言按 Shift+句点零帧。
- R-0882 VISUAL 的 i 与 a 必须非法；断言两者零帧。
- R-0883 VISUAL_LINE 的 i 与 a 必须非法；断言两者零帧。
- R-0884 VISUAL 的 Enter 必须非法；断言按回车零帧。
- R-0885 VISUAL_LINE 的 Tab 必须非法；断言按 Tab 零帧。
- R-0886 VISUAL 的 F5 必须透传；断言宿主收到 F5 且留在 VISUAL。
- R-0887 VISUAL_LINE 的 F5 必须透传；断言宿主收到 F5。
- R-0888 VISUAL 的 Backspace 必须非法；断言按退格零帧。
- R-0889 VISUAL 的 Space 必须非法；断言按空格零帧。
- R-0890 VISUAL_LINE 的 Backspace 必须非法；断言按退格零帧。
- R-0891 VISUAL 的 vim 关闭必须退出；断言关闭后层为 BASE。
- R-0892 VISUAL_LINE 的 vim 关闭必须退出；断言关闭后层为 BASE。
- R-0893 VISUAL 进入必须记录锚点与光标；断言两者初始相等。
- R-0894 VISUAL 进入必须记录方向为右；断言初始方向为右。
- R-0895 VISUAL_LINE 进入必须记录行偏移为零；断言初始偏移为零。
- R-0896 VISUAL_LINE 的 j 必须让行偏移加一；断言活动端下行一行。
- R-0897 VISUAL_LINE 的 k 必须让行偏移减一；断言活动端上行一行。
- R-0898 VISUAL_LINE 的 G 与 gg 后行偏移必须失效；断言不许继续按偏移反向计算。

## 八、操作符层 D / C / Y / INDENT / Z（164 条）

- R-0899 NORMAL 按 d 必须 TO 到 D_OP；断言层状态只有 D_OP。
- R-0900 NORMAL 按 c 必须 TO 到 C_OP；断言层状态只有 C_OP。
- R-0901 NORMAL 按 y 必须 TO 到 Y_OP；断言层状态只有 Y_OP。
- R-0902 D_OP 的 d 映射删除整行专用键码；断言执行删 N 行。
- R-0903 D_OP 的 w 映射删除到词首专用键码；断言执行 Ctrl+Shift+右方向键后 Ctrl+X。
- R-0904 D_OP 的 b 映射删除到上一词首专用键码；断言执行 Ctrl+Shift+左方向键后 Ctrl+X。
- R-0905 D_OP 的 e 映射删除到词尾专用键码；断言执行 Ctrl+Shift+右方向键后 Ctrl+X。
- R-0906 D_OP 的 j 映射删除到下一行专用键码；断言执行 Shift+下方向键后 Ctrl+X。
- R-0907 D_OP 的 k 映射删除到上一行专用键码；断言执行 Shift+上方向键后 Ctrl+X。
- R-0908 D_OP 的 l 映射删除当前字符专用键码；断言执行 Shift+右方向键后 Ctrl+X。
- R-0909 D_OP 的零映射删除到行首专用键码；断言执行 Shift+Home 后 Ctrl+X。
- R-0910 D_OP 的美元映射删除到行尾专用键码；断言执行 Shift+End 后 Ctrl+X。
- R-0911 D_OP 的 G 映射删除到文档末专用键码；断言执行 Ctrl+Shift+End 后 Ctrl+X。
- R-0912 D_OP 的 g 映射删除到文档首或 gg 专用键码；断言第一次 g 只记录。
- R-0913 D_OP 的 g 后第二个 g 必须执行 dgg；断言 Ctrl+Shift+Home 后 Ctrl+X。
- R-0914 D_OP 的 g 后非 g 必须回 NORMAL 重新识别；断言按 w 变成词移动。
- R-0915 D_OP 的 g 后按 G 必须执行 dG；断言 Ctrl+Shift+End 出现。
- R-0916 D_OP 的 g 后按 d 必须执行 dd；断言 Ctrl+X 出现。
- R-0917 D_OP 的 g 后按 Esc 必须退出；断言层变 NORMAL。
- R-0918 D_OP 的数字必须退出并重新识别为计数；断言 d 三 w 不删任何字符。
- R-0919 D_OP 的数字后按 w 必须执行三 w 移动；断言 Ctrl+右方向键出现三次。
- R-0920 D_OP 的零与数字零必须区分；断言零是目标而不是计数。
- R-0921 D_OP 的一到九不得产生计数；断言 d 三 后计数仍为零。
- R-0922 D_OP 的 Esc 必须回 NORMAL；断言层状态只有 NORMAL。
- R-0923 D_OP 的 Esc 必须原样发给宿主；断言宿主收到一次 Esc。
- R-0924 D_OP 的 Esc 不得被吞；断言 Esc 按下与抬起帧都存在。
- R-0925 D_OP 的非目标字母必须回 NORMAL；断言按 q 后层为 NORMAL。
- R-0926 D_OP 的非目标键必须重新识别；断言按 x 执行删除字符。
- R-0927 D_OP 的非目标键不得执行半条命令；断言按 x 只删一个字符。
- R-0928 D_OP 的 F5 必须透传并回 NORMAL；断言宿主收到 F5。
- R-0929 D_OP 的 Enter 必须透传并回 NORMAL；断言宿主收到 Enter。
- R-0930 D_OP 的 Backspace 必须回 NORMAL 并执行左移；断言宿主收到左方向键。
- R-0931 D_OP 的 Space 必须回 NORMAL 并执行右移；断言宿主收到右方向键。
- R-0932 D_OP 的修饰键必须保留层；断言按住 Shift 不退出 D_OP。
- R-0933 D_OP 的 Ctrl 必须保留层；断言按住 Ctrl 不退出 D_OP。
- R-0934 D_OP 的 Alt 必须保留层；断言按住 Alt 不退出 D_OP。
- R-0935 D_OP 的 GUI 必须保留层；断言按住 GUI 不退出 D_OP。
- R-0936 D_OP 的 dd 必须只产生一次 Ctrl+X；断言 Ctrl+X 帧对数量为一。
- R-0937 D_OP 的 dd 删除有换行的最后一行后必须不留空行；断言末行删除后行数正确。
- R-0938 D_OP 的 dd 必须不在开头留空行；断言首行删除后无空行。
- R-0939 D_OP 的 dd 必须选中换行；断言动作前有 Shift+右方向键。
- R-0940 D_OP 的三 dd 必须删三行；断言 Shift+下方向键出现两次。
- R-0941 D_OP 的六 dd 必须删六行；断言 Shift+下方向键出现五次。
- R-0942 D_OP 的九 dd 必须删九行；断言 Shift+下方向键出现八次。
- R-0943 D_OP 的 dd 后按一次 u 必须完整恢复；断言 Ctrl+Z 只需一次。
- R-0944 D_OP 的末行无换行时 dd 必须留空行；断言该文档化偏差成立。
- R-0945 C_OP 的 c 映射修改整行专用键码；断言改 N 行并进 BASE。
- R-0946 C_OP 的 w 映射修改到词首专用键码；断言 Ctrl+Shift+右方向键后 Ctrl+X 并进 BASE。
- R-0947 C_OP 的 b 映射修改到上一词首专用键码；断言 Ctrl+Shift+左方向键后 Ctrl+X 并进 BASE。
- R-0948 C_OP 的 e 映射修改到词尾专用键码；断言 Ctrl+Shift+右方向键后 Ctrl+X 并进 BASE。
- R-0949 C_OP 的 j 映射修改到下一行专用键码；断言 Shift+下方向键后 Ctrl+X 并进 BASE。
- R-0950 C_OP 的 k 映射修改到上一行专用键码；断言 Shift+上方向键后 Ctrl+X 并进 BASE。
- R-0951 C_OP 的 l 映射修改当前字符专用键码；断言 Shift+右方向键后 Ctrl+X 并进 BASE。
- R-0952 C_OP 的零映射修改到行首专用键码；断言 Shift+Home 后 Ctrl+X 并进 BASE。
- R-0953 C_OP 的美元映射修改到行尾专用键码；断言 Shift+End 后 Ctrl+X 并进 BASE。
- R-0954 C_OP 的 G 映射修改到文档末专用键码；断言 Ctrl+Shift+End 后 Ctrl+X 并进 BASE。
- R-0955 C_OP 的 g 后 g 必须执行 cgg；断言 Ctrl+Shift+Home 后进 BASE。
- R-0956 C_OP 的 g 后非 g 必须回 NORMAL；断言层变 NORMAL。
- R-0957 C_OP 的 cc 必须留一个空行；断言 Shift+Enter 与左方向键出现。
- R-0958 C_OP 的 cc 必须进 BASE；断言层状态为 BASE。
- R-0959 C_OP 的 cc 后寄存器必须为行级；断言行级标志置位。
- R-0960 C_OP 的三 cc 必须改三行；断言选区覆盖三行。
- R-0961 C_OP 的 Esc 必须回 NORMAL 并原样发 Esc；断言宿主收到 Esc。
- R-0962 C_OP 的非目标键必须重新识别；断言 c 后按 x 执行删除一个字符。
- R-0963 C_OP 的数字必须退出为计数；断言 c 三 w 不产生修改。
- R-0964 Y_OP 的 y 映射复制整行专用键码；断言 Ctrl+C 后 Esc。
- R-0965 Y_OP 的 w 映射复制到词首专用键码；断言 Ctrl+Shift+右方向键后 Ctrl+C。
- R-0966 Y_OP 的 b 映射复制到上一词首专用键码；断言 Ctrl+Shift+左方向键后 Ctrl+C。
- R-0967 Y_OP 的 e 映射复制到词尾专用键码；断言 Ctrl+Shift+右方向键后 Ctrl+C。
- R-0968 Y_OP 的 j 映射复制到下一行专用键码；断言 Shift+下方向键后 Ctrl+C。
- R-0969 Y_OP 的 k 映射复制到上一行专用键码；断言 Shift+上方向键后 Ctrl+C。
- R-0970 Y_OP 的 l 映射复制当前字符专用键码；断言 Shift+右方向键后 Ctrl+C。
- R-0971 Y_OP 的零映射复制到行首专用键码；断言 Shift+Home 后 Ctrl+C。
- R-0972 Y_OP 的美元映射复制到行尾专用键码；断言 Shift+End 后 Ctrl+C。
- R-0973 Y_OP 的 G 映射复制到文档末专用键码；断言 Ctrl+Shift+End 后 Ctrl+C。
- R-0974 Y_OP 的 g 后 g 必须执行 ygg；断言 Ctrl+Shift+Home 后 Ctrl+C。
- R-0975 Y_OP 的 yy 必须补 Esc；断言 Esc 帧在 Ctrl+C 之后。
- R-0976 Y_OP 的 yy 必须回 NORMAL；断言层变 NORMAL。
- R-0977 Y_OP 的 yy 必须置行级寄存器；断言行级标志置位。
- R-0978 Y_OP 的 yw 必须置字符级寄存器；断言字符级标志置位。
- R-0979 Y_OP 的 yl 必须置字符级寄存器；断言字符级标志置位。
- R-0980 Y_OP 的三 yy 必须复制三行；断言选区覆盖三行。
- R-0981 Y_OP 的 Esc 必须回 NORMAL 并原样发 Esc。
- R-0982 Y_OP 的非目标键必须回 NORMAL 并重新识别；断言按 x 执行删除字符而不是复制。
- R-0983 Y_OP 不得修改文档内容；断言无 Ctrl+X 帧。
- R-0984 INDENT 由 Shift+句点进入且方向为加；断言层状态与方向。
- R-0985 INDENT 由 Shift+逗号进入且方向为减；断言层状态与方向。
- R-0986 INDENT 的右尖括号映射缩进专用键码；断言逐行发 Tab。
- R-0987 INDENT 的左尖括号映射反缩进专用键码；断言逐行发 Shift+Tab。
- R-0988 INDENT 的 w 映射缩进到词范围专用键码；断言先选范围再逐行 Tab。
- R-0989 INDENT 的 b 映射缩进到上一词专用键码；断言先选范围再逐行 Tab。
- R-0990 INDENT 的 e 映射缩进到词尾专用键码；断言先选范围再逐行 Tab。
- R-0991 INDENT 的 j 映射缩进到下一行专用键码；断言选两行后逐行 Tab。
- R-0992 INDENT 的 k 映射缩进到上一行专用键码；断言选两行后逐行 Tab。
- R-0993 INDENT 的三连右尖括号必须缩进三行；断言 Tab 出现三次。
- R-0994 INDENT 的三连左尖括号必须反缩进三行；断言 Shift+Tab 出现三次。
- R-0995 INDENT 的连按右尖括号必须只处理当前行；断言 Tab 出现一次。
- R-0996 INDENT 的连按左尖括号必须只处理当前行；断言 Shift+Tab 出现一次。
- R-0997 INDENT 的缩进必须用 Tab；断言无空格帧。
- R-0998 INDENT 的反缩进必须用 Shift+Tab；断言帧为 Shift+Tab 和弦。
- R-0999 INDENT 的每行必须一次 Tab；断言 N 行产生 N 次 Tab。
- R-1000 INDENT 的 Esc 必须回 NORMAL；断言层变 NORMAL 并原样发 Esc。
- R-1001 INDENT 的非目标键必须重新识别；断言按 x 执行删除。
- R-1002 INDENT 的数字必须退出为计数；断言右尖括号三 j 不缩进。
- R-1003 INDENT 的重复右尖括号必须保持方向；断言连按是缩进而不是反缩进。
- R-1004 INDENT 的重复左尖括号必须保持方向；断言连按是反缩进。
- R-1005 INDENT 的右尖括号后按左尖括号不得切换方向；断言按当前方向执行。
- R-1006 Z_OP 由 Shift+z 进入；断言层状态为 Z_OP。
- R-1007 Z_OP 的 Z 映射保存专用键码；断言 Ctrl+S 出现一次。
- R-1008 Z_OP 的 ZZ 必须保存；断言 Ctrl+S 帧对数量为一。
- R-1009 Z_OP 的三 ZZ 必须只保存一次；断言计数被丢弃。
- R-1010 Z_OP 的 Z 后按非 Z 必须回 NORMAL；断言层变 NORMAL。
- R-1011 Z_OP 的非 Z 键必须透传；断言按 F5 宿主收到 F5。
- R-1012 Z_OP 的 Esc 必须回 NORMAL；断言层变 NORMAL。
- R-1013 Z_OP 的小写 z 必须回 NORMAL；断言层变 NORMAL。
- R-1014 Z_OP 的数字必须回 NORMAL；断言层变 NORMAL。
- R-1015 三个操作符层的目标位置必须一致；断言同一位置对应同一目标。
- R-1016 三个操作符层的动作必须不同；断言删除用 Ctrl+X、复制用 Ctrl+C。
- R-1017 三个操作符层都必须支持 g 前缀；断言 dgg、cgg、ygg 都可执行。
- R-1018 三个操作符层都必须支持 Esc 原样发送；断言各产生一次 Esc。
- R-1019 三个操作符层都必须支持非目标键重新识别；断言各层按 x 都执行删除。
- R-1020 三个操作符层都不得残留计数；断言完成后计数为零。
- R-1021 操作符层进入必须保留计数；断言三后按 d 层内计数为三。
- R-1022 操作符层切换必须清计数；断言 d 后切 VISUAL 计数为零。
- R-1023 操作符层执行必须按计数展开；断言三 dw 的 Ctrl+Shift+右方向键出现三次。
- R-1024 操作符层执行必须只做一次编辑；断言三 dd 只有一个 Ctrl+X。
- R-1025 操作符层执行必须清物理修饰；断言 dd 帧无 Shift。
- R-1026 操作符层执行必须恢复修饰；断言命令后下一帧恢复用户修饰。
- R-1027 操作符层不得产生阻塞等待；断言源码中无等待调用。
- R-1028 操作符层不得排队；断言命令帧在按键事件内完成。
- R-1029 操作符层的动作上限必须为二百五十六；断言超限后停止。
- R-1030 操作符层的 dd 序列必须为 Home、Home、Shift+Down 乘 N 减一、Shift+End、Shift+右方向键、Ctrl+X；断言帧顺序逐项相等。
- R-1031 操作符层的 dd 中 Shift+Down 次数为 N 减一；断言 N 等于一时为零次。
- R-1032 操作符层的 dd 中 Shift+End 必须在 Shift+Down 之后；断言顺序正确。
- R-1033 操作符层的 dd 中 Shift+右方向键必须在 Shift+End 之后；断言顺序正确。
- R-1034 操作符层的 dd 中 Ctrl+X 必须最后；断言之后无编辑帧。
- R-1035 操作符层的 dw 中 Ctrl+Shift+右方向键次数为 N；断言 N 等于三时三次。
- R-1036 操作符层的 dj 中 Shift+Down 次数为 N；断言 N 等于三时三次。
- R-1037 操作符层的 dk 中 Shift+Up 次数为 N；断言 N 等于三时三次。
- R-1038 操作符层的 dl 中 Shift+右方向键次数为 N；断言 N 等于三时三次。
- R-1039 操作符层的 d0 必须用 Shift+Home；断言只出现一次。
- R-1040 操作符层的 d 美元必须用 Shift+End；断言只出现一次。
- R-1041 操作符层的 dG 必须用 Ctrl+Shift+End；断言只出现一次。
- R-1042 操作符层的 dgg 必须用 Ctrl+Shift+Home；断言只出现一次。
- R-1043 操作符层的 dgg 与 dG 必须不同；断言前者到文档首、后者到文档末。
- R-1044 操作符层的 dG 必须读影子 Shift 而不是层；断言 D_OP 下 Shift+G 执行 dG。
- R-1045 操作符层的 d 美元必须读影子 Shift；断言 D_OP 下 Shift+四执行删除到行尾。
- R-1046 操作符层的 c 美元必须读影子 Shift；断言 Shift+四执行修改到行尾。
- R-1047 操作符层的 y 美元必须读影子 Shift；断言 Shift+四执行复制到行尾。
- R-1048 操作符层的 cG 必须读影子 Shift；断言 Shift+G 执行修改到文档末。
- R-1049 操作符层的 yG 必须读影子 Shift；断言 Shift+G 执行复制到文档末。
- R-1050 操作符层的 dgg 必须读影子无 Shift；断言连按两次 g 执行 dgg。
- R-1051 操作符层的 dG 在无 Shift 时必须是 dg 前缀；断言只按 G 不执行 dG。
- R-1052 操作符层的 y 系列必须补 Esc；断言每个复制命令末尾有 Esc。
- R-1053 操作符层的 c 系列必须进 BASE；断言每个修改命令结束在 BASE。
- R-1054 操作符层的 d 系列必须回 NORMAL；断言每个删除命令结束在 NORMAL。
- R-1055 操作符层的 y 系列必须回 NORMAL；断言每个复制命令结束在 NORMAL。
- R-1056 操作符层的 INDENT 系列必须回 NORMAL；断言缩进后回 NORMAL。
- R-1057 操作符层的 Z 系列必须回 NORMAL；断言保存后回 NORMAL。
- R-1058 操作符层的所有命令必须清计数；断言完成后计数为零。
- R-1059 操作符层的所有命令必须清操作符层；断言完成后层不含三个操作符层。
- R-1060 操作符层的所有命令必须更新寄存器类型；断言删除与复制按类型置位。
- R-1061 操作符层的删除动作必须只写 Ctrl+X 而不写剪贴板；断言无 Ctrl+C 帧。
- R-1062 操作符层的 p 必须按寄存器类型定位；断言行级粘贴先发 End 与右方向键。

## 九、计数与执行表（158 条）

- R-1063 计数一至九必须只记计数不发帧；断言九次按键后帧计数不变。
- R-1064 计数必须是单个整数变量；断言不存在计数数组或栈。
- R-1065 计数初值必须为一；断言未按数字时命令按一次展开。
- R-1066 后按数字必须覆盖前值；断言三后按七得计数七。
- R-1067 数字不得累积；断言三后按四得计数四而不是三十四。
- R-1068 数字不得乘积；断言二后按三得计数三而不是六。
- R-1069 数字零必须不是计数；断言按零发 Home 且不改计数。
- R-1070 数字一必须可作计数；断言一 j 下移一行。
- R-1071 数字九必须可作计数；断言九 j 下移九行。
- R-1072 计数必须在命令执行后清零；断言三 j 后计数为零。
- R-1073 计数必须在 Esc 后清零；断言三后 Esc 计数为零。
- R-1074 计数必须在切模式后清零；断言三后 v 计数为零。
- R-1075 计数必须在进入操作符层时保留；断言三后 d 计数为三。
- R-1076 计数必须在进入 G 层时保留；断言三后 g 计数为三。
- R-1077 计数必须在进入 INDENT 时保留；断言三后右尖括号计数为三。
- R-1078 计数必须在进入 Z_OP 时丢失；断言三后 Z 计数为零。
- R-1079 计数必须在 vim 关闭时清零；断言关闭后计数为零。
- R-1080 计数必须在鼠标进入时清零；断言进入鼠标后计数为零。
- R-1081 计数必须在鼠标退出后仍为零；断言退出后计数为零。
- R-1082 计数不得由 G 或 gg 消费；断言三 G 只执行一次。
- R-1083 计数不得由 ZZ 消费；断言三 ZZ 只保存一次。
- R-1084 计数不得由 v 或 V 消费；断言三 v 进入可视且计数为零。
- R-1085 计数必须由 x 消费；断言三 x 删除三次。
- R-1086 计数必须由 u 消费；断言三 u 撤销三次。
- R-1087 计数必须由 p 消费；断言三 p 粘贴三次。
- R-1088 计数必须由 s 消费为范围；断言三 s 删除三个字符并只插一次文本。
- R-1089 计数必须由 S 消费为范围；断言三 S 删除三行并只插一次文本。
- R-1090 计数必须由 C 消费为范围；断言三 C 删除到行尾的范围。
- R-1091 计数必须由 D 消费为范围；断言三 D 删除三行到行尾。
- R-1092 计数必须由 Y 消费为行数；断言三 Y 复制三行。
- R-1093 计数必须由 i 消费为重复文本；断言三 i 后文本重复三遍。
- R-1094 计数必须由 a 消费为重复文本；断言三 a 后文本重复三遍。
- R-1095 计数必须由 I 消费为重复文本；断言三 I 后文本重复三遍。
- R-1096 计数必须由 A 消费为重复文本；断言三 A 后文本重复三遍。
- R-1097 计数必须由 o 消费为重复开行；断言三 o 开三行。
- R-1098 计数必须由 O 消费为重复开行；断言三 O 开三行。
- R-1099 计数必须由 j、k、h、l 消费；断言三 j 下移三行。
- R-1100 计数必须由 w、b、e 消费；断言三 w 前进三个词。
- R-1101 计数必须由 dd 消费为行数；断言三 dd 删三行。
- R-1102 计数必须由 yy 消费为行数；断言三 yy 复制三行。
- R-1103 计数必须由 cc 消费为行数；断言三 cc 改三行。
- R-1104 计数必须由连按右尖括号消费为行数；断言三次 Tab。
- R-1105 计数必须由连按左尖括号消费为行数；断言三次 Shift+Tab。
- R-1106 计数必须由 dw 消费为目标次数；断言三 dw 删除三个词。
- R-1107 计数必须由 d 美元消费；断言三 d 美元删除三行到行尾。
- R-1108 计数必须由 d0 消费；断言三 d0 删除三行到行首。
- R-1109 计数必须由 dG 消费；断言三 dG 删除到文档末。
- R-1110 计数必须由 dgg 消费；断言三 dgg 删除到文档首。
- R-1111 三 dd 必须按 N 减一展开 Shift+Down；断言三次删除时该帧为两次。
- R-1112 三 dj 必须按 N 展开 Shift+Down；断言三 dj 的该帧为三次。
- R-1113 三 dl 必须按 N 展开 Shift+右方向键；断言该帧为三次。
- R-1114 计数必须在插入录制中记录入口；断言三 i 录制包含入口。
- R-1115 插入录制上限必须为六十四键；断言超过六十四只插一遍。
- R-1116 插入录制溢出不得插一半；断言文本完整出现一次。
- R-1117 插入录制溢出仍必须补左方向键；断言光标补偿仍执行。
- R-1118 插入录制必须记录退格；断言输入 a 退格 b 后重放一致。
- R-1119 插入录制必须记录回车；断言输入 a 回车 b 后重放一致。
- R-1120 插入录制必须记录 Tab；断言输入 Tab 后重放一致。
- R-1121 插入录制必须记录字符键；断言输入 abc 后重放 abcabcabc。
- R-1122 插入录制必须在 Esc 停止；断言 Esc 后不再记录。
- R-1123 插入录制必须只重放 N 减一遍；断言三 i 重放两遍。
- R-1124 插入录制必须保留第一遍；断言用户输入只出现一次原始。
- R-1125 o 的每遍必须重发入口；断言三 o 的 Shift+Enter 出现三次。
- R-1126 O 的每遍必须重发入口；断言三 O 的 Shift+Enter 出现三次。
- R-1127 i 的每遍不得重发入口；断言三 i 的 Home 只出现一次。
- R-1128 a 的每遍不得重发入口；断言三 a 的 End 只出现一次。
- R-1129 I 的每遍不得重发入口；断言三 I 的 Home 只出现一次。
- R-1130 A 的每遍不得重发入口；断言三 A 的 End 只出现一次。
- R-1131 空插入 i 后 Esc 不得补左方向键；断言无左方向键帧。
- R-1132 空插入 o 后 Esc 不得补左方向键；断言无左方向键帧。
- R-1133 空插入 O 后 Esc 不得补左方向键；断言无左方向键帧。
- R-1134 空插入 a 后 Esc 必须补一个左方向键；断言一个左方向键帧。
- R-1135 空插入 A 后 Esc 必须补一个左方向键；断言一个左方向键帧。
- R-1136 非空插入必须补恰好一个左方向键；断言一个左方向键帧。
- R-1137 cc 或 S 的空行必须保留自身 Shift+Enter 与左方向键；断言不被光标补偿覆盖。
- R-1138 执行表必须为行首插入登记 Home；断言序列首帧为 Home。
- R-1139 执行表必须为行尾插入登记 End；断言序列首帧为 End。
- R-1140 执行表必须为下方开行登记 Home、Shift+Enter、Up；断言顺序正确。
- R-1141 执行表必须为粘贴登记 Ctrl+V；断言按下报告为单帧和弦。
- R-1142 执行表必须为撤销登记 Ctrl+Z 乘 N；断言三 u 三帧。
- R-1143 执行表必须为改字符登记 Shift+右方向键、Ctrl+X；断言顺序正确。
- R-1144 执行表必须为删除字符登记 Delete 乘 N；断言三 x 三次。
- R-1145 执行表必须为大写删除字符登记 Backspace 乘 N；断言三 X 三次。
- R-1146 执行表必须为前进词登记 Ctrl+右方向键乘 N；断言三 w 三次。
- R-1147 执行表必须为后退词登记 Ctrl+左方向键乘 N；断言三 b 三次。
- R-1148 执行表必须为词尾登记 Ctrl+右方向键乘 N；断言三 e 三次。
- R-1149 执行表必须为数字零登记 Home；断言按下报告只含该键且不拆帧。
- R-1150 执行表必须为美元登记 End；断言按下报告只含该键且不拆帧。
- R-1151 执行表必须为尖号登记 Home；断言按下报告只含该键且不拆帧。
- R-1152 执行表必须为大写 D 登记 Shift+End、Ctrl+X；断言顺序正确。
- R-1153 执行表必须为大写 C 登记 Shift+End、Ctrl+X 并进 BASE；断言末尾层为 BASE。
- R-1154 执行表必须为大写 Y 登记 Home、Home、Shift+Down、Ctrl+C、Esc、Up；断言顺序正确。
- R-1155 执行表必须为大写 S 登记 Home、Home、Shift+End、Shift+右方向键、Ctrl+X、Shift+Enter、左方向键；断言顺序正确。
- R-1156 执行表必须为大写 J 登记 End、Space、Delete、左方向键；断言顺序正确。
- R-1157 执行表必须为大写 P 登记 Ctrl+V；断言按下报告为单帧和弦。
- R-1158 执行表必须为大写 I 登记 Home；断言按下报告只含 Home 并进 BASE。
- R-1159 执行表必须为大写 A 登记 End；断言按下报告只含 End 并进 BASE。
- R-1160 执行表必须为大写 O 登记 Home、Shift+Enter、Up；断言顺序正确。
- R-1161 执行表必须为大写 W、B、E 登记 Ctrl 加方向键；断言与大小写目标一致。
- R-1162 执行表必须为大写 G 登记 Ctrl+End；断言按下报告为单帧和弦。
- R-1163 执行表必须为 gg 登记 Ctrl+Home；断言按下报告为单帧和弦。
- R-1164 执行表必须为可视 gg 登记 Ctrl+Shift+Home；断言按下报告为单帧和弦。
- R-1165 执行表必须为行选 gg 登记 Ctrl+Shift+Home；断言按下报告为单帧和弦。
- R-1166 执行表必须为保存登记 Ctrl+S；断言按下报告为单帧和弦。
- R-1167 执行表必须为翻页下登记 PageDown；断言帧无 Ctrl。
- R-1168 执行表必须为翻页上登记 PageUp；断言帧无 Ctrl。
- R-1169 执行表必须为计数一至九登记空序列；断言无帧。
- R-1170 执行表不得有未登记键码被层产出；断言层键码集合是表键码集合子集。
- R-1171 执行表不得有登记但层不产出的死键码；断言每个键码至少被一层引用。
- R-1172 执行表每个条目必须声明键数；断言测试可读取键数预算。
- R-1173 执行表每个条目必须声明是否进 BASE；断言模式字段完整。
- R-1174 执行表每个条目必须声明是否清计数；断言字段完整。
- R-1175 执行表的键数断言必须为常量；断言单次命令帧数等于表声明。
- R-1176 执行表的计数展开必须线性；断言帧数等于单次帧数乘计数。
- R-1177 执行表的计数展开不得嵌套；断言三 dd 不是三次 dd。
- R-1178 执行表不得使用阻塞等待；断言无等待调用。
- R-1179 执行表不得使用队列；断言无发送队列结构。
- R-1180 执行表不得跨事件延迟；断言命令在按下事件内完成。
- R-1181 执行表必须同步返回；断言发送调用返回时帧已产生。
- R-1182 执行表必须支持单报告和弦；断言 Ctrl+V 的按下报告为一帧。
- R-1183 执行表必须支持连续同键；断言重复发送每遍完整。
- R-1184 执行表必须在发键前清修饰；断言帧修饰不含用户修饰。
- R-1185 执行表必须在发键后恢复修饰；断言下一帧恢复。
- R-1186 执行表不得修改用户修饰状态；断言命令结束后修饰与命令前一致。
- R-1187 执行表不得把 Shift 带入大写命令帧；断言大写删除帧无 Shift。
- R-1188 执行表不得把 Ctrl 带入翻页帧；断言 Ctrl+f 帧无 Ctrl。
- R-1189 执行表必须把 Shift+Enter 当和弦；断言按下报告为单帧。
- R-1190 执行表必须把 Ctrl+Shift+End 当和弦；断言按下报告为单帧。
- R-1191 执行表必须把 Ctrl+X 当和弦；断言按下报告为单帧。
- R-1192 执行表的空序列必须产生零帧；断言计数键无帧。
- R-1193 执行表的单键序列必须产生两帧；断言 Home 两帧。
- R-1194 执行表的双键序列必须产生四帧；断言 Home、End 共四帧。
- R-1195 执行表的三动作序列必须产生六帧；断言 Home、End、Delete 共六帧。
- R-1196 执行表的七动作序列必须产生十四帧；断言十四帧。
- R-1197 执行表的多行命令必须按计数展开；断言六 dd 帧数为固定公式。
- R-1198 执行表的六 dd 帧数必须等于二加二加二乘五加二加二加二；断言算式成立。
- R-1199 执行表的 dw 帧数必须等于二乘计数加二；断言算式成立。
- R-1200 执行表的 dd 帧数不得随文档行数变化；断言同一计数结果固定。
- R-1201 执行表的键数预算必须写进断言；断言期望值不是魔数。
- R-1202 执行表的键数算错必须导致测试失败；断言少发一帧即红。
- R-1203 执行表的多发键必须失败；断言多一帧即红。
- R-1204 执行表的顺序错误必须失败；断言换序即红。
- R-1205 执行表的修饰错误必须失败；断言漏清 Shift 即红。
- R-1206 执行表的层错误必须失败；断言结束层错即红。
- R-1207 执行表的计数错误必须失败；断言计数未清即红。
- R-1208 执行表的漏键必须失败；断言缺任一帧即红。
- R-1209 执行表的重复键必须失败；断言多一次 Ctrl+X 即红。
- R-1210 执行表的空转断言必须被变异门禁杀死；断言变异体失败。
- R-1211 执行表不得依赖宿主应用；断言只断言帧。
- R-1212 执行表的改动必须先改文档再改测试；断言提交含文档变更。
- R-1213 执行表条目必须与层键码一一对应；断言不存在需要读上一键才能决定序列的条目。
- R-1214 执行表不得保存跨命令状态；断言命令结束后除计数与寄存器类型外无残留。
- R-1215 执行表不得因宿主不同改变序列；断言同一键码在任何宿主配置下帧相同。
- R-1216 执行表的每个条目必须可在无屏幕条件下判定；断言不需要读取宿主文本。
- R-1217 字符级 p 必须先右移一格再粘贴；断言 Ctrl+V 前有右方向键。
- R-1218 字符级 P 必须直接粘贴；断言 Ctrl+V 前无方向键。
- R-1219 行级 p 必须先发 End 与右方向键再粘贴；断言顺序正确。
- R-1220 行级 P 必须直接粘贴；断言无前置移动。

## 十、运行时影子（Alt / GUI / 鼠标 / dgg）（109 条）

- R-1221 影子必须记录左右 Ctrl 的物理状态；断言左右分别置位。
- R-1222 影子必须记录左右 Shift 的物理状态；断言左右分别置位。
- R-1223 影子必须记录左右 Alt 的物理状态；断言左右分别置位。
- R-1224 影子必须记录左右 GUI 的物理状态；断言左右分别置位。
- R-1225 影子必须在按键处理入口更新；断言按键事件后影子立即变化。
- R-1226 影子必须按物理位置判断是否修饰键；断言同一键码在不同位置不误判。
- R-1227 被吞掉的修饰键必须进影子；断言 NORMAL 吞掉左 Shift 后影子仍有 Shift。
- R-1228 被吞掉的修饰键必须能被查询；断言 Esc 判定可读到。
- R-1229 LM 产生的修饰必须进影子；断言 LM 层激活时影子有对应位。
- R-1230 影子必须在 release 清位；断言松开后位为零。
- R-1231 影子不得因层切换丢失；断言切层后影子保持。
- R-1232 影子不得因 vim 关闭丢失；断言关闭后物理修饰仍被记录。
- R-1233 影子不得产生宿主帧；断言更新影子时帧计数不变。
- R-1234 影子必须与系统修饰状态区分；断言被吞修饰在系统状态为零但影子非零。
- R-1235 影子必须在鼠标退出时清理鼠标键状态；断言无残留。
- R-1236 影子必须支持 Alt 透传判断；断言按住左 Alt 时字母发 BASE 值。
- R-1237 按住右 Alt 短按必须进入鼠标；断言不误判为透传。
- R-1238 Alt 透传必须让命令键发 BASE 值；断言 Alt+d 发 Alt+d 且层仍为 NORMAL。
- R-1239 Alt 透传必须让 h 保持方向键；断言 Alt+h 发 Alt+左方向键。
- R-1240 Alt 透传必须让 j 保持方向键；断言 Alt+j 发 Alt+下方向键。
- R-1241 Alt 透传必须让 k 保持方向键；断言 Alt+k 发 Alt+上方向键。
- R-1242 Alt 透传必须让 l 保持方向键；断言 Alt+l 发 Alt+右方向键。
- R-1243 Alt 透传必须让数字发 BASE 值；断言 Alt+三 发 Alt+三且计数为零。
- R-1244 Alt 透传必须让 x 发 BASE 值；断言 Alt+x 发 Alt+x 且无 Delete 帧。
- R-1245 Alt 透传必须让 Enter 透传；断言 Alt+Enter 发 Alt+Enter。
- R-1246 Alt 透传必须让 F5 透传；断言 Alt+F5 发 Alt+F5。
- R-1247 GUI 透传必须让字母发 BASE 值；断言 GUI+c 发 GUI+c。
- R-1248 GUI 透传必须让 h 保持方向键；断言 GUI+h 发 GUI+左方向键。
- R-1249 GUI 透传必须让数字发 BASE 值；断言 GUI+三 发 GUI+三且计数为零。
- R-1250 GUI 透传必须让 x 发 BASE 值；断言 GUI+x 发 GUI+x 且无 Delete 帧。
- R-1251 GUI 透传必须让 d 发 BASE 值；断言 GUI+d 发 GUI+d 且层仍为 NORMAL。
- R-1252 Alt 与 GUI 同按必须都透传；断言帧含两位。
- R-1253 Alt 与 Ctrl 同按必须保留两个修饰；断言 Alt+Ctrl+c 发 Alt+Ctrl+c。
- R-1254 Shift 与 Alt 同按必须保留两个修饰；断言 Shift+Alt+d 发 Alt+大写 D 且不执行删除。
- R-1255 影子必须用于 Shift+Esc 快照；断言按下时记录后松开不重读。
- R-1256 先松 Shift 再松 Esc 必须仍判 Shift 按下；断言发波浪号。
- R-1257 先松 Esc 再松 Shift 必须按快照判定；断言发波浪号。
- R-1258 Shift+Esc 快照必须区分左右；断言左 Shift 发波浪号、右 Shift 发反引号。
- R-1259 右 Shift+Esc 必须剥离右 Shift；断言帧无 Shift。
- R-1260 左 Shift+Esc 必须把 Shift 用于波浪号；断言帧为波浪号且无 Shift。
- R-1261 影子必须用于 Caps 组合；断言 Caps+c 发 Ctrl+c。
- R-1262 影子必须用于鼠标 Shift+J；断言按住 Shift 时 J 发滚轮下。
- R-1263 影子必须用于鼠标 Shift+K；断言按住 Shift 时 K 发滚轮上。
- R-1264 鼠标内 Shift 按下必须吞掉；断言宿主收不到 Shift。
- R-1265 鼠标内 Shift 必须记入影子；断言 J 可读到 Shift。
- R-1266 鼠标内左 Shift 必须不退出；断言层仍为 MOUSE。
- R-1267 鼠标内右 Shift 必须不退出；断言层仍为 MOUSE。
- R-1268 鼠标内进入前已按住的 Shift 必须透传；断言帧含 Shift。
- R-1269 鼠标内 Shift+J 必须发滚轮而不是指针；断言帧为滚轮下。
- R-1270 鼠标内 Shift+K 必须发滚轮而不是指针；断言帧为滚轮上。
- R-1271 鼠标内无 Shift 的 J 必须发指针下；断言帧为鼠标下移。
- R-1272 鼠标内无 Shift 的 K 必须发指针上；断言帧为鼠标上移。
- R-1273 鼠标内 Shift+J 的帧不得含 Shift；断言滚轮帧无 Shift。
- R-1274 鼠标内 Shift+J 必须保持 Shift 影子；断言后续 K 仍为滚轮上。
- R-1275 鼠标内 Shift 松开后 J 必须恢复指针；断言帧为指针下移。
- R-1276 影子必须用于 dgg 的第一次 g 记录；断言 D_OP 按 g 后记录标志。
- R-1277 dgg 的第二次 g 必须执行 dgg；断言 Ctrl+Shift+Home 出现。
- R-1278 dgg 必须与 dG 区分；断言无 Shift 时不到文档末。
- R-1279 dG 必须读影子 Shift；断言 Shift+G 执行 dG。
- R-1280 d 美元必须读影子 Shift；断言 Shift+四执行删除到行尾。
- R-1281 c 美元必须读影子 Shift；断言 Shift+四执行修改到行尾。
- R-1282 y 美元必须读影子 Shift；断言 Shift+四执行复制到行尾。
- R-1283 cG 必须读影子 Shift；断言 Shift+G 执行修改到文档末。
- R-1284 yG 必须读影子 Shift；断言 Shift+G 执行复制到文档末。
- R-1285 dgg 必须读影子无 Shift；断言连按 g 执行 dgg。
- R-1286 D_OP 的 g 第一次必须不发帧；断言按 g 零帧。
- R-1287 D_OP 的 g 第二次必须发帧；断言第二个 g 有帧。
- R-1288 D_OP 的 g 后 Esc 必须清标志；断言回 NORMAL 后标志为零。
- R-1289 D_OP 的 g 后切层必须清标志；断言切层后标志为零。
- R-1290 影子必须支持 dG 在 Alt 按住时仍执行；断言 Alt 不影响 Shift 判定。
- R-1291 影子必须支持 d 美元在 GUI 按住时仍执行；断言 GUI 不影响 Shift 判定。
- R-1292 影子必须支持鼠标 Shift+J 在 Caps 按住时仍执行；断言 Caps 不干扰。
- R-1293 影子必须在扫描中保持稳定；断言两次扫描读取相同值。
- R-1294 影子必须按事件更新而不是按扫描更新；断言无扫描也能更新。
- R-1295 影子必须支持同时多个修饰；断言 Ctrl、Shift、Alt、GUI 四位都在。
- R-1296 影子必须支持松开其中一个；断言其余位保持。
- R-1297 影子必须支持快速按放；断言一毫秒内按放仍被记录后清除。
- R-1298 影子必须支持重复按下同一修饰；断言不重复置位。
- R-1299 影子必须支持左右同按；断言两位都置位。
- R-1300 影子不得把非修饰键记入；断言按 a 后影子不变。
- R-1301 影子不得把层键码当修饰；断言专用键码不影响影子。
- R-1302 影子不得把鼠标键当修饰；断言鼠标左键不影响影子。
- R-1303 影子必须用于判断鼠标退出修饰；断言 Ctrl 按下即退出。
- R-1304 鼠标内 Ctrl 退出必须重新识别 Ctrl；断言退出后 Ctrl+c 发 Ctrl+c。
- R-1305 鼠标内 Alt 退出必须重新识别 Alt；断言退出后 Alt+c 发 Alt+c。
- R-1306 鼠标内 GUI 退出必须重新识别 GUI；断言退出后 GUI+c 发 GUI+c。
- R-1307 鼠标内其它键退出必须重新识别；断言按 a 退出后插入 a。
- R-1308 鼠标内 Shift 不得触发退出；断言 Shift 不退出。
- R-1309 鼠标退出必须松开所有鼠标键；断言左键与右键都抬起。
- R-1310 鼠标退出必须松开指针；断言无残留移动。
- R-1311 鼠标退出必须松开滚轮；断言无残留滚动。
- R-1312 影子状态必须可由测试钩子读取；断言读取不影响行为。
- R-1313 影子状态必须写入证据；断言证据含影子时间轴。
- R-1314 影子变化不得产生帧；断言变化前后帧计数不变。
- R-1315 影子必须覆盖八个物理修饰位；断言位掩码宽度足够。
- R-1316 影子必须能区分 LM 修饰与物理修饰；断言两者都置位但来源可查。
- R-1317 影子必须在 vim 关闭时仍更新；断言关闭后按 Shift 影子置位。
- R-1318 影子必须在 vim 关闭时不参与判定；断言关闭后 Shift+a 发 A 由 BASE 完成。
- R-1319 影子必须支持 Insert 下的 Shift+Esc；断言左 Shift 发波浪号。
- R-1320 影子必须支持 Normal 下 Alt 透传；断言 Alt+c 发 Alt+c。
- R-1321 鼠标层 h 映射指针左移；断言产生鼠标左移帧。
- R-1322 鼠标层 j 映射指针下移；断言产生鼠标下移帧。
- R-1323 鼠标层 k 映射指针上移；断言产生鼠标上移帧。
- R-1324 鼠标层 l 映射指针右移；断言产生鼠标右移帧。
- R-1325 鼠标层上方向键映射滚轮上；断言产生滚轮上帧。
- R-1326 鼠标层下方向键映射滚轮下；断言产生滚轮下帧。
- R-1327 鼠标层 Enter 映射鼠标右键；断言产生右键按下与抬起帧。
- R-1328 鼠标层 Space 短按映射左键单击；断言产生左键按下与抬起帧。
- R-1329 右 Alt 按下不得触发鼠标退出；断言按住右 Alt 期间层仍为 MOUSE。

## 十一、Esc 四情况与宽限期（80 条）

- R-1330 Insert 宽窗外按 Esc 必须切 NORMAL；断言层变 NORMAL。
- R-1331 Insert 宽窗外按 Esc 必须零帧；断言宿主无 Esc。
- R-1332 Insert 宽窗外长按五秒仍切 NORMAL；断言结果与短按相同。
- R-1333 Insert 宽窗内短于二百毫秒必须发真 Esc；断言宿主收到 Esc。
- R-1334 Insert 宽窗内短按必须留在 Insert；断言层仍为 BASE。
- R-1335 Insert 宽窗内短按必须重置窗口；断言过期时刻后移。
- R-1336 Insert 宽窗内恰好二百毫秒必须切 NORMAL；断言层变 NORMAL。
- R-1337 Insert 宽窗内恰好二百毫秒必须零帧；断言无 Esc 帧。
- R-1338 Insert 宽窗内恰好二百毫秒必须清窗口；断言窗口为零。
- R-1339 Insert 宽窗内二百零一毫秒必须切 NORMAL；断言层变 NORMAL。
- R-1340 Insert 宽窗内一百九十九毫秒必须发 Esc；断言宿主收到 Esc。
- R-1341 Normal 空闲按 Esc 必须发真 Esc；断言 Esc 帧对存在。
- R-1342 Normal 空闲按 Esc 必须进 Insert；断言层变 BASE。
- R-1343 Normal 空闲按 Esc 必须开三秒窗口；断言窗口非零。
- R-1344 Normal 空闲按 Esc 必须亮橙；断言状态色为橙。
- R-1345 Normal 有计数时按 Esc 必须按当前状态处理；断言先清计数再判定。
- R-1346 VISUAL 按 Esc 必须回 NORMAL；断言层变 NORMAL。
- R-1347 VISUAL 按 Esc 必须补恰好一个 Esc；断言 Esc 帧对数量为一。
- R-1348 VISUAL 按 Esc 不得补零个；断言帧数不为零。
- R-1349 VISUAL 按 Esc 不得补两个；断言帧数不为四。
- R-1350 VISUAL_LINE 按 Esc 必须回 NORMAL；断言层变 NORMAL。
- R-1351 VISUAL_LINE 按 Esc 必须补恰好一个 Esc；断言一帧对。
- R-1352 操作符层按 Esc 必须回原模式；断言层变 NORMAL。
- R-1353 操作符层按 Esc 必须原样发 Esc；断言宿主收到一次 Esc。
- R-1354 操作符层按 Esc 不得被吞；断言按下与抬起都发出。
- R-1355 G 层按 Esc 必须回原模式；断言层变 NORMAL。
- R-1356 G 层按 Esc 必须不消费；断言 Esc 继续走 Esc 判定。
- R-1357 G 层按 Esc 后必须发真 Esc；断言宿主收到 Esc。
- R-1358 G 层按 Esc 后必须进 Insert；断言层变 BASE。
- R-1359 Esc 的物理按下不得直接透传；断言宿主帧中的 Esc 只能由抬起判定后的成对发送产生。
- R-1360 Esc 按下必须记时间戳；断言判定使用该时间戳。
- R-1361 Esc 按下必须记当时模式；断言判定使用该模式。
- R-1362 Esc 抬起必须成对吞；断言无孤儿抬起。
- R-1363 Esc 判定必须只在抬起完成；断言按下时不切层。
- R-1364 Esc 判定不得依赖周期钩子；断言无扫描也能判定。
- R-1365 Esc 长按期间按其它键不得取消判定；断言抬起仍按原时长。
- R-1366 Esc 按下与抬起之间关闭 vim 必须丢弃判定；断言抬起被吞且无帧。
- R-1367 关闭 vim 后 Esc 抬起不得切模式；断言层为 BASE。
- R-1368 Shift+Esc 判定必须用按下快照；断言抬起不重读当前修饰。
- R-1369 先松 Shift 再松 Esc 必须仍判 Shift；断言发波浪号。
- R-1370 左 Shift+Esc 必须发波浪号；断言帧为波浪号。
- R-1371 右 Shift+Esc 必须发反引号；断言帧为反引号。
- R-1372 右 Shift+Esc 必须剥离 Shift；断言帧无 Shift。
- R-1373 Shift+Esc 仅在 Insert 生效；断言 Normal 下 Shift+Esc 发 Esc。
- R-1374 Shift+Esc 不得在 VISUAL 生效；断言 VISUAL 下发 Esc 并退出选区。
- R-1375 Shift+Esc 不得在操作符层生效；断言 D_OP 下发 Esc。
- R-1376 按住 Fn 时 Esc 必须归键盘；断言短按无功能。
- R-1377 按住 Fn 时 Esc 长按三秒必须触发 EEPROM reset；断言 reset 计数为一。
- R-1378 按住 Fn 时 Esc 不得进入 vim 判定；断言层不变。
- R-1379 Fn+Esc 短按不得产生 Esc 帧；断言宿主无帧。
- R-1380 Esc 宽限只由 Normal 空闲 Esc 开启；断言 i 后按 Esc 不开窗。
- R-1381 i 进 Insert 必须无宽限；断言随后 Esc 切 NORMAL。
- R-1382 a 进 Insert 必须无宽限；断言随后 Esc 切 NORMAL。
- R-1383 o 进 Insert 必须无宽限；断言随后 Esc 切 NORMAL。
- R-1384 Caps 开 vim 必须无宽限；断言随后 Esc 切 NORMAL。
- R-1385 开机必须无宽限；断言第一次 Esc 切 NORMAL。
- R-1386 cc 后进 Insert 必须无宽限；断言随后 Esc 切 NORMAL。
- R-1387 大写 C 后进 Insert 必须无宽限；断言随后 Esc 切 NORMAL。
- R-1388 s 后进 Insert 必须无宽限；断言随后 Esc 切 NORMAL。
- R-1389 宽限期内再按 Esc 必须重置窗口；断言新过期时刻正确。
- R-1390 宽限期内再按 Esc 必须发真 Esc；断言宿主收到 Esc。
- R-1391 宽限期内再按 Esc 必须留 Insert；断言层仍 BASE。
- R-1392 宽限期过期后按 Esc 必须切 NORMAL；断言层变 NORMAL。
- R-1393 宽限期过期后按 Esc 必须零帧；断言无 Esc。
- R-1394 宽限期窗口必须用三十二位时间；断言六五五三六毫秒不复活。
- R-1395 宽限期不得在六五五三六毫秒回绕后复活；断言过期后按 Esc 切 NORMAL。
- R-1396 宽限期过期必须清窗口；断言窗口为零。
- R-1397 宽限期过期必须灭橙；断言颜色回绿。
- R-1398 宽限期内颜色必须为橙；断言橙覆盖绿。
- R-1399 宽限期外颜色必须为绿；断言超过三秒为绿。
- R-1400 橙只由 Normal 空闲 Esc 开启；断言其它路径不亮橙。
- R-1401 Esc 判定必须清计数；断言按三后 Esc 计数为零。
- R-1402 Esc 判定必须丢弃未完成操作符；断言 d 后 Esc 不删。
- R-1403 Esc 判定必须丢弃未完成前缀；断言 g 后 Esc 不跳转。
- R-1404 Esc 在鼠标模式必须触发退出；断言层回原模式。
- R-1405 Esc 在鼠标模式退出必须不发 Esc；断言无 Esc 帧。
- R-1406 Esc 在鼠标模式退出必须松开鼠标键；断言无残留。
- R-1407 Esc 在 Fn 层必须被 Fn 规则拦截；断言不发 Esc。
- R-1408 Esc 必须支持重复快速按；断言每次结果确定。
- R-1409 Esc 的时长必须用注入时钟；断言不依赖真实时间。

## 十二、边界、变异、流程（88 条）

- R-1410 层号零必须可用；断言 BASE 为零的配置通过。
- R-1411 层号十五必须可用；断言某层为十五的配置通过。
- R-1412 层号十六必须被拒绝；断言配置失败。
- R-1413 层号重复必须被拒绝；断言启动失败。
- R-1414 十六层必须全部可达；断言可达性检查通过。
- R-1415 十七层必须编译失败；断言构建失败。
- R-1416 消费栈深度必须为八；断言第九个不压入。
- R-1417 消费栈满必须放行；断言第九个键的松开正常发出。
- R-1418 消费栈必须按物理位置匹配；断言跨层松开正确。
- R-1419 不得开启严格层释放宏；断言构建配置无该宏。
- R-1420 不得使用不缓存的按键处理接口；断言源码无该调用。
- R-1421 动作上限必须为二百五十六；断言超限停止。
- R-1422 录制上限必须为六十四；断言超限只插一遍。
- R-1423 不得有发送队列；断言无队列结构。
- R-1424 不得使用阻塞等待；断言源码无等待调用。
- R-1425 必须使用三十二位计时；断言源码无十六位调用。
- R-1426 必须使用单报告和弦；断言 Ctrl+V 一帧。
- R-1427 必须清修饰再发键；断言帧无用户修饰。
- R-1428 必须恢复修饰；断言命令结束后的系统修饰掩码等于命令前的掩码。
- R-1429 每条命令键数必须可计算；断言测试含键数断言。
- R-1430 键数算错必须红；断言少发即失败。
- R-1431 多发键必须红；断言多一帧即失败。
- R-1432 顺序错误必须红；断言换序即失败。
- R-1433 修饰错误必须红；断言漏清即失败。
- R-1434 层错误必须红；断言结束层错即失败。
- R-1435 计数错误必须红；断言未清即失败。
- R-1436 漏键必须红；断言缺帧即失败。
- R-1437 重复键必须红；断言多一次即失败。
- R-1438 变异门禁必须杀死空转断言；断言变异体失败。
- R-1439 每个用例必须先红后绿；断言红灯提交存在。
- R-1440 红灯必须因功能缺失；断言不是测试写错。
- R-1441 不得用故意写错测试制造红灯；断言红灯原因可解释。
- R-1442 make test 必须全绿；断言退出码为零。
- R-1443 make glue-test 必须全绿；断言退出码为零。
- R-1444 功能套件必须全绿；断言失败数为零。
- R-1445 矩阵测试必须无新增失败；断言新增失败数为零。
- R-1446 跳过用例不算通过；断言跳过数为零。
- R-1447 测试必须可重复；断言连续两次结果相同。
- R-1448 测试必须无网络依赖；断言离线可运行。
- R-1449 测试必须无外设依赖；断言无设备节点访问。
- R-1450 测试必须注入时钟；断言无真实等待。
- R-1451 测试必须保存证据；断言证据目录非空。
- R-1452 证据必须含帧序列；断言可复现。
- R-1453 证据必须含层变化；断言可对齐。
- R-1454 证据必须含计数变化；断言可定位。
- R-1455 证据必须含影子变化；断言可审计。
- R-1456 每条规则必须被用例引用；断言覆盖报告无孤立规则。
- R-1457 每个分支必须有正常与边界用例；断言分支覆盖无空缺。
- R-1458 评审必须全分支覆盖；断言缺一分支即不通过。
- R-1459 评审不通过必须补写；断言补写后重评。
- R-1460 补写必须只补缺失；断言不全盘重来。
- R-1461 三路并行必须各写完整规则；断言三份都存在。
- R-1462 合并必须不去重；断言并集保留。
- R-1463 冲突必须按规格裁决；断言标注冲突裁决。
- R-1464 文档先行；断言改代码前有文档变更。
- R-1465 规格文档修改必须人工确认；断言有确认记录。
- R-1466 规格文档修改后必须立即提交；断言工作区干净。
- R-1467 实现必须与文档一致；断言偏差被记录。
- R-1468 已知偏差必须被测试记录；断言偏差用例存在。
- R-1469 偏差不得静默扩大；断言偏差清单受控。
- R-1470 vim 关闭必须强制 BASE；断言层为 BASE。
- R-1471 vim 关闭必须清计数；断言计数为零。
- R-1472 vim 关闭必须清窗口；断言窗口为零。
- R-1473 vim 关闭必须清影子使用；断言按键按 BASE。
- R-1474 vim 开启必须从 BASE；断言层为 BASE。
- R-1475 vim 开启必须无宽限；断言第一次 Esc 切 NORMAL。
- R-1476 开机必须 vim 关闭；断言颜色为红。
- R-1477 开机必须无挂起状态；断言计数、窗口、操作符都为零。
- R-1478 鼠标退出必须重识别触发键；断言按 a 插入 a。
- R-1479 鼠标退出必须回原层；断言从 VISUAL 进入回 VISUAL。
- R-1480 鼠标退出必须无残留；断言无按下的鼠标键。
- R-1481 Fn 优先于 vim；断言 Fn+d 不进 D_OP。
- R-1482 Fn 释放必须放行；断言层关闭。
- R-1483 Fn 层不得卡住；断言松开后按键正常。
- R-1484 前缀层不得有超时；断言十秒后仍可 gg。
- R-1485 操作符层不得有超时；断言十秒后仍可 dd。
- R-1486 可视层不得有超时；断言十秒后仍可 d。
- R-1487 宽限期必须有超时；断言三秒后过期。
- R-1488 二百毫秒判定必须有超时；断言长按补发。
- R-1489 所有超时必须可注入测试；断言无真实等待。
- R-1490 点重复必须不实现；断言按句点零帧且不重复上次修改。
- R-1491 替换模式必须不实现；断言按大写 R 零帧。
- R-1492 宏与寄存器前缀必须不实现；断言按 at 与双引号零帧。
- R-1493 命令行必须不实现；断言 Normal 下按冒号零帧。
- R-1494 标记跳转必须不实现；断言按 m 零帧。
- R-1495 屏幕行移动必须不实现；断言 g 后按 j 不执行屏幕行移动。
- R-1496 段落移动必须不实现；断言按左花括号零帧。
- R-1497 搜索下一项必须不实现；断言按 n 零帧。

## 统计

- 一、宿主帧模型与断言规范：107 条
- 二、时间确定性（200ms / 3s / 32bit）：98 条
- 三、16 层与触发方式：183 条
- 四、NORMAL 层：144 条
- 五、SHIFT 层（大写与符号）：126 条
- 六、CTRL / Caps：90 条
- 七、VISUAL / VISUAL_LINE：150 条
- 八、操作符层 D / C / Y / INDENT / Z：164 条
- 九、计数与执行表：158 条
- 十、运行时影子（Alt / GUI / 鼠标 / dgg）：109 条
- 十一、Esc 四情况与宽限期：80 条
- 十二、边界、变异、流程：88 条
- 合计：1497 条，分 12 组。

RULES: total=1497 groups=12



---

# 稿 C（1277 条）

# qmk-vim-fn 完整测试规则（16 层规格，C 版）

判定约定：每条规则给出可执行输入、可观察期望与具体断言；编号从 R-0001 起连续，共 12 组。所有规则以 16 层权威层表为准，不引入旧版多前缀层、状态机引擎概念。宿主帧指一次 USB 键盘报告（mods 位图 + keys 列表），鼠标报告单列。

## G1 宿主帧模型与断言规范

- R-0001 输入：新建空宿主帧记录并初始化测试夹具；期望：记录中没有任何报告；断言：frame_count()==0 且不发送空报告。
- R-0002 输入：打开键盘模拟器并接上一次按键；期望：每个 USB 键盘报告被记录为一项 host_frame(mods,keys,time)；断言：记录项字段完整且可逐帧比对。
- R-0003 输入：执行任一零帧命令；期望：命令前后 frame_count 不变；断言：没有 keys 为空的报告被追加。
- R-0004 输入：调用 vim_emit_key(KC_DEL)；期望：产生两帧；断言：第 1 帧 keys 含 Delete，第 2 帧 keys 不含 Delete。
- R-0005 输入：调用 vim_emit_key(KC_DEL)；期望：press 帧先于 release 帧；断言：帧索引 0 为按下、索引 1 为抬起。
- R-0006 输入：执行单个 tap 命令；期望：按下与抬起使用同一键码；断言：两帧的 keys 集合相同且各出现一次。
- R-0007 输入：执行 VIM_OP_ZZ；期望：Ctrl 与 S 在同一帧；断言：该帧 mods 含 LCTL 且 keys 含 S。
- R-0008 输入：执行 VIM_GG_VIS；期望：Ctrl、Shift 与 Home 合为一份报告；断言：单帧 mods 含 LCTL 与 LSFT 且 keys 为 Home。
- R-0009 输入：执行 VIM_X 后检查 release 帧；期望：Delete 不在 release 帧的 keys 中；断言：release 帧 keys 不含 Delete。
- R-0010 输入：一条命令任一帧的按键集合；期望：非修饰键不超过 6 个；断言：len(keys)<=6。
- R-0011 输入：构造 mods 位图；期望：按 QMK 位序解释；断言：bit0=LCTL、bit1=LSFT、bit2=LALT、bit3=LGUI、bit4=RCTL、bit5=RSFT、bit6=RALT、bit7=RGUI。
- R-0012 输入：比较帧 mods 与期望 mods；期望：只比较定义位；断言：按位与结果等于期望位，不比较无关位。
- R-0013 输入：用户按住左 Shift 时执行 VIM_X；期望：发键前清掉物理修饰；断言：Delete 按下帧 mods 的 LSFT 位为 0。
- R-0014 输入：用户按住左 Ctrl 执行 VIM_X 后松开命令；期望：命令结束后恢复物理修饰；断言：后续普通键帧 mods 含 LCTL。
- R-0015 输入：执行清修饰与恢复修饰；期望：两者本身不产生报告；断言：帧数不因清修饰或恢复修饰而增加。
- R-0016 输入：用户按住左 Shift 执行 VIM_X；期望：宿主收到无 Shift 的 Delete；断言：两帧 mods 均不含 LSFT。
- R-0017 输入：用户按住左 Ctrl 执行 VIM_W；期望：只发执行表要求的 Ctrl+Right；断言：帧 mods 为 LCTL 且不重复置位。
- R-0018 输入：用户按住左 Alt 执行 VIM_D_UPPER；期望：宿主收不到 Alt；断言：命令两帧 mods 均不含 LALT。
- R-0019 输入：执行任意多 tap 命令；期望：帧序中的键码顺序与执行表一致；断言：keys 序列逐项匹配执行表。
- R-0020 输入：扫描一次测试运行的所有帧；期望：只出现执行表登记过的宿主键；断言：帧键码集合是执行表宿主键集合的子集。
- R-0021 输入：执行表登记的每个 tap；期望：都有且只有一组 press/release；断言：每个 tap 的按下与抬起各出现一次。
- R-0022 输入：执行无内部修饰的 tap 序列；期望：帧数可预测；断言：frame_count()==2×tap 数。
- R-0023 输入：执行含内部 Shift 保持的序列；期望：mod 变化不单独成帧；断言：帧数只按 key 事件计数。
- R-0024 输入：执行 VIM_X 且 count=1；期望：删一个字符；断言：恰好 2 帧且键为 Delete。
- R-0025 输入：执行 VIM_X 且 count=3；期望：删三个字符；断言：恰好 6 帧且 Delete 出现三次按下。
- R-0026 输入：执行 VIM_U 且 count=2；期望：撤销两次；断言：恰好 4 帧且 Ctrl+Z 出现两次。
- R-0027 输入：执行 VIM_CTRL_F；期望：清 Ctrl 后翻页；断言：恰好 2 帧且键为 PageDown、mods 无 LCTL。
- R-0028 输入：执行 VIM_CTRL_B；期望：清 Ctrl 后翻页；断言：恰好 2 帧且键为 PageUp、mods 无 LCTL。
- R-0029 输入：执行 VIM_GG；期望：到文档首；断言：恰好 2 帧且键为 Home、mods 含 LCTL。
- R-0030 输入：执行 VIM_GG_VIS；期望：扩选到文档首；断言：恰好 2 帧且键为 Home、mods 含 LCTL 与 LSFT。
- R-0031 输入：执行 VIM_OP_ZZ；期望：保存；断言：恰好 2 帧且键为 S、mods 含 LCTL。
- R-0032 输入：按数字 1 产生 VIM_1；期望：只记计数；断言：该键零帧。
- R-0033 输入：按数字 9 产生 VIM_9；期望：只记计数；断言：该键零帧。
- R-0034 输入：在 NORMAL 按未定义字母 m；期望：被吞；断言：该按键零帧。
- R-0035 输入：在 NORMAL 按未定义符号 ;；期望：被吞；断言：该按键零帧。
- R-0036 输入：在 Insert 按 Esc 切到 Normal；期望：不向宿主发键；断言：该 Esc 的按下与抬起合计零帧。
- R-0037 输入：任一被吞键的抬起事件；期望：不泄漏孤儿 release；断言：该抬起零帧。
- R-0038 输入：任一被吞键的按下与抬起；期望：宿主完全看不到；断言：两事件均不出现在帧记录的 keys 中。
- R-0039 输入：一个被吞的按下事件；期望：记录可追踪；断言：消费栈新增一项物理行列位置。
- R-0040 输入：被吞键的抬起到达；期望：在栈中命中并消费；断言：该项出栈且抬起零帧。
- R-0041 输入：未被消费的普通键抬起；期望：正常放行；断言：宿主收到一帧含该键抬起的报告。
- R-0042 输入：同一物理键按下时在 A 层、抬起时在 B 层；期望：仍能匹配；断言：按物理行列匹配成功且抬起被吞。
- R-0043 输入：按下后立即切层再松开同一键；期望：不漏 release；断言：抬起被消费且宿主无孤儿事件。
- R-0044 输入：同一物理位置在栈中已存在时再次按下；期望：不重复压栈；断言：栈中该位置只有一项。
- R-0045 输入：连续吞下 8 个不同物理键；期望：全部入栈；断言：栈深度为 8。
- R-0046 输入：栈已满 8 项时再吞第 9 个键的按下；期望：不再压入；断言：栈深仍为 8，且该键抬起被放行。
- R-0047 输入：按下与抬起跨越层切换；期望：用按下时缓存的层解析抬起；断言：抬起匹配的是缓存层键码。
- R-0048 输入：读取编译配置；期望：不启用严格层释放；断言：STRICT_LAYER_RELEASE 未定义。
- R-0049 输入：检索实现源码；期望：不使用无缓存按键处理；断言：process_record_nocache 调用次数为 0。
- R-0050 输入：连续记录多帧时间戳；期望：时间不倒退；断言：对任意相邻帧 t[i]<=t[i+1]。
- R-0051 输入：调用一条同步命令并立即返回；期望：帧已全部产生；断言：返回后无 pending 帧队列。
- R-0052 输入：执行一条纯 glue 命令；期望：不插入周期钩子产生的帧；断言：帧时间戳全部等于命令开始时刻。
- R-0053 输入：检索 matrix_scan_user 使用点；期望：只用于右 Alt 与鼠标 Space 的长按判定；断言：其他命令路径不调用。
- R-0054 输入：检索实现结构；期望：没有 emit 队列；断言：不存在队列长度或溢出处理字段。
- R-0055 输入：检索 glue 发键路径；期望：不使用阻塞等待；断言：wait_ms 调用次数为 0。
- R-0056 输入：检索 glue 发键路径；期望：不使用固定延时；断言：delay 调用次数为 0。
- R-0057 输入：执行 VIM_I；期望：光标到行首后进入 Insert；断言：帧序为 Home 按下、Home 抬起，随后层为 BASE。
- R-0058 输入：执行 VIM_I 的层切换；期望：切层不发键；断言：Home 两帧之后 frame_count 不再增加。
- R-0059 输入：执行 VIM_A；期望：光标到行尾后进入 Insert；断言：帧序为 End 按下、End 抬起，随后层为 BASE。
- R-0060 输入：执行 VIM_O；期望：下方开行并进入 Insert；断言：帧序为 Home、Shift+Enter、Up 三个 tap，共 6 帧。
- R-0061 输入：执行 VIM_O 检查 Shift+Enter；期望：换行带 Shift；断言：该 tap 两帧 mods 均含 LSFT。
- R-0062 输入：执行 VIM_P；期望：粘贴；断言：恰好 2 帧且为 Ctrl+V、mods 含 LCTL。
- R-0063 输入：执行 VIM_S；期望：改字符并进入 Insert；断言：帧序为 Shift+Right、Ctrl+X 两个 tap，共 4 帧。
- R-0064 输入：执行 VIM_S 检查修饰；期望：先扩选再剪；断言：Shift+Right 帧含 LSFT，Ctrl+X 帧含 LCTL 且不含 LSFT。
- R-0065 输入：执行 VIM_D_UPPER；期望：删到行尾；断言：帧序为 Shift+End、Ctrl+X，共 4 帧。
- R-0066 输入：执行 VIM_C_UPPER；期望：改到行尾并进入 Insert；断言：帧序为 Shift+End、Ctrl+X，随后层为 BASE。
- R-0067 输入：执行 VIM_Y_UPPER；期望：行级复制；断言：帧序为 Home、Home、Shift+Down、Ctrl+C、Esc、Up，共 12 帧。
- R-0068 输入：执行 VIM_Y_UPPER 检查末尾 Esc；期望：取消宿主残留选区；断言：Esc 两帧 mods 为 0。
- R-0069 输入：执行 VIM_S_UPPER；期望：整行修改后进入 Insert；断言：帧序以 Shift+Enter、Left 结束且随后层为 BASE。
- R-0070 输入：执行 VIM_J_UPPER；期望：合并下一行；断言：帧序为 End、Space、Delete、Left，共 8 帧。
- R-0071 输入：执行 VIM_J_UPPER 后检查模式；期望：仍在 Normal；断言：layers 中不含 BASE 作为当前模式层。
- R-0072 输入：执行 VIM_V；期望：进入字符选；断言：恰好 2 帧且为 Shift+Right，随后层为 VISUAL。
- R-0073 输入：执行 VIM_VLINE；期望：进入行选；断言：帧序为 Home、Shift+End，共 4 帧，随后层为 VISUAL_LINE。
- R-0074 输入：执行 VIM_VIS_D；期望：删除选区；断言：恰好 2 帧且为 Ctrl+X，随后回 NORMAL。
- R-0075 输入：执行 VIM_VIS_X；期望：删除选区；断言：帧序与 VIM_VIS_D 完全一致。
- R-0076 输入：执行 VIM_VIS_Y；期望：复制选区；断言：帧序为 Ctrl+C、Esc，共 4 帧，随后回 NORMAL。
- R-0077 输入：执行 VIM_VIS_C；期望：剪选区并进入 Insert；断言：恰好 2 帧且为 Ctrl+X，随后层为 BASE。
- R-0078 输入：执行 VIM_VIS_S；期望：剪选区并进入 Insert；断言：帧序与 VIM_VIS_C 完全一致。
- R-0079 输入：执行 VIM_VIS_P；期望：粘贴覆盖；断言：帧序为 Ctrl+V、Esc，共 4 帧，随后回 NORMAL。
- R-0080 输入：执行 VIM_OP_DD 且 count=1；期望：删一行；断言：帧序为 Home、Home、Shift+End、Shift+Right、Ctrl+X，共 10 帧。
- R-0081 输入：执行 VIM_OP_DD 且 count=2；期望：删两行；断言：多一个 Shift+Down，共 12 帧。
- R-0082 输入：执行 VIM_OP_DD 且 count=N；期望：键数可算；断言：frame_count()==2×(N+4)。
- R-0083 输入：执行 VIM_OP_DD 且 count=6；期望：一次删除；断言：全序列中 Ctrl+X 只出现一个 tap。
- R-0084 输入：执行 VIM_OP_DD 且 count=3 检查 Shift+Down；期望：Shift 持续按住；断言：每个 Shift+Down 的按下帧 mods 含 LSFT。
- R-0085 输入：执行 VIM_OP_DW 且 count=1；期望：删到下一词首；断言：帧序为 Ctrl+Shift+Right、Ctrl+X，共 4 帧。
- R-0086 输入：执行 VIM_OP_DW 且 count=3；期望：删三个词；断言：frame_count()==8。
- R-0087 输入：执行 VIM_OP_DJ 且 count=1；期望：删到下一行；断言：帧序为 Home、Shift+Down、Ctrl+X，共 6 帧。
- R-0088 输入：执行 VIM_OP_D0；期望：删到行首；断言：帧序为 Shift+Home、Ctrl+X，共 4 帧。
- R-0089 输入：执行 VIM_OP_DDOL；期望：删到行尾；断言：帧序为 Shift+End、Ctrl+X，共 4 帧。
- R-0090 输入：执行 VIM_OP_DG；期望：删到文档末；断言：帧序为 Ctrl+Shift+End、Ctrl+X，共 4 帧。
- R-0091 输入：执行 VIM_OP_DGG；期望：删到文档首；断言：帧序为 Ctrl+Shift+Home、Ctrl+X，共 4 帧。
- R-0092 输入：执行 VIM_OP_GT 且单行；期望：缩进一行；断言：恰好 2 帧且为 Tab。
- R-0093 输入：执行 VIM_OP_LT 且单行；期望：反缩进一行；断言：恰好 2 帧且为 Shift+Tab。
- R-0094 输入：扫描帧中的键码；期望：vim 内部键码不外泄；断言：没有 VIM_* 键码出现在 keys。
- R-0095 输入：扫描帧中的键码；期望：QMK 层动作不外泄；断言：没有 TO/LM/MO 等层动作出现在 keys。
- R-0096 输入：扫描帧中的键码；期望：全部是合法宿主键；断言：键码属于字母、数字、方向、Home/End、PageUp/Down、Delete、Backspace、Enter、Tab、Esc、Ctrl 组合、媒体键或 F 区集合。
- R-0097 输入：检查任意一帧；期望：同键不重复；断言：keys 列表中无重复键码。
- R-0098 输入：一帧内按下多个键；期望：顺序确定；断言：keys 顺序等于按下顺序。
- R-0099 输入：检查释放路径；期望：不重复释放；断言：同一键的抬起帧只出现一次。
- R-0100 输入：命令结束后的按住键集合；期望：glue 不残留按住的宿主键；断言：内部按住集合为空。
- R-0101 输入：执行执行表登记的任一命令；期望：可与基准逐帧比对；断言：帧序列等于 golden_frames 定义的序列。
- R-0102 输入：人为制造一帧键码错误；期望：断言可定位；断言：失败信息含帧索引、期望键码、实际键码。
- R-0103 输入：人为制造一帧 mods 错误；期望：断言不放过；断言：比对同时校验 mods 与 keys，mods 错误也失败。
- R-0104 输入：需要检查第 k 帧；期望：夹具支持切片；断言：frames[k] 可直接读取且越界报错。
- R-0105 输入：结束任一用例；期望：不污染下一用例；断言：frame_count、按住集合、消费栈均归零。

## G2 时间确定性（200ms / 3s / 32bit）

- R-0106 输入：按下右 Alt；期望：不立即向宿主发键；断言：按下事件后 frame_count 不变且记录 press 时间戳。
- R-0107 输入：右 Alt 按下后 150ms 抬起；期望：判定短按；断言：不产生 RAlt 报告且切换鼠标模式。
- R-0108 输入：右 Alt 按下后恰好 200ms 抬起；期望：判定长按；断言：宿主收到 RAlt 按下与抬起两帧。
- R-0109 输入：右 Alt 按住到 200ms；期望：周期检查补发 RAlt 按下；断言：200ms 后的第一次 scan 产生一帧 RAlt 按下。
- R-0110 输入：右 Alt 长按持续 1s；期望：RAlt 按下只补发一次；断言：整个按住期间 RAlt 按下帧计数为 1。
- R-0111 输入：右 Alt 长按后抬起；期望：补发对应释放；断言：宿主收到一帧 RAlt 抬起。
- R-0112 输入：右 Alt 短按后松手；期望：不输出修饰键；断言：键盘帧记录中 RAlt 按下与抬起均为 0 次。
- R-0113 输入：右 Alt 短按一次；期望：进入鼠标模式；断言：当前层为 MOUSE。
- R-0114 输入：右 Alt 长按一次；期望：不进入鼠标模式；断言：当前层保持进入前的模式层。
- R-0115 输入：在 NORMAL 下短按右 Alt 进入鼠标；期望：记录来源层；断言：mouse_return_layer 等于 NORMAL。
- R-0116 输入：进入鼠标后再次短按右 Alt；期望：退出鼠标；断言：当前层回到 mouse_return_layer。
- R-0117 输入：已在鼠标模式时短按右 Alt；期望：退出；断言：层回到进入前模式且无 RAlt 报告。
- R-0118 输入：在鼠标模式按下右 Alt；期望：不被“修饰键按下即退出”拦截；断言：按下后仍停留在 MOUSE 直到短按判定完成。
- R-0119 输入：在鼠标模式按下 Space；期望：先不点左键；断言：按下瞬间无鼠标按钮报告且记录 press 时间。
- R-0120 输入：鼠标模式 Space 按下后 100ms 抬起；期望：单击左键；断言：产生左键按下与左键抬起两份报告。
- R-0121 输入：鼠标模式 Space 按住 300ms 后抬起；期望：结束拖动；断言：产生一帧左键抬起报告。
- R-0122 输入：鼠标模式 Space 按住到 200ms；期望：开始拖动；断言：200ms 后的第一次 scan 产生左键按下报告。
- R-0123 输入：Space 拖动期间移动指针；期望：边拖边移；断言：移动报告与左键按住状态同时存在。
- R-0124 输入：Space 短按后抬起；期望：不产生拖动；断言：左键按下到抬起之间没有移动报告。
- R-0125 输入：右 Alt 按住 250ms；期望：判定只依赖按下时刻；断言：判定期望值等于 now-press_time>=200。
- R-0126 输入：右 Alt 按住 250ms 后抬起；期望：判定在抬起事件完成；断言：抬起返回后 mouse_mode 已切换。
- R-0127 输入：右 Alt 按下后 199ms 抬起；期望：短按；断言：不产生 RAlt 帧。
- R-0128 输入：右 Alt 按下后 200ms 抬起；期望：长按；断言：产生 RAlt 帧。
- R-0129 输入：右 Alt 按下后 201ms 抬起；期望：长按；断言：产生 RAlt 帧。
- R-0130 输入：右 Alt 按住期间按下字母 a；期望：不影响右 Alt 判定；断言：抬起时仍按真实时长判定。
- R-0131 输入：右 Alt 按住 500ms 期间多次按其它键；期望：长按判定不取消；断言：仍补发 RAlt 按下。
- R-0132 输入：右 Alt 按下后切层再抬起；期望：按按下时快照判定；断言：判定时长基于 press 时间戳。
- R-0133 输入：Space 按下后切层再抬起；期望：按按下时快照判定；断言：拖动判定仍使用该 press 时间。
- R-0134 输入：Normal 空闲按 Esc 进入 Insert；期望：开启 3000ms 宽限；断言：grace_deadline=release_time+3000。
- R-0135 输入：宽限开启后 2999ms 按 Esc；期望：仍在窗口内；断言：is_in_grace()==true。
- R-0136 输入：宽限开启后恰好 3000ms 按 Esc；期望：窗口过期；断言：is_in_grace()==false。
- R-0137 输入：Normal 空闲 Esc 的抬起；期望：以该抬起时刻开窗；断言：窗口起点等于该 release 的逻辑时间。
- R-0138 输入：宽限内再次发真 Esc 后 100ms 再按；期望：窗口从新 Esc 重置；断言：新 deadline 等于第二次 release+3000。
- R-0139 输入：i/a/o/Caps 任意路径进入 Insert；期望：不开宽限；断言：grace_deadline 保持 0。
- R-0140 输入：开机进入 Insert；期望：无宽限；断言：is_in_grace()==false。
- R-0141 输入：Fn+Caps 开 vim 进入 Insert；期望：无宽限；断言：is_in_grace()==false。
- R-0142 输入：按 i 进入 Insert；期望：无宽限；断言：is_in_grace()==false。
- R-0143 输入：宽限内 Insert 按 Esc 且按住 100ms；期望：发真 Esc 且留在 Insert；断言：两帧 Esc 且层仍为 BASE。
- R-0144 输入：宽限内 Insert 按 Esc 且按住 250ms；期望：回 Normal 且清窗口；断言：零帧且当前层为 NORMAL。
- R-0145 输入：宽限外 Insert 按 Esc 且按住 100ms；期望：回 Normal；断言：零帧且当前层为 NORMAL。
- R-0146 输入：宽限过期后 Insert 按 Esc；期望：回 Normal；断言：零帧且当前层为 NORMAL。
- R-0147 输入：宽限内按字母 a；期望：不改变窗口；断言：deadline 前后一致。
- R-0148 输入：宽限内切到 VISUAL；期望：清窗口；断言：grace_deadline==0。
- R-0149 输入：宽限内 Fn+Caps 关闭 vim；期望：清窗口；断言：grace_deadline==0。
- R-0150 输入：宽限内按 Fn；期望：Esc 判定暂停；断言：Fn 期间 Esc 不读取宽限状态。
- R-0151 输入：检查宽限计时实现；期望：使用 32 位 API；断言：源码出现 timer_read32 或 timer_elapsed32。
- R-0152 输入：检查宽限比较；期望：用 32 位差值；断言：timer_elapsed32(grace_start)>=3000 为唯一过期条件。
- R-0153 输入：检查宽限比较；期望：不用 16 位 API；断言：timer_elapsed( 未出现在宽限路径。
- R-0154 输入：逻辑时钟处于 0xFFFFFF00 时开窗；期望：回绕前 elapsed 正确；断言：0xFFFFFE00 到 0xFFFFFF00 的 elapsed 为 256。
- R-0155 输入：逻辑时钟从 0xFFFFFF00 跨到 0x00000100；期望：elapsed 为 512；断言：无符号差值正确且不判过期。
- R-0156 输入：连续输入 70000ms 后检查橙灯；期望：不复活；断言：is_in_grace()==false 且橙灯灭。
- R-0157 输入：逻辑时钟走到 65536ms；期望：不产生假宽限；断言：grace_deadline 未在该时刻被重写。
- R-0158 输入：连续打字 65.5s 后检查 RGB；期望：仍为绿色；断言：橙灯覆盖为 0。
- R-0159 输入：Normal 空闲 Esc 进入 Insert 的同一时刻；期望：橙灯与宽限同时开启；断言：rgb 覆盖色为橙且 is_in_grace()==true。
- R-0160 输入：宽限过期；期望：橙灯熄灭；断言：下一次刷新 rgb 不再是橙。
- R-0161 输入：宽限窗口外进入 Insert；期望：橙灯不亮；断言：rgb 为绿。
- R-0162 输入：宽限内重复发真 Esc；期望：橙灯覆盖不超过新窗口；断言：橙灯截止时间等于最后一次 release+3000。
- R-0163 输入：测试夹具需要推进时间；期望：提供 advance(ms)；断言：调用后逻辑 now 增加指定毫秒。
- R-0164 输入：执行全部时间用例；期望：不真实等待；断言：单用例墙钟耗时小于 100ms。
- R-0165 输入：读取任一帧时间戳；期望：来自注入时钟；断言：时间戳等于对应事件的逻辑时间。
- R-0166 输入：一个按键 press 事件；期望：只采样一次时间；断言：同事件内多次读取时间不改变值。
- R-0167 输入：计算 press 到 release 的时长；期望：用无符号差值；断言：结果类型为 uint32_t。
- R-0168 输入：注入时钟从 1000 回退到 500；期望：不产生负时长；断言：elapsed 为 0xFFFFFE0C 且不判定为长按。
- R-0169 输入：时钟回退后按右 Alt 并抬起；期望：不误判长按；断言：若实际短按则不产生 RAlt 帧。
- R-0170 输入：按住 Fn 再按 Esc 持续 3000ms；期望：触发 EEPROM reset；断言：reset 标记在 3000ms 时置位。
- R-0171 输入：按住 Fn 再按 Esc 持续 1000ms；期望：无功能；断言：reset 标记未置位且宿主零帧。
- R-0172 输入：Fn+Esc 持续 2999ms；期望：不触发；断言：reset 标记未置位。
- R-0173 输入：Fn+Esc 持续 3000ms；期望：触发；断言：reset 标记置位一次。
- R-0174 输入：Fn+Esc 触发 reset 后抬起 Esc；期望：不再走 vim Esc 判定；断言：抬起零帧且模式不变。
- R-0175 输入：Fn+Esc 长按期间按其它键；期望：不取消 reset 计时；断言：3000ms 仍触发。
- R-0176 输入：Fn+Esc 长按期间检查 vim Esc 判定；期望：不进入；断言：Esc 判定计数为 0。
- R-0177 输入：按住 Fn 时按任意时长 Esc；期望：Esc 归键盘层处理；断言：vim 的模式层与宽限均不变。
- R-0178 输入：松开 Fn 后再按 Esc；期望：恢复 vim 判定；断言：按当前模式执行四种 Esc 情况之一。
- R-0179 输入：Fn+Esc 长按 5s；期望：reset 只触发一次；断言：reset 计数为 1。
- R-0180 输入：右 Alt 与 Space 几乎同时按下并抬起；期望：两个 200ms 判定互不干扰；断言：各自结果独立。
- R-0181 输入：右 Alt 按住 199ms 时执行 scan；期望：不补发；断言：scan 后无 RAlt 帧。
- R-0182 输入：右 Alt 按住 200ms 后执行 scan；期望：补发；断言：该 scan 内恰好一帧 RAlt 按下。
- R-0183 输入：鼠标模式 Space 按住 200ms 后执行 scan；期望：开始拖动；断言：该 scan 内恰好一帧鼠标左键按下。
- R-0184 输入：右 Alt 短按后退出鼠标；期望：清理判定状态；断言：alt_pressed 与 alt_press_time 均归零。
- R-0185 输入：Space 拖动中切模式；期望：清理拖动；断言：发送左键抬起并清 space_drag 状态。
- R-0186 输入：鼠标模式退出；期望：释放所有按钮；断言：鼠标报告按钮位为 0。
- R-0187 输入：右 Alt 判定进行中关闭 vim；期望：状态不泄漏；断言：重新开启后 alt_pressed 为 false。
- R-0188 输入：宽限进行中关闭再开启 vim；期望：窗口不残留；断言：重新开启后 is_in_grace()==false。
- R-0189 输入：时间断言比较逻辑时刻；期望：零容差；断言：199ms 与 200ms 分别得到不同结果。
- R-0190 输入：每个时间用例开始；期望：注入时钟归零；断言：初始化后 now==0。

## G3 16 层与触发方式

- R-0191 输入：统计 vim_cfg 定义的层；期望：恰好 16 层；断言：layer_count()==16。
- R-0192 输入：读取全部层号；期望：落在 QMK 默认范围；断言：每个层号都满足 0<=n<=15。
- R-0193 输入：固件启动；期望：默认处于 BASE 层；断言：current_layer()==base_layer。
- R-0194 输入：执行 NORMAL 入口；期望：用 TO 直接切层；断言：layer_state 仅含 normal_layer 位。
- R-0195 输入：在 NORMAL 按 v；期望：先预选再切层；断言：先出现 Shift+Right 帧，随后 layer_state 仅含 visual_layer 位。
- R-0196 输入：在 NORMAL_SHIFT 按 V；期望：进入行选；断言：layer_state 仅含 visual_line_layer 位。
- R-0197 输入：短按右 Alt 或执行 TO(mouse_layer)；期望：进入鼠标；断言：layer_state 仅含 mouse_layer 位。
- R-0198 输入：按住 Fn 键；期望：进入 FN；断言：layer_state 含 fn_layer 位。
- R-0199 输入：左 Shift 按下；期望：进入 NORMAL_SHIFT；断言：layer_state 含 normal_shift_layer 位且宿主 mods 含 LSFT。
- R-0200 输入：VISUAL 或 VISUAL_LINE 下按左 Shift；期望：进入同一个 VISUAL_SHIFT；断言：layer_state 含 visual_shift_layer 位，不新增其他可视修饰层。
- R-0201 输入：左 Ctrl 按下；期望：进入 NORMAL_CTRL；断言：layer_state 含 normal_ctrl_layer 位且宿主 mods 含 LCTL。
- R-0202 输入：Caps 按下；期望：进入 CAPS_HOLD；断言：layer_state 含 caps_hold_layer 位且宿主 mods 含 LCTL。
- R-0203 输入：在 NORMAL 按 g；期望：进入 G 层；断言：layer_state 仅含 g_layer 位。
- R-0204 输入：在 NORMAL 按 d；期望：进入 D_OP；断言：layer_state 仅含 delete_op_layer 位。
- R-0205 输入：在 NORMAL 按 c；期望：进入 C_OP；断言：layer_state 仅含 change_op_layer 位。
- R-0206 输入：在 NORMAL 按 y；期望：进入 Y_OP；断言：layer_state 仅含 yank_op_layer 位。
- R-0207 输入：在 NORMAL_SHIFT 按 > 或 <；期望：进入 INDENT；断言：layer_state 仅含 indent_layer 位。
- R-0208 输入：在 NORMAL_SHIFT 按 Z；期望：进入 Z_OP；断言：layer_state 仅含 z_layer 位。
- R-0209 输入：统计 vim_cfg 字段；期望：层字段与 16 层一一对应；断言：结构体含 base、normal、visual、visual_line、mouse、fn、normal_shift、visual_shift、normal_ctrl、caps_hold、g、delete_op、change_op、yank_op、indent、z 共 16 个字段。
- R-0210 输入：检查配置值；期望：任意两个层字段不同；断言：16 个字段两两不相等。
- R-0211 输入：检查配置值；期望：都在 0..15；断言：每个字段 <=15。
- R-0212 输入：故意把两个字段配成同值；期望：启动失败；断言：初始化返回错误或断言中止。
- R-0213 输入：故意把某字段配成 16；期望：编译失败；断言：_Static_assert 触发。
- R-0214 输入：检查全部 LM 层号；期望：使用 4 位可编码值；断言：normal_shift、visual_shift、normal_ctrl、caps_hold 都 <=15。
- R-0215 输入：构造 LM 动作；期望：层号只占 4 位；断言：((layer&0xF)<<5) 等于该层号编码。
- R-0216 输入：读取构建配置；期望：不使用 32 位层状态；断言：LAYER_STATE_32BIT 未定义。
- R-0217 输入：读取 layer_state_t；期望：为默认 16 位；断言：sizeof(layer_state_t)==2。
- R-0218 输入：逐个进入模式层；期望：模式层严格互斥；断言：任一时刻模式层位只有一个为 1。
- R-0219 输入：执行 TO(目标层)；期望：先清空再设位；断言：切换后旧模式层位为 0。
- R-0220 输入：执行 TO(目标层)；期望：只保留目标；断言：layer_state==1<<目标层。
- R-0221 输入：NORMAL 下按 v 再按 V；期望：旧层完全退出；断言：VISUAL_LINE 下 visual_layer 位为 0。
- R-0222 输入：按住左 Shift；期望：修饰层叠加在模式层上；断言：layer_state 同时含 normal_layer 与 normal_shift_layer。
- R-0223 输入：同时按住左 Shift 与左 Ctrl；期望：两个修饰层都开；断言：layer_state 含 normal_shift 与 normal_ctrl 两位。
- R-0224 输入：松开左 Shift；期望：自动回退；断言：normal_shift_layer 位清零且 normal_layer 位保留。
- R-0225 输入：按下左 Shift；期望：LM 真实发送修饰；断言：宿主收到 LSFT 按下报告。
- R-0226 输入：松开左 Shift；期望：释放修饰；断言：宿主收到 LSFT 抬起报告。
- R-0227 输入：检查修饰影子；期望：LM 修饰也置位；断言：shadow_mods 含 LSFT。
- R-0228 输入：按住 Fn 时按 d；期望：vim 不执行 TO；断言：layer_state 仍含 fn_layer 位且未进入 D_OP。
- R-0229 输入：按住 Fn 时按任意 vim 键；期望：Fn 层优先；断言：不产生 VIM_* 键码。
- R-0230 输入：松开 Fn；期望：恢复此前模式层；断言：fn_layer 位清零且模式层位恢复。
- R-0231 输入：按住 Fn 期间检查模式层；期望：模式层保持不变；断言：除 fn_layer 外的已有位不变。
- R-0232 输入：按住 Fn 按 Esc；期望：不进入 vim Esc 判定；断言：esc_pressed 状态不被设置。
- R-0233 输入：按住 Fn 按 vim 字母；期望：不经过 glue；断言：VIM_* 执行计数为 0。
- R-0234 输入：在 FN 层按未定义键；期望：吞掉；断言：该键零帧。
- R-0235 输入：在 FN 层按修饰键；期望：吞掉；断言：宿主无该修饰报告。
- R-0236 输入：在 FN 层按 Fn 自身；期望：按下与松开都放行；断言：Fn 层能正常关闭。
- R-0237 输入：在 FN 层按组合切层键；期望：按下与松开都放行；断言：层切换完成后 fn_layer 位清零。
- R-0238 输入：Fn+1；期望：发 F1；断言：宿主帧键码为 F1。
- R-0239 输入：Fn+9；期望：发 F9；断言：宿主帧键码为 F9。
- R-0240 输入：Fn+0；期望：发 F10；断言：宿主帧键码为 F10。
- R-0241 输入：Fn+-；期望：发 F11；断言：宿主帧键码为 F11。
- R-0242 输入：Fn+=；期望：发 F12；断言：宿主帧键码为 F12。
- R-0243 输入：Fn+Left；期望：音量减；断言：宿主帧键码为 VolumeDown。
- R-0244 输入：Fn+Right；期望：音量加；断言：宿主帧键码为 VolumeUp。
- R-0245 输入：Fn+Up；期望：亮度加；断言：宿主帧键码为 BrightnessUp。
- R-0246 输入：Fn+Down；期望：亮度减；断言：宿主帧键码为 BrightnessDown。
- R-0247 输入：Fn+Space；期望：显示电量；断言：宿主帧键码为 Battery 或厂商电量键。
- R-0248 输入：Fn+Q；期望：BLE1；断言：厂商蓝牙通道 1 动作被触发。
- R-0249 输入：Fn+W；期望：BLE2；断言：厂商蓝牙通道 2 动作被触发。
- R-0250 输入：Fn+E；期望：BLE3；断言：厂商蓝牙通道 3 动作被触发。
- R-0251 输入：Fn+R；期望：2.4G；断言：厂商 2.4G 动作被触发。
- R-0252 输入：Fn+L；期望：休眠；断言：休眠动作被触发且宿主无字符。
- R-0253 输入：Fn+T；期望：USB 有线模式；断言：有线切换动作被触发。
- R-0254 输入：Fn+Esc 长按 3s；期望：EEPROM reset；断言：reset 动作只触发一次。
- R-0255 输入：Fn+Caps；期望：切换 vim；断言：vim_enabled 取反一次。
- R-0256 输入：关闭 vim；期望：强制回 BASE；断言：layer_state 仅含 base_layer 位。
- R-0257 输入：关闭 vim；期望：清计数；断言：count==0。
- R-0258 输入：关闭 vim；期望：清宽限；断言：grace_deadline==0。
- R-0259 输入：关闭 vim；期望：清 g 记忆；断言：g_pending==false。
- R-0260 输入：关闭 vim；期望：清消费栈；断言：consume_depth==0。
- R-0261 输入：关闭 vim；期望：不产生宿主帧；断言：该操作零帧。
- R-0262 输入：开启 vim；期望：从 Insert 开始；断言：current_layer()==base_layer。
- R-0263 输入：固件冷启动；期望：默认关闭；断言：vim_enabled==false 且 RGB 为红。
- R-0264 输入：开启 vim 后检查 RGB；期望：绿色；断言：状态色为 #00FF00。
- R-0265 输入：关闭 vim 后检查 RGB；期望：红色；断言：状态色为 #FF0000。
- R-0266 输入：在 NORMAL 按数字 3 后按 v；期望：切模式丢弃计数；断言：进入 VISUAL 后 count==0。
- R-0267 输入：在 NORMAL 按数字 3 后按 d；期望：进入 D_OP 保留计数；断言：count==3 且层为 D_OP。
- R-0268 输入：在 NORMAL 按数字 3 后按 c；期望：保留计数；断言：count==3 且层为 C_OP。
- R-0269 输入：在 NORMAL 按数字 3 后按 y；期望：保留计数；断言：count==3 且层为 Y_OP。
- R-0270 输入：在 NORMAL 按数字 3 后按 >；期望：保留计数；断言：count==3 且层为 INDENT。
- R-0271 输入：在 NORMAL 按数字 3 后按 Z；期望：保留计数；断言：count==3 且层为 Z_OP。
- R-0272 输入：在 NORMAL 按数字 3 后按 g；期望：保留计数；断言：count==3 且层为 G。
- R-0273 输入：在 NORMAL 按数字 3 后按左 Shift；期望：保留计数；断言：count==3 且层为 NORMAL_SHIFT。
- R-0274 输入：在 NORMAL 按数字 3 后按左 Ctrl；期望：保留计数；断言：count==3 且层为 NORMAL_CTRL。
- R-0275 输入：在 NORMAL 按数字 3 后按 Caps；期望：保留计数；断言：count==3 且层为 CAPS_HOLD。
- R-0276 输入：在 VISUAL 按数字 3 后按左 Shift；期望：保留计数；断言：count==3 且层为 VISUAL_SHIFT。
- R-0277 输入：切到 NORMAL；期望：清计数；断言：count==0。
- R-0278 输入：切到 VISUAL；期望：清计数；断言：count==0。
- R-0279 输入：切到 VISUAL_LINE；期望：清计数；断言：count==0。
- R-0280 输入：切到 MOUSE；期望：清计数；断言：count==0。
- R-0281 输入：按 Esc；期望：清计数；断言：count==0。
- R-0282 输入：进入 D_OP 后再切模式；期望：操作符被丢弃；断言：随后按 w 不产生删除。
- R-0283 输入：进入 G 层后再切模式；期望：前缀被丢弃；断言：随后按 g 不产生文档首跳转。
- R-0284 输入：操作符层遇到非目标键；期望：用标记键码承接；断言：回调收到 VIM_PASSTHRU。
- R-0285 输入：操作符层非目标格；期望：不写 KC_NO；断言：该格键码为 VIM_PASSTHRU。
- R-0286 输入：收到 VIM_PASSTHRU；期望：能取回物理位置；断言：record->event.key 提供有效 row/col。
- R-0287 输入：收到 VIM_PASSTHRU；期望：先回原模式；断言：layer_state 恢复为进入操作符前的模式层。
- R-0288 输入：收到 VIM_PASSTHRU；期望：重新解析原键；断言：keymap_key_to_keycode(原模式层,位置) 返回该层真实键码。
- R-0289 输入：重新解析得到 vim 键码；期望：再走一遍处理；断言：该键按原模式语义执行一次。
- R-0290 输入：重新解析得到普通键；期望：原样处理；断言：宿主收到该键且不产生 VIM_* 键码。
- R-0291 输入：操作符层按数字；期望：保持计数映射；断言：数字位仍产出 VIM_1..VIM_9。
- R-0292 输入：操作符层按数字；期望：不清计数；断言：原有 count 被覆盖而不是清零。
- R-0293 输入：NORMAL 层某格写 KC_TRNS；期望：交给下一层；断言：解析到 BASE 层同位置键码。
- R-0294 输入：NORMAL 层某格写 KC_NO；期望：吞掉；断言：该格不产生宿主帧。
- R-0295 输入：NORMAL_CTRL 层非 f/b 字母；期望：显式 BASE 值；断言：该格键码等于 BASE 层同位置键码而不是 KC_TRNS。
- R-0296 输入：NORMAL_CTRL 层检查穿透；期望：不被 NORMAL 的 KC_NO 挡住；断言：Ctrl+n 最终发出字母 n。
- R-0297 输入：CAPS_HOLD 层字母位；期望：填 BASE 值；断言：Caps+h 发出 Ctrl+h。
- R-0298 输入：CAPS_HOLD 层数字位；期望：填 BASE 值；断言：Caps+3 发出 Ctrl+3。
- R-0299 输入：CAPS_HOLD 层留空某字母位；期望：会挡住按键；断言：该键被吞且测试判失败。
- R-0300 输入：NORMAL 下进入 G 层；期望：g 分支到文档首；断言：g 位映射为 Ctrl+Home 序列。
- R-0301 输入：VISUAL 下进入 G 层；期望：g 分支为扩选到文档首；断言：g 位发出 Ctrl+Shift+Home。
- R-0302 输入：VISUAL_LINE 下进入 G 层；期望：扩选到文档首；断言：g 位发出 Ctrl+Shift+Home。
- R-0303 输入：G 层按非 g 键；期望：先回原模式；断言：回退后按原模式语义处理该键。
- R-0304 输入：G 层按 Esc；期望：回原模式且不消费；断言：该 Esc 原样发宿主一帧。
- R-0305 输入：G 层等待 10s；期望：不超时；断言：仍停留在 G 层直到下一个键。
- R-0306 输入：G 层按数字 3；期望：回原模式重识别；断言：count 变为 3 且层不再为 G。
- R-0307 输入：NORMAL 的 G 层按 v；期望：回 NORMAL 后进 VISUAL；断言：出现 Shift+Right 预选帧。
- R-0308 输入：NORMAL 的 G 层按 d；期望：回 NORMAL 后进 D_OP；断言：层为 D_OP 且未删除。
- R-0309 输入：G 层按 F 区键；期望：透传；断言：宿主收到该 F 键且层回原模式。
- R-0310 输入：进入 G 层后不按任何键；期望：驻留；断言：current_layer()==g_layer。
- R-0311 输入：NORMAL_SHIFT 按 V；期望：进入行选；断言：层为 VISUAL_LINE。
- R-0312 输入：VISUAL 按 V；期望：切到行选；断言：层为 VISUAL_LINE。
- R-0313 输入：VISUAL_LINE 按 v；期望：切回字符选；断言：层为 VISUAL。
- R-0314 输入：VISUAL 按 v；期望：按层表无映射吞掉；断言：零帧且仍为 VISUAL。
- R-0315 输入：VISUAL_LINE 按 V；期望：按层表无映射吞掉；断言：零帧且仍为 VISUAL_LINE。
- R-0316 输入：VISUAL_SHIFT 在字符选时按 v；期望：切 VISUAL_LINE；断言：层为 VISUAL_LINE。
- R-0317 输入：VISUAL_SHIFT 在行选时按 v；期望：切 VISUAL；断言：层为 VISUAL。
- R-0318 输入：VISUAL_SHIFT 松开 Shift；期望：回进入时可视模式；断言：字符选回 VISUAL、行选回 VISUAL_LINE。
- R-0319 输入：检查可视修饰层数量；期望：只有一个；断言：除 visual_shift_layer 外无第二个可视 Shift 层。
- R-0320 输入：检查层名清单；期望：不存在 VISUAL_LINE_SHIFT 层；断言：配置与枚举中无该名称。
- R-0321 输入：检查层名清单；期望：不存在 NORMAL_G 层；断言：G 前缀统一使用 g_layer。
- R-0322 输入：检查层名清单；期望：不存在 VISUAL_G 层；断言：可视 g 前缀复用 g_layer。
- R-0323 输入：检查层名清单；期望：不存在 VISUAL_LINE_G 层；断言：行选 g 前缀复用 g_layer。
- R-0324 输入：检查层名清单；期望：不存在 ALT 透传层；断言：Alt/GUI 由运行时影子实现。
- R-0325 输入：检查层名清单；期望：不存在 MOUSE_SHIFT 层；断言：鼠标滚轮由运行时影子实现。
- R-0326 输入：检查层名清单；期望：不存在 D_OP_SHIFT 层；断言：d$/dG 由运行时影子实现。
- R-0327 输入：检查层名清单；期望：不存在 C_OP_SHIFT 层；断言：c$/cG 由运行时影子实现。
- R-0328 输入：检查层名清单；期望：不存在 Y_OP_SHIFT 层；断言：y$/yG 由运行时影子实现。
- R-0329 输入：统计能力归属；期望：16 层之外的能力全部运行时实现；断言：不新增 layer 字段。
- R-0330 输入：检查 vim_cfg 字段顺序；期望：与 16 层表一致；断言：字段名可一一对应层名。
- R-0331 输入：检查 base_layer 默认值；期望：为 0；断言：base_layer==0。
- R-0332 输入：把 fn_layer 配成 15；期望：仍可编译运行；断言：Fn 功能正常且层号合法。
- R-0333 输入：检索源码；期望：层号不写死；断言：无硬编码的 1、2、3 层号出现在切层路径。
- R-0334 输入：检索源码；期望：层号从 vim_cfg 读取；断言：所有 TO/LM 参数来自配置字段。
- R-0335 输入：更换键盘配置；期望：只改配置头；断言：glue 与层表代码无需修改。
- R-0336 输入：检查每层定义；期望：都有键位表；断言：每个 layer 常量都有对应的 keymap 数组。
- R-0337 输入：检查每层 RGB 归属；期望：都有颜色；断言：rgb_for_layer(layer) 返回非空颜色。
- R-0338 输入：检查未列层颜色；期望：沿用所属模式；断言：NORMAL_SHIFT 返回蓝色。
- R-0339 输入：检查 NORMAL_CTRL 颜色；期望：蓝色；断言：rgb_for_layer(normal_ctrl)==蓝。
- R-0340 输入：检查 CAPS_HOLD 颜色；期望：跟随当前模式；断言：NORMAL 下按住 Caps 返回蓝。
- R-0341 输入：检查 VISUAL_SHIFT 字符选颜色；期望：紫色；断言：返回 #800080。
- R-0342 输入：检查 VISUAL_SHIFT 行选颜色；期望：洋红；断言：返回 #FF0080。
- R-0343 输入：检查操作符层颜色；期望：蓝；断言：D_OP、C_OP、Y_OP 都返回 #0000FF。
- R-0344 输入：检查 INDENT 与 Z_OP 颜色；期望：蓝；断言：两者都返回 #0000FF。
- R-0345 输入：检查 G 层颜色；期望：跟随所属模式；断言：NORMAL 下为蓝、VISUAL 下为紫、VLINE 下为洋红。
- R-0346 输入：检查 FN 层颜色；期望：跟随进入前模式；断言：从 NORMAL 进 Fn 返回蓝。
- R-0347 输入：检查 MOUSE 颜色；期望：青；断言：返回 #00FFFF。
- R-0348 输入：检查 vim 关闭颜色；期望：红；断言：返回 #FF0000。
- R-0349 输入：检查 Insert 颜色；期望：绿；断言：返回 #00FF00。
- R-0350 输入：检查 Normal 按数字后的颜色；期望：黄；断言：count>0 且模式为 NORMAL 时返回 #FFFF00。

## G4 NORMAL 层

- R-0351 输入：NORMAL 层按物理 h；期望：发左箭头；断言：该格映射 KC_LEFT。
- R-0352 输入：NORMAL 层按住 h；期望：宿主原生连发；断言：固件不合成重复帧且 keys 持续为 Left。
- R-0353 输入：按物理 j；期望：发下箭头；断言：该格映射 KC_DOWN。
- R-0354 输入：按物理 k；期望：发上箭头；断言：该格映射 KC_UP。
- R-0355 输入：按物理 l；期望：发右箭头；断言：该格映射 KC_RGHT。
- R-0356 输入：按物理 0；期望：到行首；断言：该格映射 KC_HOME。
- R-0357 输入：按物理 0；期望：不记计数；断言：count 保持 0。
- R-0358 输入：按物理 v；期望：进入字符选；断言：该格映射 VIM_V。
- R-0359 输入：按物理 v 后松开；期望：按下与抬起都被消费；断言：宿主只收到预选帧，无字母 v。
- R-0360 输入：按物理 g；期望：进入 G 层；断言：该格映射 TO(g_layer)。
- R-0361 输入：按物理 g 后检查宿主；期望：不立即发键；断言：g 的按下与抬起合计零帧。
- R-0362 输入：按物理 d；期望：进入删除操作符；断言：该格映射 TO(delete_op_layer)。
- R-0363 输入：按物理 c；期望：进入修改操作符；断言：该格映射 TO(change_op_layer)。
- R-0364 输入：按物理 y；期望：进入复制操作符；断言：该格映射 TO(yank_op_layer)。
- R-0365 输入：按物理 1；期望：记录计数 1；断言：该格映射 VIM_1。
- R-0366 输入：按物理 2；期望：记录计数 2；断言：该格映射 VIM_2。
- R-0367 输入：按物理 3；期望：记录计数 3；断言：该格映射 VIM_3。
- R-0368 输入：按物理 4；期望：记录计数 4；断言：该格映射 VIM_4。
- R-0369 输入：按物理 5；期望：记录计数 5；断言：该格映射 VIM_5。
- R-0370 输入：按物理 6；期望：记录计数 6；断言：该格映射 VIM_6。
- R-0371 输入：按物理 7；期望：记录计数 7；断言：该格映射 VIM_7。
- R-0372 输入：按物理 8；期望：记录计数 8；断言：该格映射 VIM_8。
- R-0373 输入：按物理 9；期望：记录计数 9；断言：该格映射 VIM_9。
- R-0374 输入：按物理 i；期望：行首插入；断言：该格映射 VIM_I。
- R-0375 输入：按物理 a；期望：光标右侧插入；断言：该格映射 VIM_A。
- R-0376 输入：按物理 o；期望：下方开行；断言：该格映射 VIM_O。
- R-0377 输入：按物理 p；期望：粘贴；断言：该格映射 VIM_P。
- R-0378 输入：按物理 u；期望：撤销；断言：该格映射 VIM_U。
- R-0379 输入：按物理 s；期望：改字符；断言：该格映射 VIM_S。
- R-0380 输入：按物理 x；期望：删字符；断言：该格映射 VIM_X。
- R-0381 输入：按物理 w；期望：下一词首；断言：该格映射 VIM_W。
- R-0382 输入：按物理 b；期望：上一词首；断言：该格映射 VIM_B。
- R-0383 输入：按物理 e；期望：词尾；断言：该格映射 VIM_E。
- R-0384 输入：按物理 X；期望：不走 NORMAL；断言：NORMAL 层 X 位为 KC_NO。
- R-0385 输入：按物理 z；期望：不走 NORMAL；断言：NORMAL 层 z 位为 KC_NO。
- R-0386 输入：按物理大写命令位；期望：不走 NORMAL；断言：NORMAL 层 V/G/J/S/D/C/Y/P/I/A/O/W/B/E 位为 KC_NO。
- R-0387 输入：在 NORMAL 按字母 m；期望：吞掉；断言：零帧。
- R-0388 输入：在 NORMAL 按字母 n；期望：吞掉；断言：零帧。
- R-0389 输入：在 NORMAL 按字母 q；期望：吞掉；断言：零帧。
- R-0390 输入：在 NORMAL 按字母 r；期望：吞掉；断言：零帧。
- R-0391 输入：在 NORMAL 按字母 t；期望：吞掉；断言：零帧。
- R-0392 输入：在 NORMAL 按字母 f；期望：吞掉；断言：零帧。
- R-0393 输入：在 NORMAL 按字母 h；期望：发左箭头；断言：不是吞掉且键码为 Left。
- R-0394 输入：在 NORMAL 按符号 .；期望：吞掉；断言：零帧。
- R-0395 输入：在 NORMAL 按符号 ,；期望：吞掉；断言：零帧。
- R-0396 输入：在 NORMAL 按符号 ;；期望：吞掉；断言：零帧。
- R-0397 输入：在 NORMAL 按符号 '；期望：吞掉；断言：零帧。
- R-0398 输入：在 NORMAL 按符号 [；期望：吞掉；断言：零帧。
- R-0399 输入：在 NORMAL 按符号 ]；期望：吞掉；断言：零帧。
- R-0400 输入：在 NORMAL 按符号 \；期望：吞掉；断言：零帧。
- R-0401 输入：在 NORMAL 按符号 `；期望：吞掉；断言：零帧。
- R-0402 输入：在 NORMAL 按 4 位；期望：是计数 4 而不是 $；断言：产出 VIM_4。
- R-0403 输入：在 NORMAL 按 6 位；期望：是计数 6 而不是 ^；断言：产出 VIM_6。
- R-0404 输入：在 NORMAL 按 = 位；期望：吞掉；断言：零帧。
- R-0405 输入：在 NORMAL 按 - 位；期望：上一行行首；断言：产生 Up 与 Home 两个 tap 共 4 帧。
- R-0406 输入：在 NORMAL 按 Backspace；期望：左移；断言：产生 Left 一个 tap 共 2 帧。
- R-0407 输入：在 NORMAL 按 Space；期望：右移；断言：产生 Right 一个 tap 共 2 帧。
- R-0408 输入：在 NORMAL 按 /；期望：调用宿主查找；断言：产生 Ctrl+F 一个 tap 共 2 帧。
- R-0409 输入：在 NORMAL 按 Enter；期望：原样透传；断言：宿主收到 Enter 且无额外修饰。
- R-0410 输入：在 NORMAL 按 Tab；期望：原样透传；断言：宿主收到 Tab 且无额外修饰。
- R-0411 输入：在 NORMAL 按 F5；期望：原样透传；断言：宿主收到 F5。
- R-0412 输入：在 NORMAL 按媒体键；期望：原样透传；断言：宿主收到对应媒体键码。
- R-0413 输入：在 NORMAL 按物理方向键；期望：原样透传；断言：宿主收到对应方向键。
- R-0414 输入：在 NORMAL 按 m 检查帧；期望：被吞；断言：该字母无 press 帧也无 release 帧。
- R-0415 输入：在 NORMAL 按 ; 检查层；期望：被吞；断言：层保持 NORMAL。
- R-0416 输入：透传 F5；期望：不经过执行表；断言：没有 VIM_* 键码产生。
- R-0417 输入：透传媒体键；期望：不改变模式；断言：层保持 NORMAL。
- R-0418 输入：执行 NORMAL 吞键；期望：不改变模式；断言：层保持 NORMAL。
- R-0419 输入：按下左 Shift；期望：进入 NORMAL_SHIFT；断言：该格映射 LM(normal_shift_layer,MOD_LSFT)。
- R-0420 输入：按下右 Shift；期望：不进入 NORMAL_SHIFT；断言：normal_shift_layer 位为 0。
- R-0421 输入：按下左 Ctrl；期望：进入 NORMAL_CTRL；断言：该格映射 LM(normal_ctrl_layer,MOD_LCTL)。
- R-0422 输入：按下左 Ctrl 检查宿主；期望：真实 Ctrl 修饰；断言：宿主 mods 含 LCTL。
- R-0423 输入：按住左 Alt 按 a；期望：发 BASE 的 a；断言：宿主帧 mods 含 LALT 且键为 a。
- R-0424 输入：按住左 GUI 按 a；期望：发 BASE 的 a；断言：宿主帧 mods 含 LGUI 且键为 a。
- R-0425 输入：按住左 Alt 按 h；期望：仍发方向；断言：宿主帧为 LALT+Left。
- R-0426 输入：按住左 GUI 按 h；期望：仍发方向；断言：宿主帧为 LGUI+Left。
- R-0427 输入：按住左 Alt 按 j；期望：仍发方向；断言：宿主帧为 LALT+Down。
- R-0428 输入：按住左 Alt 按 l；期望：仍发方向；断言：宿主帧为 LALT+Right。
- R-0429 输入：按住左 Alt 按 k；期望：仍发方向；断言：宿主帧为 LALT+Up。
- R-0430 输入：按住左 Alt 按 v；期望：透传字母 v；断言：不进入 VISUAL 且帧键码为 v。
- R-0431 输入：按住左 Alt 按 d；期望：透传字母 d；断言：不进入 D_OP。
- R-0432 输入：按住左 Alt 按 1；期望：透传数字 1；断言：count 保持 0。
- R-0433 输入：按住左 GUI 按 g；期望：透传 g；断言：不进入 G 层。
- R-0434 输入：按住左 Alt 与左 Ctrl 按 f；期望：影子优先；断言：发 Alt+Ctrl+f，不发 PageDown。
- R-0435 输入：按住左 Alt 与左 Shift 按 d；期望：发 Alt+D；断言：帧 mods 含 LALT 与 LSFT 且键为 d。
- R-0436 输入：按住左 Alt 按 F5；期望：透传 Alt+F5；断言：宿主帧 mods 含 LALT 且键为 F5。
- R-0437 输入：按住左 Alt 按音量键；期望：透传 Alt+媒体键；断言：媒体键与 LALT 同帧。
- R-0438 输入：单独按左 Alt；期望：发 LALT；断言：宿主收到 LALT 按下与抬起。
- R-0439 输入：单独按右 Alt 并短按；期望：进入鼠标；断言：不产生 RAlt 帧。
- R-0440 输入：在 NORMAL 按住 Caps；期望：进入 CAPS_HOLD；断言：layer_state 含 caps_hold_layer。
- R-0441 输入：Caps+C；期望：Ctrl+C；断言：宿主帧 mods 含 LCTL 且键为 c。
- R-0442 输入：按住 Fn；期望：Fn 优先；断言：NORMAL 的 vim 行为暂停。
- R-0443 输入：Fn+Caps；期望：切换 vim；断言：vim_enabled 取反。
- R-0444 输入：在 NORMAL 按 Esc；期望：走 Esc 判定；断言：不直接透传字母 Esc 给层表。
- R-0445 输入：在 NORMAL 按 Shift+Esc；期望：走 Esc 判定；断言：不产生 ~ 或 `。
- R-0446 输入：在 NORMAL 按 g 后按 x；期望：回 NORMAL 重识别 x；断言：产生 VIM_X 删除一个字符。
- R-0447 输入：在 NORMAL 按 g 后按 Esc；期望：回 NORMAL 且不消费；断言：宿主收到一帧 Esc。
- R-0448 输入：在 NORMAL 按 g 后按 g；期望：到文档首；断言：发 Ctrl+Home 后回 NORMAL。
- R-0449 输入：在 NORMAL 按 3 检查 RGB；期望：黄灯；断言：状态色为 #FFFF00。
- R-0450 输入：在 NORMAL 按 3 后按 v；期望：清计数并进 VISUAL；断言：count==0 且层为 VISUAL。
- R-0451 输入：在 NORMAL 按 3 后按 d；期望：保留计数进 D_OP；断言：count==3 且层为 D_OP。
- R-0452 输入：在 NORMAL 按 3 后按 0；期望：到行首并清计数；断言：发 Home 且 count==0。
- R-0453 输入：在 NORMAL 按 3 后按 Esc；期望：清计数；断言：count==0。
- R-0454 输入：在 NORMAL 按 3 后按 F5；期望：透传且计数保留；断言：宿主收到 F5 且 count==3。
- R-0455 输入：在 NORMAL 按 q；期望：吞掉且计数保留；断言：count 不变。
- R-0456 输入：关闭 vim；期望：回 BASE 层；断言：current_layer()==base_layer。
- R-0457 输入：从 NORMAL 进鼠标；期望：记录来源层；断言：mouse_return_layer==normal_layer。
- R-0458 输入：在 NORMAL 短按右 Alt；期望：进鼠标；断言：当前层为 MOUSE。
- R-0459 输入：在 NORMAL 长按右 Alt；期望：当普通 RAlt；断言：不切层且发 RAlt。
- R-0460 输入：检查 NORMAL 层产出键码；期望：封闭；断言：只出现层表登记的 VIM_*、原生宿主键或 KC_NO。
- R-0461 输入：检查 NORMAL 层未定义字母格；期望：写 KC_NO；断言：该格不产生宿主键。
- R-0462 输入：检查 NORMAL 层非目标格；期望：不使用 VIM_PASSTHRU；断言：VIM_PASSTHRU 只出现在操作符/前缀层。
- R-0463 输入：检查 NORMAL 层穿透；期望：不使用 KC_TRNS；断言：BASE 已是底层，无需穿透。
- R-0464 输入：枚举 NORMAL 层字母位；期望：全部有定义；断言：每位要么是命令键码要么是 KC_NO。
- R-0465 输入：枚举 NORMAL 层符号位；期望：全部有定义；断言：每位要么是命令键码要么是 KC_NO。
- R-0466 输入：按下 Shift 检查映射；期望：不改 NORMAL 表；断言：映射变化来自层切换而非条件分支。
- R-0467 输入：按下 Ctrl 检查映射；期望：不改 NORMAL 表；断言：映射变化来自层切换。
- R-0468 输入：按下 Alt 检查映射；期望：不改 NORMAL 表；断言：透传来自运行时影子。
- R-0469 输入：按下 GUI 检查映射；期望：不改 NORMAL 表；断言：透传来自运行时影子。
- R-0470 输入：检查 NORMAL 层统计；期望：命令键与吞键数量固定；断言：层表中每格都有明确键码。

## G5 SHIFT 层（大写与符号）

- R-0471 输入：按下左 Shift；期望：进入 NORMAL_SHIFT；断言：LM 参数为 normal_shift_layer 与 MOD_LSFT。
- R-0472 输入：按下右 Shift；期望：不进入该层；断言：normal_shift_layer 位为 0。
- R-0473 输入：检查层表布局；期望：按物理位置列；断言：Shift+4 查的是 4 位而不是字符 $ 的独立键。
- R-0474 输入：按 Shift+v；期望：进入行选；断言：v 位映射 VIM_VLINE。
- R-0475 输入：按 Shift+v 观察帧；期望：先选整行再切层；断言：Home、Shift+End 两 tap 后层为 VISUAL_LINE。
- R-0476 输入：按 Shift+z；期望：进入保存前缀；断言：z 位映射 TO(z_layer)。
- R-0477 输入：按 Shift+.；期望：进入缩进且方向为加；断言：. 位映射 TO(indent_layer) 并置 indent_dir=+1。
- R-0478 输入：按 Shift+,；期望：进入缩进且方向为减；断言：, 位映射 TO(indent_layer) 并置 indent_dir=-1。
- R-0479 输入：按 Shift+x；期望：删前一字符；断言：x 位映射 VIM_X_UPPER。
- R-0480 输入：按 Shift+d；期望：删到行尾；断言：d 位映射 VIM_D_UPPER。
- R-0481 输入：按 Shift+c；期望：改到行尾；断言：c 位映射 VIM_C_UPPER。
- R-0482 输入：按 Shift+y；期望：行级复制；断言：y 位映射 VIM_Y_UPPER。
- R-0483 输入：按 Shift+s；期望：改整行；断言：s 位映射 VIM_S_UPPER。
- R-0484 输入：按 Shift+w；期望：下一词首；断言：w 位映射 VIM_W_UPPER。
- R-0485 输入：按 Shift+b；期望：上一词首；断言：b 位映射 VIM_B_UPPER。
- R-0486 输入：按 Shift+e；期望：词尾；断言：e 位映射 VIM_E_UPPER。
- R-0487 输入：按 Shift+j；期望：合并行；断言：j 位映射 VIM_J_UPPER。
- R-0488 输入：按 Shift+g；期望：文档末；断言：g 位映射 VIM_G_UPPER。
- R-0489 输入：按 Shift+p；期望：粘贴到光标前；断言：p 位映射 VIM_P_UPPER。
- R-0490 输入：按 Shift+i；期望：行首插入；断言：i 位映射 VIM_I_UPPER。
- R-0491 输入：按 Shift+a；期望：行尾插入；断言：a 位映射 VIM_A_UPPER。
- R-0492 输入：按 Shift+o；期望：上方开行；断言：o 位映射 VIM_O_UPPER。
- R-0493 输入：按 Shift+4；期望：行尾；断言：4 位映射 VIM_DOLLAR。
- R-0494 输入：按 Shift+6；期望：首个非空白；断言：6 位映射 VIM_CARET。
- R-0495 输入：按 Shift+=；期望：下一行行首；断言：= 位映射 VIM_DOWN_HOME。
- R-0496 输入：按 Shift+1；期望：吞掉；断言：1 位为 KC_NO 且零帧。
- R-0497 输入：按 Shift+2；期望：吞掉；断言：2 位为 KC_NO 且零帧。
- R-0498 输入：按 Shift+3；期望：吞掉；断言：3 位为 KC_NO 且零帧。
- R-0499 输入：按 Shift+5；期望：吞掉；断言：5 位为 KC_NO 且零帧。
- R-0500 输入：按 Shift+7；期望：吞掉；断言：7 位为 KC_NO 且零帧。
- R-0501 输入：按 Shift+8；期望：吞掉；断言：8 位为 KC_NO 且零帧。
- R-0502 输入：按 Shift+9；期望：吞掉；断言：9 位为 KC_NO 且零帧。
- R-0503 输入：按 Shift+0；期望：吞掉；断言：0 位为 KC_NO 且零帧。
- R-0504 输入：按 Shift+-；期望：吞掉；断言：- 位为 KC_NO 且零帧。
- R-0505 输入：按 Shift+[；期望：吞掉；断言：零帧。
- R-0506 输入：按 Shift+]；期望：吞掉；断言：零帧。
- R-0507 输入：按 Shift+;；期望：吞掉；断言：零帧。
- R-0508 输入：按 Shift+'；期望：吞掉；断言：零帧。
- R-0509 输入：按 Shift+/；期望：吞掉；断言：零帧。
- R-0510 输入：按 Shift+\；期望：吞掉；断言：零帧。
- R-0511 输入：按 Shift+`；期望：吞掉；断言：零帧。
- R-0512 输入：按 Shift+m；期望：白名单外吞掉；断言：零帧。
- R-0513 输入：按 Shift+n；期望：吞掉；断言：零帧。
- R-0514 输入：按 Shift+q；期望：吞掉；断言：零帧。
- R-0515 输入：按 Shift+r；期望：吞掉；断言：零帧。
- R-0516 输入：按 Shift+t；期望：吞掉；断言：零帧。
- R-0517 输入：按 Shift+f；期望：吞掉；断言：零帧。
- R-0518 输入：按 Shift+H；期望：不提供；断言：h 位为 KC_NO。
- R-0519 输入：按 Shift+K；期望：不提供；断言：k 位为 KC_NO。
- R-0520 输入：按 Shift+L；期望：不提供；断言：l 位为 KC_NO。
- R-0521 输入：松开左 Shift；期望：回 NORMAL；断言：normal_shift_layer 位清零。
- R-0522 输入：检查 VIM_D_UPPER 发键；期望：先清物理 Shift；断言：Shift+End 帧的 LSFT 来自执行表而非物理键。
- R-0523 输入：执行 Shift+d；期望：不会变成 Ctrl+Shift+X；断言：Ctrl+X 帧只含 LCTL。
- R-0524 输入：执行 Shift+c；期望：序列末尾进 Insert；断言：Ctrl+X 后层为 BASE。
- R-0525 输入：执行 Shift+y；期望：行级复制并补 Esc；断言：Ctrl+C 后出现 Esc 帧。
- R-0526 输入：执行 Shift+s；期望：留空行并进 Insert；断言：序列含 Shift+Enter 与 Left。
- R-0527 输入：执行 Shift+j；期望：合并下一行；断言：帧序为 End、Space、Delete、Left。
- R-0528 输入：执行 Shift+g；期望：文档末；断言：帧序为 Ctrl+End 一个 tap。
- R-0529 输入：执行 Shift+p；期望：光标前粘贴；断言：帧序为 Ctrl+V 一个 tap。
- R-0530 输入：执行 Shift+i；期望：行首插入；断言：帧序为 Home 一个 tap 后进 BASE。
- R-0531 输入：执行 Shift+a；期望：行尾插入；断言：帧序为 End 一个 tap 后进 BASE。
- R-0532 输入：执行 Shift+o；期望：上方开行；断言：帧序为 Home、Shift+Enter、Up 后进 BASE。
- R-0533 输入：执行 Shift+x；期望：删前一字符；断言：帧序为 Backspace 一个 tap。
- R-0534 输入：执行 Shift+w；期望：与 w 输出相同；断言：帧序为 Ctrl+Right。
- R-0535 输入：执行 Shift+b；期望：与 b 输出相同；断言：帧序为 Ctrl+Left。
- R-0536 输入：执行 Shift+e；期望：与 e 输出相同；断言：帧序为 Ctrl+Right。
- R-0537 输入：执行 Shift+4；期望：行尾；断言：帧序为 End 一个 tap 且 mods 无 LSFT。
- R-0538 输入：执行 Shift+6；期望：行首非空白；断言：帧序为 Home 一个 tap 且 mods 无 LSFT。
- R-0539 输入：执行 Shift+=；期望：下一行行首；断言：帧序为 Down、Home 两个 tap。
- R-0540 输入：执行 Shift+4 后检查 Shift 状态；期望：命令帧不带 Shift；断言：End 帧 LSFT 位为 0。
- R-0541 输入：执行 Shift+6 后检查 Shift 状态；期望：命令帧不带 Shift；断言：Home 帧 LSFT 位为 0。
- R-0542 输入：执行 Shift+= 后检查 Shift 状态；期望：命令帧不带 Shift；断言：Down 与 Home 帧 LSFT 位为 0。
- R-0543 输入：命令结束后仍按住 Shift；期望：恢复修饰；断言：后续键帧 mods 含 LSFT。
- R-0544 输入：按 Shift+Enter；期望：透传；断言：宿主收到 Shift+Enter。
- R-0545 输入：按 Shift+Tab；期望：透传；断言：宿主收到 Shift+Tab。
- R-0546 输入：按 Shift+Backspace；期望：透传 BASE 值；断言：宿主收到 Shift+Backspace。
- R-0547 输入：按 Shift+Space；期望：透传 BASE 值；断言：宿主收到 Shift+Space。
- R-0548 输入：按 Shift+方向键；期望：透传；断言：宿主收到 Shift+对应方向。
- R-0549 输入：按 Shift+Esc 且当前为 Normal；期望：走 Esc 判定；断言：不产生 ~ 或 `。
- R-0550 输入：按 Shift+F5；期望：透传；断言：宿主收到 Shift+F5。
- R-0551 输入：按 Shift+媒体键；期望：透传；断言：宿主收到 Shift+媒体键。
- R-0552 输入：按 Shift+4 检查产出；期望：符号而不是计数；断言：count 保持 0。
- R-0553 输入：按 Shift+6 检查产出；期望：符号而不是计数；断言：count 保持 0。
- R-0554 输入：在 NORMAL 按 4；期望：计数 4；断言：与 Shift+4 的 VIM_DOLLAR 不同。
- R-0555 输入：在 NORMAL 按 6；期望：计数 6；断言：与 Shift+6 的 VIM_CARET 不同。
- R-0556 输入：检查计数与符号位置；期望：不共用；断言：4 位非 Shift 是 VIM_4、Shift 是 VIM_DOLLAR。
- R-0557 输入：检查 6 位；期望：不共用；断言：6 位非 Shift 是 VIM_6、Shift 是 VIM_CARET。
- R-0558 输入：执行 Shift+d 且 count=3；期望：3D 生效；断言：Ctrl+X 出现三次或等价三行删除帧。
- R-0559 输入：执行 Shift+c 且 count=3；期望：3C 只进一次 Insert；断言：Insert 进入次数为 1。
- R-0560 输入：执行 Shift+y 且 count=3；期望：3Y 复制三行；断言：行级复制序列出现三次或等价范围。
- R-0561 输入：右 Shift 按下并等待；期望：不进入 NORMAL_SHIFT；断言：normal_shift_layer 位保持 0。
- R-0562 输入：右 Shift+a；期望：临时补左 Shift 得到 A；断言：宿主帧为 LSFT+a。
- R-0563 输入：右 Shift+左 Ctrl+C；期望：Ctrl+Shift+C；断言：帧 mods 含 LCTL 与 LSFT。
- R-0564 输入：单独按右 Shift；期望：不发送；断言：右 Shift 零帧。
- R-0565 输入：松开右 Shift；期望：撤下补的左 Shift；断言：宿主收到 LSFT 抬起。
- R-0566 输入：Insert 下右 Shift+1；期望：F1；断言：宿主帧为 F1。
- R-0567 输入：Insert 下右 Shift+9；期望：F9；断言：宿主帧为 F9。
- R-0568 输入：Insert 下右 Shift+0；期望：F10；断言：宿主帧为 F10。
- R-0569 输入：Insert 下右 Shift+-；期望：F11；断言：宿主帧为 F11。
- R-0570 输入：Insert 下右 Shift+=；期望：F12；断言：宿主帧为 F12。
- R-0571 输入：Normal 下右 Shift+3；期望：零帧计数；断言：count==3 且无 F3 帧。
- R-0572 输入：Visual 下右 Shift+3；期望：零帧计数；断言：count==3 且无 F3 帧。
- R-0573 输入：Visual-Line 下右 Shift+3；期望：零帧计数；断言：count==3 且无 F3 帧。
- R-0574 输入：检查右 Shift 修饰；期望：不补左 Shift 的悬空修饰；断言：计数路径结束后无 LSFT 残留。
- R-0575 输入：检查 H/K/L；期望：文档不提供；断言：这三个物理位在 SHIFT 层均为 KC_NO。
- R-0576 输入：检查 J/S/V/G 提供；期望：四位都有命令；断言：j/s/v/g 位分别产出对应 VIM_*。
- R-0577 输入：检查 Shift 层统计；期望：所有非白名单键都有明确吞或透传结果；断言：不存在未定义格。

## G6 CTRL / Caps

- R-0578 输入：按下左 Ctrl；期望：进入 NORMAL_CTRL；断言：LM 参数为 normal_ctrl_layer 与 MOD_LCTL。
- R-0579 输入：检查 LM 行为；期望：真实 Ctrl 发给宿主；断言：宿主 mods 含 LCTL。
- R-0580 输入：在 NORMAL 按 Ctrl+f；期望：下翻页；断言：f 位映射 VIM_CTRL_F。
- R-0581 输入：在 NORMAL 按 Ctrl+b；期望：上翻页；断言：b 位映射 VIM_CTRL_B。
- R-0582 输入：按 Ctrl+n；期望：透传 BASE 值；断言：n 位键码等于 BASE 层 n，不是 KC_TRNS。
- R-0583 输入：按 Ctrl+c；期望：宿主收到 Ctrl+c；断言：帧 mods 含 LCTL 且键为 c。
- R-0584 输入：按 Ctrl+v；期望：宿主收到 Ctrl+v；断言：帧 mods 含 LCTL 且键为 v。
- R-0585 输入：按 Ctrl+z；期望：宿主收到 Ctrl+z；断言：帧 mods 含 LCTL 且键为 z。
- R-0586 输入：按 Ctrl+a；期望：宿主收到 Ctrl+a；断言：帧 mods 含 LCTL 且键为 a。
- R-0587 输入：按 Ctrl+x；期望：宿主收到 Ctrl+x；断言：帧 mods 含 LCTL 且键为 x。
- R-0588 输入：按 Ctrl+s；期望：宿主收到 Ctrl+s；断言：帧 mods 含 LCTL 且键为 s。
- R-0589 输入：按 Ctrl+r；期望：宿主收到 Ctrl+r；断言：帧 mods 含 LCTL 且键为 r。
- R-0590 输入：执行 VIM_CTRL_F；期望：发 PageDown；断言：帧键码为 PageDown。
- R-0591 输入：执行 VIM_CTRL_B；期望：发 PageUp；断言：帧键码为 PageUp。
- R-0592 输入：执行 VIM_CTRL_F 检查修饰；期望：不发成 Ctrl+PageDown；断言：两帧 mods 的 LCTL 位为 0。
- R-0593 输入：执行 VIM_CTRL_B 检查修饰；期望：不发成 Ctrl+PageUp；断言：两帧 mods 的 LCTL 位为 0。
- R-0594 输入：执行 VIM_CTRL_F 时按住 Shift/Alt/GUI；期望：清全部物理修饰；断言：帧 mods 为 0。
- R-0595 输入：执行 VIM_CTRL_F 后仍按住 Ctrl；期望：恢复 Ctrl；断言：后续普通键帧 mods 含 LCTL。
- R-0596 输入：松开左 Ctrl；期望：回 NORMAL；断言：normal_ctrl_layer 位清零。
- R-0597 输入：按 Ctrl+3；期望：透传 BASE 数字；断言：宿主收到 Ctrl+3，count 不记录。
- R-0598 输入：按 Ctrl+;；期望：透传 BASE 符号；断言：宿主收到 Ctrl+;。
- R-0599 输入：按 Ctrl+方向键；期望：透传；断言：宿主收到 Ctrl+方向。
- R-0600 输入：按 Ctrl+F5；期望：透传；断言：宿主收到 Ctrl+F5。
- R-0601 输入：按 Ctrl+Enter；期望：透传；断言：宿主收到 Ctrl+Enter。
- R-0602 输入：按 Ctrl+Tab；期望：透传；断言：宿主收到 Ctrl+Tab。
- R-0603 输入：按 Ctrl+Esc；期望：走 Esc 判定；断言：不产生 Ctrl+Esc 帧。
- R-0604 输入：按 Ctrl+h；期望：透传 Ctrl+h；断言：不发 Left。
- R-0605 输入：按 Ctrl+j；期望：透传 Ctrl+j；断言：不发 Down。
- R-0606 输入：按 Ctrl+k；期望：透传 Ctrl+k；断言：不发 Up。
- R-0607 输入：按 Ctrl+l；期望：透传 Ctrl+l；断言：不发 Right。
- R-0608 输入：按 Ctrl+Shift+f；期望：仍下翻页；断言：帧为 PageDown 且清全部修饰。
- R-0609 输入：按住 Alt 再按 Ctrl+f；期望：影子优先；断言：发 Alt+Ctrl+f，不发 PageDown。
- R-0610 输入：按住 GUI 再按 Ctrl+b；期望：影子优先；断言：发 GUI+Ctrl+b，不发 PageUp。
- R-0611 输入：检查 NORMAL_CTRL 层；期望：没有切层键；断言：该层无 TO/LM 动作。
- R-0612 输入：检查 NORMAL_CTRL 层；期望：没有移动映射；断言：h/j/k/l 位是 BASE 字母而非方向。
- R-0613 输入：检查 NORMAL_CTRL 层；期望：没有字母成单键；断言：不存在独立左/右方向映射。
- R-0614 输入：检查 NORMAL_CTRL 层；期望：非 vim 键透传；断言：未定义位写 BASE 值。
- R-0615 输入：按住 Fn 再按 Ctrl；期望：Fn 优先；断言：不进入 NORMAL_CTRL。
- R-0616 输入：单击 Caps；期望：Caps=左 Ctrl；断言：按下发 LCTL、松开发 LCTL。
- R-0617 输入：按住 Caps；期望：宿主 Ctrl 保持按下；断言：LCTL 按下后无抬起直到 Caps 松开。
- R-0618 输入：松开 Caps；期望：释放 Ctrl；断言：宿主收到 LCTL 抬起。
- R-0619 输入：Caps+C；期望：Ctrl+C；断言：宿主帧 mods 含 LCTL 且键为 c。
- R-0620 输入：Caps+任意字母；期望：Ctrl+字母；断言：帧 mods 含 LCTL 且键为该字母。
- R-0621 输入：Caps+h；期望：Ctrl+h；断言：不发 Left。
- R-0622 输入：Caps+数字；期望：Ctrl+数字；断言：帧 mods 含 LCTL 且键为该数字。
- R-0623 输入：Caps+Shift；期望：两个修饰叠加；断言：宿主 mods 含 LCTL 与 LSFT。
- R-0624 输入：长按 Caps 2s；期望：不进入特殊模式；断言：仅保持 Ctrl，无层切换。
- R-0625 输入：Fn+Caps；期望：切换 vim；断言：VIM_TOGGLE 执行一次。
- R-0626 输入：Fn+Caps 检查 Caps 功能；期望：Fn 优先；断言：不触发 Caps=Ctrl。
- R-0627 输入：开启 vim；期望：从 Insert 开始；断言：current_layer()==base_layer。
- R-0628 输入：开启 vim；期望：强制 BASE；断言：layer_state 只含 base_layer。
- R-0629 输入：开启 vim 检查 RGB；期望：绿色；断言：状态色为 #00FF00。
- R-0630 输入：关闭 vim；期望：强制 BASE；断言：layer_state 只含 base_layer。
- R-0631 输入：关闭 vim；期望：清计数；断言：count==0。
- R-0632 输入：关闭 vim；期望：清宽限；断言：grace_deadline==0。
- R-0633 输入：关闭 vim；期望：清 g 记忆；断言：g_pending==false。
- R-0634 输入：关闭 vim；期望：清消费栈；断言：consume_depth==0。
- R-0635 输入：关闭 vim；期望：零帧；断言：frame_count 不变。
- R-0636 输入：vim 关闭时按 Caps；期望：发 CapsLock；断言：宿主帧键码为 CapsLock。
- R-0637 输入：vim 开启时按 Caps；期望：不发 CapsLock；断言：宿主 key 不为 CapsLock。
- R-0638 输入：vim 关闭时按 Caps；期望：不是 Ctrl；断言：宿主 mods 不含 LCTL。
- R-0639 输入：vim 关闭时按右 Shift；期望：普通修饰；断言：宿主收到 RShift。
- R-0640 输入：vim 关闭时按 Esc；期望：普通 Esc；断言：宿主收到 Esc 按下与抬起。
- R-0641 输入：vim 关闭时检查层；期望：BASE；断言：current_layer()==base_layer。
- R-0642 输入：vim 关闭时按 Fn+1；期望：F1；断言：Fn 功能仍可用。
- R-0643 输入：vim 关闭时短按右 Alt；期望：鼠标模式可用；断言：current_layer()==mouse_layer。
- R-0644 输入：检查 CAPS_HOLD 字母位；期望：BASE 值；断言：每位等于 BASE 层同位置键码。
- R-0645 输入：检查 CAPS_HOLD 数字位；期望：BASE 值；断言：每位等于 BASE 层同位置键码。
- R-0646 输入：Caps 按住按 Enter；期望：透传；断言：宿主收到 Ctrl+Enter 或 BASE Enter 加 LCTL。
- R-0647 输入：Caps 按住按 Tab；期望：透传；断言：宿主收到 Ctrl+Tab 或 BASE Tab 加 LCTL。
- R-0648 输入：Caps 按住按 F5；期望：透传；断言：宿主收到 Ctrl+F5。
- R-0649 输入：Caps 按住按 Fn；期望：Fn 优先；断言：不输出 Ctrl 字符。
- R-0650 输入：Caps 按住按 Esc；期望：走 Esc 判定；断言：不产生 Ctrl+Esc。
- R-0651 输入：鼠标模式按 Caps；期望：按 Ctrl 处理并退出鼠标；断言：layer 回原模式且重新识别 Caps。
- R-0652 输入：检查 Caps 组合判定；期望：查影子；断言：Caps 的物理修饰位在 shadow_mods 中置位。

## G7 VISUAL / VISUAL_LINE

- R-0653 输入：在 NORMAL 按 v；期望：进入字符选并立刻可见选区；断言：先发 Shift+Right 一个 tap。
- R-0654 输入：按 v 检查预选帧；期望：修饰为 Shift；断言：Shift+Right 两帧 mods 均含 LSFT。
- R-0655 输入：按 v 检查选区；期望：选中光标下 1 个字符；断言：宿主选区长度为 1。
- R-0656 输入：按 v 检查层；期望：VISUAL；断言：layer_state 只含 visual_layer 位。
- R-0657 输入：VISUAL 按 h；期望：向左扩选；断言：帧为 Shift+Left。
- R-0658 输入：VISUAL 按 j；期望：向下扩选；断言：帧为 Shift+Down。
- R-0659 输入：VISUAL 按 k；期望：向上扩选；断言：帧为 Shift+Up。
- R-0660 输入：VISUAL 按 l；期望：向右扩选；断言：帧为 Shift+Right。
- R-0661 输入：VISUAL 按 w；期望：扩到下一词首；断言：帧为 Ctrl+Shift+Right。
- R-0662 输入：VISUAL 按 e；期望：扩到词尾；断言：帧为 Ctrl+Shift+Right。
- R-0663 输入：VISUAL 按 b；期望：扩到上一词首；断言：帧为 Ctrl+Shift+Left。
- R-0664 输入：VISUAL 按 0；期望：扩到行首；断言：帧为 Shift+Home。
- R-0665 输入：VISUAL 按 ^；期望：扩到首个非空白；断言：帧为 Shift+Home。
- R-0666 输入：VISUAL 按 $；期望：扩到行尾；断言：帧为 Shift+End。
- R-0667 输入：VISUAL 按 G；期望：扩到文档末；断言：帧为 Ctrl+Shift+End。
- R-0668 输入：VISUAL 按 g 再按 g；期望：扩到文档首；断言：帧为 Ctrl+Shift+Home。
- R-0669 输入：VISUAL 按 d；期望：删除选区；断言：帧为 Ctrl+X 后回 NORMAL。
- R-0670 输入：VISUAL 按 x；期望：删除选区；断言：帧为 Ctrl+X 后回 NORMAL。
- R-0671 输入：VISUAL 按 y；期望：复制选区；断言：帧为 Ctrl+C、Esc 后回 NORMAL。
- R-0672 输入：VISUAL 按 c；期望：剪选区并插入；断言：帧为 Ctrl+X 后层为 BASE。
- R-0673 输入：VISUAL 按 s；期望：剪选区并插入；断言：帧序与 c 一致且层为 BASE。
- R-0674 输入：VISUAL 按 p；期望：粘贴覆盖；断言：帧为 Ctrl+V、Esc 后回 NORMAL。
- R-0675 输入：VISUAL 按非法键 i；期望：吞掉；断言：零帧且仍为 VISUAL。
- R-0676 输入：VISUAL 按 Z；期望：吞掉；断言：零帧且仍为 VISUAL。
- R-0677 输入：VISUAL 按 >；期望：吞掉；断言：零帧且仍为 VISUAL。
- R-0678 输入：VISUAL 按数字 3；期望：作为计数前缀；断言：零帧且 count==3。
- R-0679 输入：VISUAL 按 3 后按 l；期望：扩选 3 字符；断言：Shift+Right 出现 3 次按下。
- R-0680 输入：VISUAL 按 3 后按 w；期望：扩选 3 词；断言：Ctrl+Shift+Right 出现 3 次。
- R-0681 输入：VISUAL 按 3 后按 j；期望：扩选 3 行；断言：Shift+Down 出现 3 次。
- R-0682 输入：VISUAL 按 3 后按 Esc；期望：丢弃计数并退出；断言：count==0 且回 NORMAL。
- R-0683 输入：VISUAL 按数字；期望：不产生多键 pending；断言：pending 恒为 false。
- R-0684 输入：VISUAL 按数字；期望：不进入状态机；断言：实现无 ST_* 状态变量。
- R-0685 输入：VISUAL 按左 Shift；期望：进入 VISUAL_SHIFT；断言：visual_shift_layer 位置位。
- R-0686 输入：VISUAL_LINE 按左 Shift；期望：进入同一个 VISUAL_SHIFT；断言：层号相同。
- R-0687 输入：VISUAL 按 Esc；期望：退选区回 NORMAL；断言：补发恰好一个 Esc tap。
- R-0688 输入：VISUAL 按 Esc 检查帧；期望：恰好 2 帧；断言：键为 Esc、mods 为 0。
- R-0689 输入：VISUAL 按 V；期望：切行选；断言：层为 VISUAL_LINE。
- R-0690 输入：NORMAL_SHIFT 按 V；期望：进行选；断言：先 Home、Shift+End 再切 VISUAL_LINE。
- R-0691 输入：执行 VIM_VLINE；期望：选中整行；断言：帧序为 Home、Shift+End 共 4 帧。
- R-0692 输入：执行 VIM_VLINE 检查修饰；期望：先 Home 后 Shift+End；断言：Home 帧 mods 为 0、Shift+End 帧含 LSFT。
- R-0693 输入：VISUAL_LINE 按 h；期望：行范围不变；断言：零帧。
- R-0694 输入：VISUAL_LINE 按 l；期望：行范围不变；断言：零帧。
- R-0695 输入：VISUAL_LINE 按 0；期望：行范围不变；断言：零帧。
- R-0696 输入：VISUAL_LINE 按 ^；期望：行范围不变；断言：零帧。
- R-0697 输入：VISUAL_LINE 按 $；期望：行范围不变；断言：零帧。
- R-0698 输入：VISUAL_LINE 按 j；期望：向下扩整行；断言：帧为 Shift+Down。
- R-0699 输入：VISUAL_LINE 按 k；期望：向上扩整行；断言：帧为 Shift+Up。
- R-0700 输入：VISUAL_LINE 按 w；期望：扩展下一行；断言：帧为 Shift+Down。
- R-0701 输入：VISUAL_LINE 按 e；期望：扩展下一行；断言：帧为 Shift+Down。
- R-0702 输入：VISUAL_LINE 按 b；期望：扩展上一行；断言：帧为 Shift+Up。
- R-0703 输入：VISUAL_LINE 按 G；期望：扩到文档末；断言：帧为 Ctrl+Shift+End。
- R-0704 输入：VISUAL_LINE 按 g 再按 g；期望：扩到文档首；断言：帧为 Ctrl+Shift+Home。
- R-0705 输入：VISUAL_LINE 按 d；期望：删整行；断言：帧为 Ctrl+X 后回 NORMAL。
- R-0706 输入：VISUAL_LINE 按 x；期望：删整行；断言：帧为 Ctrl+X 后回 NORMAL。
- R-0707 输入：VISUAL_LINE 按 y；期望：复制整行；断言：帧为 Ctrl+C、Esc 后回 NORMAL。
- R-0708 输入：VISUAL_LINE 按 c；期望：改整行；断言：帧为 Ctrl+X 后进 BASE。
- R-0709 输入：VISUAL_LINE 按 s；期望：改整行；断言：与 c 完全等价。
- R-0710 输入：VISUAL_LINE 按 p；期望：粘贴覆盖；断言：帧为 Ctrl+V、Esc 后回 NORMAL。
- R-0711 输入：VISUAL_LINE 按非法键 i；期望：吞掉；断言：零帧且仍为 VISUAL_LINE。
- R-0712 输入：VISUAL_LINE 按数字 3；期望：计数前缀；断言：零帧且 count==3。
- R-0713 输入：VISUAL_LINE 按 v；期望：切回字符选；断言：层为 VISUAL。
- R-0714 输入：VISUAL_LINE 按 V；期望：层表无映射吞掉；断言：零帧且仍为 VISUAL_LINE。
- R-0715 输入：行选按 y；期望：动作与方向无关；断言：无论向下或向上选区都覆盖整行。
- R-0716 输入：行选动作前检查选区；期望：先补齐整行；断言：动作帧前存在补选帧。
- R-0717 输入：行选方向为向下；期望：补齐行尾换行；断言：动作前补一次 Shift+Right。
- R-0718 输入：行选方向为向上；期望：不补行尾换行；断言：动作前无 Shift+Right。
- R-0719 输入：V y；期望：linewise 寄存器；断言：复制内容含行尾换行。
- R-0720 输入：V j y；期望：复制完整多行；断言：复制内容含每一行的换行。
- R-0721 输入：V k y；期望：复制完整多行；断言：复制内容含每一行的换行。
- R-0722 输入：V gg y；期望：复制完整多行；断言：复制内容含每一行的换行。
- R-0723 输入：V d；期望：真正删除整行；断言：宿主文本该行完全消失且不留空行。
- R-0724 输入：V c；期望：与 V s 等价；断言：两命令帧序列完全一致。
- R-0725 输入：末行无换行时 V d；期望：已知偏差留空行；断言：宿主末行变为空行。
- R-0726 输入：末行无换行时 V y；期望：已知偏差少换行；断言：寄存器末尾无换行。
- R-0727 输入：行选按 w/e/b；期望：按整行近似；断言：帧为 Shift+Down 或 Shift+Up，不发 Ctrl+Shift+方向。
- R-0728 输入：行选动作后检查光标；期望：停在活动端；断言：光标位于 cursor 端而非选区首行。
- R-0729 输入：用 G 扩选后反向移动；期望：已知偏差；断言：测试标记为预期偏差而不是通过。
- R-0730 输入：v 后按 b 再按 d；期望：已知偏差可能空选区；断言：记录偏差并断言不崩溃。
- R-0731 输入：V y 后按 p；期望：行级粘贴；断言：在下一行新建一行粘贴。
- R-0732 输入：执行超长行选扩展；期望：最多 256 个按键动作；断言：动作计数不超过 256。
- R-0733 输入：行选达到上限后继续同向移动；期望：不扩展但不丢键；断言：无非法帧且层正确。
- R-0734 输入：按 3G；期望：计数丢弃；断言：只发一次 Ctrl+End 且 count==0。
- R-0735 输入：按 3gg；期望：计数丢弃；断言：只发一次 Ctrl+Home 且 count==0。
- R-0736 输入：可视按 p；期望：不更新宿主剪贴板；断言：宿主剪贴板内容不变。
- R-0737 输入：V 后按 v 切字符选；期望：已知宿主选区仍整行；断言：记录该偏差且层为 VISUAL。
- R-0738 输入：检查 VISUAL_SHIFT 白名单；期望：只含 d/c/y/g/v 与 4/6；断言：其余字母为吞键。
- R-0739 输入：VISUAL_SHIFT 按 d；期望：删到行尾；断言：产出 VIM_D_UPPER。
- R-0740 输入：VISUAL_SHIFT 按 c；期望：改到行尾；断言：产出 VIM_C_UPPER。
- R-0741 输入：VISUAL_SHIFT 按 y；期望：复制行；断言：产出 VIM_Y_UPPER。
- R-0742 输入：VISUAL_SHIFT 按 g；期望：扩到文档末；断言：产出 VIM_G_UPPER。
- R-0743 输入：VISUAL_SHIFT 字符选按 v；期望：切行选；断言：层为 VISUAL_LINE。
- R-0744 输入：VISUAL_SHIFT 行选按 v；期望：切字符选；断言：层为 VISUAL。
- R-0745 输入：VISUAL_SHIFT 按 4；期望：扩到行尾；断言：产出 VIM_DOLLAR。
- R-0746 输入：VISUAL_SHIFT 按 6；期望：扩到行首；断言：产出 VIM_CARET。
- R-0747 输入：VISUAL_SHIFT 按其余键；期望：吞掉；断言：零帧且仍在该层。
- R-0748 输入：VISUAL_SHIFT 松开 Shift；期望：回进入时模式；断言：字符选回 VISUAL、行选回 VISUAL_LINE。
- R-0749 输入：字符选按 Shift+D；期望：删到行尾；断言：Ctrl+X 后回 NORMAL。
- R-0750 输入：行选按 Shift+D；期望：删整行；断言：Ctrl+X 后回 NORMAL。
- R-0751 输入：字符选按 Shift+C；期望：改到行尾；断言：Ctrl+X 后进 BASE。
- R-0752 输入：行选按 Shift+C；期望：改整行；断言：Ctrl+X 后进 BASE。
- R-0753 输入：字符选按 Shift+Y；期望：复制行；断言：Ctrl+C、Esc 后回 NORMAL。
- R-0754 输入：行选按 Shift+Y；期望：复制整行；断言：Ctrl+C、Esc 后回 NORMAL。
- R-0755 输入：VISUAL_SHIFT 按 4 检查计数；期望：符号不是计数；断言：count 保持 0。
- R-0756 输入：VISUAL_SHIFT 按 6 检查计数；期望：符号不是计数；断言：count 保持 0。
- R-0757 输入：VISUAL_SHIFT 按其它数字；期望：吞掉；断言：零帧。
- R-0758 输入：VISUAL_SHIFT 按 j；期望：白名单外吞掉；断言：零帧。
- R-0759 输入：VISUAL_SHIFT 按 k；期望：吞掉；断言：零帧。
- R-0760 输入：VISUAL_SHIFT 按 h；期望：吞掉；断言：零帧。
- R-0761 输入：VISUAL_SHIFT 按 l；期望：吞掉；断言：零帧。
- R-0762 输入：VISUAL 的 G 层按 g；期望：扩到文档首后回 VISUAL；断言：帧为 Ctrl+Shift+Home 且层为 VISUAL。
- R-0763 输入：VISUAL_LINE 的 G 层按 g；期望：扩到文档首后回 VLINE；断言：层为 VISUAL_LINE。
- R-0764 输入：NORMAL 的 G 层按 g；期望：到文档首后回 NORMAL；断言：层为 NORMAL。
- R-0765 输入：G 层按非 g 键；期望：回原模式重识别；断言：该键按原模式语义执行。
- R-0766 输入：G 层按 Esc；期望：回原模式；断言：可视模式下再按 Esc 规则处理。
- R-0767 输入：进入可视；期望：anchor 记录固定端；断言：anchor==进入时 cursor。
- R-0768 输入：进入可视；期望：cursor 记录活动端；断言：cursor 初始等于 anchor。
- R-0769 输入：进入可视；期望：dir=R；断言：dir 字段为向右。
- R-0770 输入：进入行选；期望：off 记录行偏移；断言：off 初值为 0。
- R-0771 输入：VISUAL 按 h/l；期望：移动 cursor；断言：anchor 不变、cursor 列变化。
- R-0772 输入：VISUAL 按 j/k；期望：移动 cursor；断言：cursor 行变化。
- R-0773 输入：行选扩展；期望：off 随行数变化；断言：off 等于活动端减 anchor 的行数。
- R-0774 输入：G/gg 扩选后检查 off；期望：off 失效；断言：后续不允许用 off 反向计算。
- R-0775 输入：可视动作执行前；期望：先补齐 anchor 到 cursor；断言：动作帧前有补选动作。
- R-0776 输入：可视动作完成；期望：退出可视；断言：层回 NORMAL 或 BASE 按动作类型。
- R-0777 输入：可视反向选择；期望：测试标记需重选；断言：不承诺自动重锚。

## G8 操作符层 D/C/Y/INDENT/Z

- R-0778 输入：NORMAL 按 d；期望：进入 D_OP；断言：层为 delete_op_layer。
- R-0779 输入：NORMAL 按 c；期望：进入 C_OP；断言：层为 change_op_layer。
- R-0780 输入：NORMAL 按 y；期望：进入 Y_OP；断言：层为 yank_op_layer。
- R-0781 输入：D_OP 按 d；期望：删行操作符；断言：d 位映射 VIM_OP_DD。
- R-0782 输入：D_OP 按 w；期望：删词；断言：w 位映射 VIM_OP_DW。
- R-0783 输入：D_OP 按 b；期望：删到上一词首；断言：b 位映射 VIM_OP_DB。
- R-0784 输入：D_OP 按 e；期望：删到词尾；断言：e 位映射 VIM_OP_DE。
- R-0785 输入：D_OP 按 j；期望：删到下一行；断言：j 位映射 VIM_OP_DJ。
- R-0786 输入：D_OP 按 k；期望：删到上一行；断言：k 位映射 VIM_OP_DK。
- R-0787 输入：D_OP 按 l；期望：删当前字符；断言：l 位映射 VIM_OP_DL。
- R-0788 输入：D_OP 按 0；期望：删到行首；断言：0 位映射 VIM_OP_D0。
- R-0789 输入：D_OP 按 Shift+4；期望：删到行尾；断言：影子有 Shift 时映射 d$。
- R-0790 输入：D_OP 按 Shift+g；期望：删到文档末；断言：影子有 Shift 时映射 dG。
- R-0791 输入：D_OP 按 g；期望：进入 dgg 记忆；断言：g 位映射 VIM_OP_DG_OR_GG。
- R-0792 输入：D_OP 按非目标字母 h；期望：回 NORMAL 重识别；断言：发 Left 而不是删除。
- R-0793 输入：D_OP 按 Esc；期望：退出未完成命令；断言：回 NORMAL 且原样发一个 Esc tap。
- R-0794 输入：D_OP 按数字；期望：保持计数映射；断言：数字位仍产出 VIM_1..VIM_9。
- R-0795 输入：D_OP 按 3 后再按 w；期望：只更新计数不切层；断言：仍为 D_OP 且 count==3。
- R-0796 输入：执行 dd 且 count=1；期望：删一行；断言：执行 VIM_OP_DD 一次。
- R-0797 输入：执行 dd 且 count=N；期望：删 N 行；断言：执行表序列按 N 展开。
- R-0798 输入：执行 VIM_OP_DD 且 N=1；期望：先到行首；断言：帧序以 Home、Home 开始。
- R-0799 输入：执行 VIM_OP_DD 且 N=1；期望：不出现 Shift+Down；断言：Shift+Down 计数为 0。
- R-0800 输入：执行 VIM_OP_DD 且 N=2；期望：出现一次 Shift+Down；断言：Shift+Down 计数为 1。
- R-0801 输入：执行 VIM_OP_DD 且 N=3；期望：出现两次 Shift+Down；断言：Shift+Down 计数为 2。
- R-0802 输入：执行 VIM_OP_DD 且 N=4；期望：Shift 保持按住；断言：Shift 只在开头按下、结尾松开。
- R-0803 输入：执行 VIM_OP_DD；期望：先选到末字符；断言：出现 Shift+End。
- R-0804 输入：执行 VIM_OP_DD；期望：把换行纳入选区；断言：出现 Shift+Right。
- R-0805 输入：执行 VIM_OP_DD；期望：整条只删一次；断言：Ctrl+X 只出现一次。
- R-0806 输入：执行 VIM_OP_DD 后按一次 u；期望：完整恢复；断言：宿主文本回到删除前。
- R-0807 输入：在最后一行执行 dd；期望：能删最后一行；断言：最后一行消失且不在开头留空行。
- R-0808 输入：在首行执行 dd；期望：不留空行；断言：后续文本顶上且首行无空行。
- R-0809 输入：末行无换行执行 dd；期望：已知偏差；断言：删除后留一个空行并记录偏差。
- R-0810 输入：执行 2dd；期望：删两行；断言：宿主少两行且只一次 Ctrl+X。
- R-0811 输入：执行 9dd；期望：删九行；断言：动作数约 30 且一次 Ctrl+X。
- R-0812 输入：执行 dw 且 N=1；期望：删到下一词首；断言：帧序为 Ctrl+Shift+Right、Ctrl+X。
- R-0813 输入：执行 dw 且 N=3；期望：删三个词；断言：Ctrl+Shift+Right 出现三次。
- R-0814 输入：执行 db；期望：删到上一词首；断言：帧为 Ctrl+Shift+Left、Ctrl+X。
- R-0815 输入：执行 de；期望：删到词尾；断言：帧为 Ctrl+Shift+Right、Ctrl+X。
- R-0816 输入：执行 dj 且 N=1；期望：删到下一行；断言：帧序为 Home、Shift+Down、Ctrl+X。
- R-0817 输入：执行 dk；期望：删到上一行；断言：帧序为 Home、Shift+Up、Ctrl+X。
- R-0818 输入：执行 dl；期望：删当前字符；断言：帧为 Shift+Right、Ctrl+X。
- R-0819 输入：执行 d0；期望：删到行首；断言：帧为 Shift+Home、Ctrl+X。
- R-0820 输入：执行 d$；期望：删到行尾；断言：帧为 Shift+End、Ctrl+X。
- R-0821 输入：执行 dG；期望：删到文档末；断言：帧为 Ctrl+Shift+End、Ctrl+X。
- R-0822 输入：执行 dgg；期望：删到文档首；断言：帧为 Ctrl+Shift+Home、Ctrl+X。
- R-0823 输入：D_OP 按 Shift+4 检查影子；期望：用快照判断；断言：shadow_mods 含 Shift 时选择 d$。
- R-0824 输入：D_OP 按 4 且无 Shift；期望：非法目标；断言：不执行 d$，回 NORMAL 重识别。
- R-0825 输入：D_OP 按 Shift+g 检查影子；期望：立即 dG；断言：不等第二个 g。
- R-0826 输入：D_OP 按 g 且无 Shift；期望：进入 dgg 记忆；断言：g_pending==true。
- R-0827 输入：D_OP 第一次按 g；期望：不发键；断言：该 g 零帧。
- R-0828 输入：D_OP 第二次按 g；期望：执行 dgg；断言：发 Ctrl+Shift+Home、Ctrl+X。
- R-0829 输入：D_OP 按 g 后按 w；期望：回 NORMAL 重识别；断言：不执行删除，只按 NORMAL 的 w 发 Ctrl+Right。
- R-0830 输入：D_OP 按 g 后按 Esc；期望：回 NORMAL；断言：g_pending 清零且 Esc 原样发。
- R-0831 输入：D_OP 按 g 后按 3；期望：回 NORMAL 重识别计数；断言：count==3 且层为 NORMAL。
- R-0832 输入：D_OP 按 g 后按 d；期望：回 NORMAL 进 D_OP；断言：层为 D_OP 且无删除。
- R-0833 输入：D_OP 按 d 自叠；期望：dd；断言：层回 NORMAL 且执行 VIM_OP_DD。
- R-0834 输入：C_OP 按 c；期望：cc；断言：执行 VIM_OP_CC 且进 BASE。
- R-0835 输入：Y_OP 按 y；期望：yy；断言：执行 VIM_OP_YY 且回 NORMAL。
- R-0836 输入：C_OP 目标执行；期望：删范围后进 Insert；断言：每个 C 序列末尾层为 BASE。
- R-0837 输入：执行 cc；期望：留一个空行；断言：宿主该行变空且光标在空行。
- R-0838 输入：执行 cc 检查帧；期望：补 Shift+Enter 与 Left；断言：序列含这两个 tap。
- R-0839 输入：执行 cc 检查寄存器；期望：行级；断言：last_yank_kind 为行级。
- R-0840 输入：执行 Shift+s；期望：与 cc 等价；断言：帧序列与 cc 一致。
- R-0841 输入：执行 Shift+c；期望：等于 c$；断言：帧与 c$ 一致且进 BASE。
- R-0842 输入：执行 cw；期望：改到下一词首；断言：帧为 Ctrl+Shift+Right、Ctrl+X 后进 BASE。
- R-0843 输入：执行 ce；期望：改到词尾；断言：帧为 Ctrl+Shift+Right、Ctrl+X 后进 BASE。
- R-0844 输入：执行 cb；期望：改到上一词首；断言：帧为 Ctrl+Shift+Left、Ctrl+X 后进 BASE。
- R-0845 输入：执行 cj；期望：改到下一行；断言：帧为 Home、Shift+Down、Ctrl+X 后进 BASE。
- R-0846 输入：执行 ck；期望：改到上一行；断言：帧为 Home、Shift+Up、Ctrl+X 后进 BASE。
- R-0847 输入：执行 cl；期望：改当前字符；断言：帧为 Shift+Right、Ctrl+X 后进 BASE。
- R-0848 输入：执行 c0；期望：改到行首；断言：帧为 Shift+Home、Ctrl+X 后进 BASE。
- R-0849 输入：执行 c$；期望：改到行尾；断言：帧为 Shift+End、Ctrl+X 后进 BASE。
- R-0850 输入：执行 cG；期望：改到文档末；断言：帧为 Ctrl+Shift+End、Ctrl+X 后进 BASE。
- R-0851 输入：执行 cgg；期望：改到文档首；断言：帧为 Ctrl+Shift+Home、Ctrl+X 后进 BASE。
- R-0852 输入：Y_OP 目标执行；期望：只复制不改内容；断言：宿主文本不变。
- R-0853 输入：执行 yy；期望：复制行；断言：帧为 Ctrl+C、Esc 后回 NORMAL。
- R-0854 输入：执行 yw；期望：复制词；断言：帧为 Ctrl+Shift+Right、Ctrl+C、Esc。
- R-0855 输入：执行 yb；期望：复制上一词；断言：帧为 Ctrl+Shift+Left、Ctrl+C、Esc。
- R-0856 输入：执行 ye；期望：复制词尾；断言：帧为 Ctrl+Shift+Right、Ctrl+C、Esc。
- R-0857 输入：执行 yj；期望：复制到下一行；断言：帧为 Home、Shift+Down、Ctrl+C、Esc。
- R-0858 输入：执行 yk；期望：复制到上一行；断言：帧为 Home、Shift+Up、Ctrl+C、Esc。
- R-0859 输入：执行 yl；期望：复制字符；断言：帧为 Shift+Right、Ctrl+C、Esc。
- R-0860 输入：执行 y0；期望：复制到行首；断言：帧为 Shift+Home、Ctrl+C、Esc。
- R-0861 输入：执行 y$；期望：复制到行尾；断言：帧为 Shift+End、Ctrl+C、Esc。
- R-0862 输入：执行 yG；期望：复制到文档末；断言：帧为 Ctrl+Shift+End、Ctrl+C、Esc。
- R-0863 输入：执行 ygg；期望：复制到文档首；断言：帧为 Ctrl+Shift+Home、Ctrl+C、Esc。
- R-0864 输入：执行 Shift+y；期望：与 yy 等价；断言：帧序列一致且 last_yank_kind 为行级。
- R-0865 输入：操作符层按非目标字母；期望：回 NORMAL 按原语义；断言：该字母不被当作目标。
- R-0866 输入：操作符层按非 vim 键；期望：透传；断言：宿主收到该键且回 NORMAL。
- R-0867 输入：操作符层按 Esc；期望：原样发一个 Esc；断言：恰好 2 帧且层回 NORMAL。
- R-0868 输入：操作符层按 Esc 后检查 count；期望：清计数；断言：count==0。
- R-0869 输入：操作符层按 Esc 后检查 g；期望：清 g 记忆；断言：g_pending==false。
- R-0870 输入：操作符层按 Shift；期望：不进 SHIFT 层；断言：层仍为当前操作符层且影子记录 Shift。
- R-0871 输入：操作符层按 Ctrl；期望：按非目标处理；断言：回 NORMAL 后重识别 Ctrl。
- R-0872 输入：操作符层按 Alt；期望：回 NORMAL 重识别；断言：Alt 影子机制接手。
- R-0873 输入：操作符层按 GUI；期望：回 NORMAL 重识别；断言：GUI 影子机制接手。
- R-0874 输入：操作符层按 Fn；期望：Fn 优先；断言：不执行操作符目标。
- R-0875 输入：操作符层按 Caps；期望：进入 CAPS_HOLD；断言：Ctrl 生效且操作符不执行。
- R-0876 输入：操作符层短按右 Alt；期望：进鼠标；断言：mouse_return_layer 为当前模式层。
- R-0877 输入：NORMAL_SHIFT 按 >；期望：进入 INDENT；断言：层为 indent_layer 且方向加。
- R-0878 输入：NORMAL_SHIFT 按 <；期望：进入 INDENT；断言：层为 indent_layer 且方向减。
- R-0879 输入：进入 INDENT；期望：记住方向；断言：indent_dir 为 +1 或 -1。
- R-0880 输入：INDENT 按 >；期望：缩进；断言：执行 VIM_OP_GT。
- R-0881 输入：INDENT 按 <；期望：反缩进；断言：执行 VIM_OP_LT。
- R-0882 输入：INDENT 按 w；期望：缩进到词范围；断言：执行 VIM_OP_GT_W。
- R-0883 输入：INDENT 按 b；期望：缩进到上一词范围；断言：执行 VIM_OP_GT_B。
- R-0884 输入：INDENT 按 e；期望：缩进到词尾范围；断言：执行 VIM_OP_GT_E。
- R-0885 输入：INDENT 按 j；期望：缩进到下一行范围；断言：执行 VIM_OP_GT_J。
- R-0886 输入：INDENT 按 k；期望：缩进到上一行范围；断言：执行 VIM_OP_GT_K。
- R-0887 输入：执行缩进；期望：每行一个 Tab；断言：目标行数等于 Tab 按下次数。
- R-0888 输入：执行反缩进；期望：每行 Shift+Tab；断言：目标行数等于 Shift+Tab 次数。
- R-0889 输入：执行 >> 且单行；期望：当前行缩进；断言：一次 Tab tap。
- R-0890 输入：执行 3>>；期望：三行缩进；断言：三次 Tab tap。
- R-0891 输入：执行 << 且单行；期望：当前行反缩进；断言：一次 Shift+Tab tap。
- R-0892 输入：执行 3<<；期望：三行反缩进；断言：三次 Shift+Tab tap。
- R-0893 输入：INDENT 按非目标键；期望：吞掉或回退；断言：按层表定义不产生缩进。
- R-0894 输入：INDENT 按 Esc；期望：回 NORMAL 并透传；断言：恰好 2 帧 Esc。
- R-0895 输入：NORMAL_SHIFT 按 Z；期望：进入 Z_OP；断言：层为 z_layer。
- R-0896 输入：Z_OP 按 Z；期望：保存；断言：执行 VIM_OP_ZZ。
- R-0897 输入：执行 VIM_OP_ZZ；期望：Ctrl+S；断言：恰好 2 帧且键为 S、mods 含 LCTL。
- R-0898 输入：Z_OP 按非 Z 键；期望：回 NORMAL 并透传；断言：该键原样发宿主。
- R-0899 输入：Z_OP 按 Esc；期望：回 NORMAL 并透传；断言：恰好 2 帧 Esc。
- R-0900 输入：Z_OP 按数字；期望：回 NORMAL 重识别；断言：count 被更新。
- R-0901 输入：Z_OP 按 g；期望：回 NORMAL 后进 G 层；断言：层为 g_layer。
- R-0902 输入：Z_OP 等待 10s；期望：不超时；断言：仍停留在 Z_OP。
- R-0903 输入：进入 D_OP；期望：进入本身零帧；断言：帧数不增加。
- R-0904 输入：进入 C_OP；期望：进入本身零帧；断言：帧数不增加。
- R-0905 输入：进入 Y_OP；期望：进入本身零帧；断言：帧数不增加。
- R-0906 输入：检查操作符层 RGB；期望：蓝色；断言：状态色为 #0000FF。
- R-0907 输入：检查操作符层 pending；期望：不产生多键 pending；断言：pending==false。
- R-0908 输入：按数字后进操作符层；期望：不亮黄灯；断言：状态色仍为蓝。
- R-0909 输入：操作符层保留计数；期望：不跨此步清零；断言：进入 D_OP 后 count 不变。
- R-0910 输入：操作符执行完成；期望：清计数；断言：count==0。
- R-0911 输入：操作符被取消；期望：清计数；断言：count==0。
- R-0912 输入：D 与 Y 执行完成；期望：回 NORMAL；断言：层为 normal_layer。

## G9 计数与执行表

- R-0913 输入：按数字 1 产生 VIM_1；期望：count=1；断言：count==1。
- R-0914 输入：按数字 2 产生 VIM_2；期望：count=2；断言：count==2。
- R-0915 输入：按数字 3 产生 VIM_3；期望：count=3；断言：count==3。
- R-0916 输入：按数字 9 产生 VIM_9；期望：count=9；断言：count==9。
- R-0917 输入：只按数字 3；期望：只记录；断言：该事件零帧。
- R-0918 输入：依次按 3、4；期望：后按覆盖；断言：count==4。
- R-0919 输入：依次按 9、1；期望：后按覆盖；断言：count==1。
- R-0920 输入：依次按 3、4；期望：不累积；断言：count 不等于 34。
- R-0921 输入：按 2 再按 d 再按 3 再按 w；期望：不乘积；断言：不产生 6dw 的删除范围。
- R-0922 输入：检查计数类型；期望：单数字；断言：count 取值只在 0..9。
- R-0923 输入：按数字 0；期望：不是计数；断言：count 保持 0。
- R-0924 输入：按数字 0；期望：到行首；断言：产生 Home tap。
- R-0925 输入：按 3 后按 G；期望：丢计数；断言：count==0 且只到文档末一次。
- R-0926 输入：按 3 后按 g、g；期望：丢计数；断言：count==0 且只到文档首一次。
- R-0927 输入：按 3 后按 v；期望：丢计数；断言：count==0 且进 VISUAL。
- R-0928 输入：按 3 后按 V；期望：丢计数；断言：count==0 且进 VISUAL_LINE。
- R-0929 输入：按 3 后按 Z、Z；期望：丢计数；断言：count==0 且只保存一次。
- R-0930 输入：按 3 后按 Esc；期望：清计数；断言：count==0。
- R-0931 输入：按 3 后切 NORMAL；期望：清计数；断言：count==0。
- R-0932 输入：按 3 后切 VISUAL；期望：清计数；断言：count==0。
- R-0933 输入：按 3 后切 VISUAL_LINE；期望：清计数；断言：count==0。
- R-0934 输入：按 3 后切 MOUSE；期望：清计数；断言：count==0。
- R-0935 输入：按 3 后关闭 vim；期望：清计数；断言：count==0。
- R-0936 输入：按 3 后执行命令；期望：执行完清计数；断言：count==0。
- R-0937 输入：按 3 后进 D_OP；期望：保留；断言：count==3。
- R-0938 输入：按 3 后进 C_OP；期望：保留；断言：count==3。
- R-0939 输入：按 3 后进 Y_OP；期望：保留；断言：count==3。
- R-0940 输入：按 3 后进 INDENT；期望：保留；断言：count==3。
- R-0941 输入：按 3 后进 Z_OP；期望：保留；断言：count==3。
- R-0942 输入：按 3 后进 G 层；期望：保留；断言：count==3。
- R-0943 输入：执行 3dd；期望：删三行；断言：宿主少三行。
- R-0944 输入：执行 3yy；期望：复制三行；断言：寄存器含三行。
- R-0945 输入：执行 3cc；期望：改三行；断言：三行变空行并进 BASE。
- R-0946 输入：执行 3>>；期望：三行缩进；断言：Tab 出现三次。
- R-0947 输入：执行 3<<；期望：三行反缩进；断言：Shift+Tab 出现三次。
- R-0948 输入：执行 3C；期望：范围三行改到行尾；断言：只进一次 Insert。
- R-0949 输入：执行 3D；期望：范围三行删到行尾；断言：删除范围覆盖三行。
- R-0950 输入：执行 3Y；期望：复制三行；断言：行级复制覆盖三行。
- R-0951 输入：执行 3x；期望：删三个字符；断言：Delete 按下三次。
- R-0952 输入：执行 3u；期望：撤销三次；断言：Ctrl+Z 按下三次。
- R-0953 输入：执行 3j；期望：下移三行；断言：Down 按下三次。
- R-0954 输入：执行 3w；期望：移到第三词首；断言：Ctrl+Right 按下三次。
- R-0955 输入：执行 3b；期望：上移三词；断言：Ctrl+Left 按下三次。
- R-0956 输入：执行 3e；期望：到第三词尾；断言：Ctrl+Right 按下三次。
- R-0957 输入：执行 3i 后输入 abc；期望：文本重复三次；断言：宿主得到 abcabcabc。
- R-0958 输入：执行 3o 后输入 abc；期望：开三行并各插一遍；断言：每行都重发开行入口。
- R-0959 输入：执行 3a 后输入 abc；期望：重复文本不重发入口；断言：光标只右移一次。
- R-0960 输入：执行 3I 后输入 abc；期望：重复文本；断言：只到行首一次。
- R-0961 输入：执行 3A 后输入 abc；期望：重复文本；断言：只到行尾一次。
- R-0962 输入：执行 3s；期望：删三个字符并插一次；断言：文本只插一遍。
- R-0963 输入：执行 3S；期望：删三行并插一次；断言：留空行后只插一遍。
- R-0964 输入：执行 3c；期望：范围删除并插一次；断言：Insert 只进一次。
- R-0965 输入：执行 3p；期望：只粘贴一次；断言：粘贴命令只出现一次。
- R-0966 输入：执行 3J；期望：只合并一次；断言：End/Space/Delete/Left 只出现一组。
- R-0967 输入：执行 3G；期望：丢计数；断言：Ctrl+End 只出现一次。
- R-0968 输入：执行 3gg；期望：丢计数；断言：Ctrl+Home 只出现一次。
- R-0969 输入：执行 3ZZ；期望：丢计数；断言：Ctrl+S 只出现一次。
- R-0970 输入：执行 3v；期望：丢计数；断言：只预选一个字符。
- R-0971 输入：执行 3V；期望：丢计数；断言：只选中一行。
- R-0972 输入：执行 9j；期望：九行；断言：Down 按下九次、共 18 帧。
- R-0973 输入：执行 3j；期望：三行；断言：共 6 帧。
- R-0974 输入：无计数按 j；期望：原生移动；断言：固件只发一次层映射，不合成重复帧。
- R-0975 输入：执行 3w；期望：三次 Ctrl+Right；断言：三次按下、共 6 帧。
- R-0976 输入：执行 3b；期望：三次 Ctrl+Left；断言：三次按下。
- R-0977 输入：执行 3e；期望：三次 Ctrl+Right；断言：三次按下。
- R-0978 输入：执行 3x；期望：三次 Delete；断言：三次按下、共 6 帧。
- R-0979 输入：执行 3X；期望：三次 Backspace；断言：Backspace 三次按下。
- R-0980 输入：执行 3u；期望：三次 Ctrl+Z；断言：Ctrl+Z 三次按下。
- R-0981 输入：执行 3dd；期望：三行；断言：Shift+Down 出现两次。
- R-0982 输入：执行 3dd；期望：帧数可算；断言：frame_count()==14。
- R-0983 输入：执行 3dd；期望：一次删除；断言：Ctrl+X 一次。
- R-0984 输入：执行 3yy；期望：三行；断言：Shift+Down 出现两次且 Ctrl+C 一次。
- R-0985 输入：执行 3yy；期望：补 Esc；断言：Ctrl+C 后有 Esc tap。
- R-0986 输入：执行 3cc；期望：三行变空；断言：保留一个空行。
- R-0987 输入：执行 3cc；期望：进 Insert；断言：最终层为 BASE。
- R-0988 输入：执行 3>>；期望：三行缩进；断言：Tab 按下三次且每次成对。
- R-0989 输入：执行 3>>；期望：一次操作；断言：选择范围只做一次。
- R-0990 输入：执行 3<<；期望：三行反缩进；断言：Shift+Tab 三次。
- R-0991 输入：执行 3i；期望：开始录制；断言：recording 标志置位。
- R-0992 输入：执行 3i 后敲 abc 再 Esc；期望：补两遍；断言：重放次数为 2。
- R-0993 输入：执行 3i 后敲 abc；期望：先发第 1 遍再补；断言：帧序列前三个字符为 abc。
- R-0994 输入：执行 3i 后敲 64 个键；期望：刚好可重放；断言：重放执行。
- R-0995 输入：执行 3i 后敲 65 个键；期望：只插一遍；断言：不重放且无截断。
- R-0996 输入：执行 3i 后敲 65 个键再 Esc；期望：仍补 Left；断言：Esc 后出现一个 Left。
- R-0997 输入：执行 3i 后敲 10 个键再 Esc；期望：补 Left；断言：Esc 后出现一个 Left。
- R-0998 输入：执行 3o 重放；期望：每遍重发入口；断言：每遍都有 End、Shift+Enter。
- R-0999 输入：执行 3O 重放；期望：每遍重发入口；断言：每遍都有 Home、Shift+Enter、Up。
- R-1000 输入：执行 3i 重放；期望：不重发入口；断言：第二遍没有 Home。
- R-1001 输入：执行 3a 重放；期望：不重发入口；断言：第二遍没有 End。
- R-1002 输入：执行 3A 重放；期望：不重发入口；断言：第二遍没有 End。
- R-1003 输入：执行 3I 重放；期望：不重发入口；断言：第二遍没有 Home。
- R-1004 输入：执行 3s；期望：范围是三个字符；断言：Ctrl+X 前选区长度三。
- R-1005 输入：执行 3S；期望：范围是三行；断言：留一个空行。
- R-1006 输入：执行 3c；期望：范围三字符或三行按目标；断言：文本只插一次。
- R-1007 输入：执行 3C；期望：范围三行；断言：只进一次 Insert。
- R-1008 输入：执行 3D；期望：范围三行；断言：删除三行。
- R-1009 输入：执行 3Y；期望：范围三行；断言：复制三行。
- R-1010 输入：执行 3C 后检查层；期望：只进一次 Insert；断言：BASE 进入次数为 1。
- R-1011 输入：执行 3Y 后检查层；期望：回 NORMAL；断言：层为 normal_layer。
- R-1012 输入：执行 3yy 后检查计数；期望：清计数；断言：count==0。
- R-1013 输入：检查 VIM_I 执行表；期望：Home 后进 Insert；断言：序列为 Home tap。
- R-1014 输入：检查 VIM_A 执行表；期望：End 后进 Insert；断言：序列为 End tap。
- R-1015 输入：检查 VIM_O 执行表；期望：下方开行；断言：序列为 Home、Shift+Enter、Up。
- R-1016 输入：检查 VIM_P 执行表；期望：粘贴；断言：序列为 Ctrl+V。
- R-1017 输入：检查 VIM_U 执行表；期望：撤销 N 次；断言：Ctrl+Z 重复 N 次。
- R-1018 输入：检查 VIM_S 执行表；期望：改字符；断言：序列为 Shift+Right、Ctrl+X 后进 Insert。
- R-1019 输入：检查 VIM_X 执行表；期望：删 N 字符；断言：Delete 重复 N 次。
- R-1020 输入：检查 VIM_X_UPPER 执行表；期望：删前一字符 N 次；断言：Backspace 重复 N 次。
- R-1021 输入：检查 VIM_W 执行表；期望：下一词首 N 次；断言：Ctrl+Right 重复 N 次。
- R-1022 输入：检查 VIM_B 执行表；期望：上一词首 N 次；断言：Ctrl+Left 重复 N 次。
- R-1023 输入：检查 VIM_E 执行表；期望：词尾 N 次；断言：Ctrl+Right 重复 N 次。
- R-1024 输入：检查 VIM_0 执行表；期望：行首；断言：Home tap。
- R-1025 输入：检查 VIM_DOLLAR 执行表；期望：行尾；断言：End tap。
- R-1026 输入：检查 VIM_CARET 执行表；期望：首个非空白；断言：Home tap。
- R-1027 输入：检查 VIM_D_UPPER；期望：删到行尾；断言：Shift+End、Ctrl+X。
- R-1028 输入：检查 VIM_C_UPPER；期望：改到行尾；断言：Shift+End、Ctrl+X 后进 Insert。
- R-1029 输入：检查 VIM_Y_UPPER；期望：行级复制；断言：Home、Home、Shift+Down、Ctrl+C、Esc、Up。
- R-1030 输入：检查 VIM_S_UPPER；期望：改整行；断言：Home、Home、Shift+End、Shift+Right、Ctrl+X、Shift+Enter、Left。
- R-1031 输入：检查 VIM_J_UPPER；期望：合并行；断言：End、Space、Delete、Left。
- R-1032 输入：检查 VIM_P_UPPER；期望：粘贴前；断言：Ctrl+V。
- R-1033 输入：检查 VIM_I_UPPER；期望：行首插入；断言：Home 后进 Insert。
- R-1034 输入：检查 VIM_A_UPPER；期望：行尾插入；断言：End 后进 Insert。
- R-1035 输入：检查 VIM_O_UPPER；期望：上方开行；断言：Home、Shift+Enter、Up 后进 Insert。
- R-1036 输入：检查 VIM_W_UPPER；期望：与小写相同；断言：Ctrl+Right。
- R-1037 输入：检查 VIM_B_UPPER；期望：与小写相同；断言：Ctrl+Left。
- R-1038 输入：检查 VIM_E_UPPER；期望：与小写相同；断言：Ctrl+Right。
- R-1039 输入：检查 VIM_G_UPPER；期望：文档末；断言：Ctrl+End。
- R-1040 输入：检查 VIM_GG；期望：文档首；断言：Ctrl+Home。
- R-1041 输入：检查 VIM_GG_VIS；期望：扩选到文档首；断言：Ctrl+Shift+Home。
- R-1042 输入：检查 VIM_GG_VLINE；期望：扩选到文档首；断言：Ctrl+Shift+Home。
- R-1043 输入：检查 VIM_OP_DD；期望：删 N 行；断言：Home、Home、Shift+Down×(N−1)、Shift+End、Shift+Right、Ctrl+X。
- R-1044 输入：检查 VIM_OP_DW；期望：删 N 词；断言：Ctrl+Shift+Right×N、Ctrl+X。
- R-1045 输入：检查 VIM_OP_DB；期望：删 N 词；断言：Ctrl+Shift+Left×N、Ctrl+X。
- R-1046 输入：检查 VIM_OP_DE；期望：删 N 词；断言：Ctrl+Shift+Right×N、Ctrl+X。
- R-1047 输入：检查 VIM_OP_DJ；期望：删 N 行；断言：Home、Shift+Down×N、Ctrl+X。
- R-1048 输入：检查 VIM_OP_DK；期望：删 N 行；断言：Home、Shift+Up×N、Ctrl+X。
- R-1049 输入：检查 VIM_OP_DL；期望：删 N 字符；断言：Shift+Right×N、Ctrl+X。
- R-1050 输入：检查 VIM_OP_D0；期望：删到行首；断言：Shift+Home、Ctrl+X。
- R-1051 输入：检查 VIM_OP_DDOL；期望：删到行尾；断言：Shift+End、Ctrl+X。
- R-1052 输入：检查 VIM_OP_DG；期望：删到文档末；断言：Ctrl+Shift+End、Ctrl+X。
- R-1053 输入：检查 VIM_OP_DGG；期望：删到文档首；断言：Ctrl+Shift+Home、Ctrl+X。
- R-1054 输入：检查 C 系列；期望：D 序列末尾进 Insert；断言：每条 C 命令最终层为 BASE。
- R-1055 输入：检查 Y 系列；期望：Ctrl+C 替代 Ctrl+X；断言：每条 Y 命令末尾有 Esc。
- R-1056 输入：检查 VIM_V；期望：预选一字符；断言：Shift+Right 后切 VISUAL。
- R-1057 输入：检查 VIM_VLINE；期望：选中整行；断言：Home、Shift+End 后切 VISUAL_LINE。
- R-1058 输入：检查 VIM_VIS_D；期望：删选区；断言：Ctrl+X 后回 NORMAL。
- R-1059 输入：检查 VIM_VIS_X；期望：删选区；断言：Ctrl+X 后回 NORMAL。
- R-1060 输入：检查 VIM_VIS_Y；期望：复制选区；断言：Ctrl+C、Esc。
- R-1061 输入：检查 VIM_VIS_C；期望：剪选区；断言：Ctrl+X 后进 Insert。
- R-1062 输入：检查 VIM_VIS_S；期望：剪选区；断言：Ctrl+X 后进 Insert。

## G10 运行时影子（Alt/GUI/鼠标/dgg）

- R-1063 输入：按下物理左 Shift；期望：影子记录；断言：shadow_mods 的 LSFT 位为 1。
- R-1064 输入：按下物理右 Shift；期望：影子记录；断言：shadow_mods 的 RSFT 位为 1。
- R-1065 输入：按下物理左 Ctrl；期望：影子记录；断言：shadow_mods 的 LCTL 位为 1。
- R-1066 输入：按下物理右 Ctrl；期望：影子记录；断言：shadow_mods 的 RCTL 位为 1。
- R-1067 输入：按下物理左 Alt；期望：影子记录；断言：shadow_mods 的 LALT 位为 1。
- R-1068 输入：按下物理右 Alt；期望：影子记录；断言：shadow_mods 的 RALT 位为 1。
- R-1069 输入：按下物理左 GUI；期望：影子记录；断言：shadow_mods 的 LGUI 位为 1。
- R-1070 输入：松开任一物理修饰；期望：影子清位；断言：对应位为 0。
- R-1071 输入：按下 LM 层修饰；期望：影子记录；断言：对应位为 1。
- R-1072 输入：按下会被吞掉的修饰；期望：影子仍记录；断言：即使 get_mods 看不到，shadow_mods 也有位。
- R-1073 输入：比较影子与 get_mods；期望：两者独立；断言：被吞修饰时 get_mods 位为 0 而影子位为 1。
- R-1074 输入：在 process_record_user 入口检查更新时机；期望：按键进入回调即更新；断言：判断逻辑使用更新后的影子。
- R-1075 输入：按物理位置判断修饰；期望：不依赖解析后键码；断言：矩阵位置命中修饰表即置位。
- R-1076 输入：按住左 Alt 按 a；期望：发 BASE 值 a；断言：帧 mods 含 LALT 且键为 a。
- R-1077 输入：按住左 GUI 按 a；期望：发 BASE 值 a；断言：帧 mods 含 LGUI 且键为 a。
- R-1078 输入：按住左 Alt 按 h；期望：仍作方向；断言：帧为 LALT+Left。
- R-1079 输入：按住左 GUI 按 h；期望：仍作方向；断言：帧为 LGUI+Left。
- R-1080 输入：按住左 Alt 按 j；期望：方向；断言：帧为 LALT+Down。
- R-1081 输入：按住左 Alt 按 k；期望：方向；断言：帧为 LALT+Up。
- R-1082 输入：按住左 Alt 按 l；期望：方向；断言：帧为 LALT+Right。
- R-1083 输入：按住左 Alt 按数字 1；期望：透传数字；断言：count 不记录。
- R-1084 输入：按住左 Alt 按 v；期望：透传 v；断言：不进入 VISUAL。
- R-1085 输入：按住左 Alt 按 d；期望：透传 d；断言：不进入 D_OP。
- R-1086 输入：按住左 Alt 按 g；期望：透传 g；断言：不进入 G 层。
- R-1087 输入：按住左 Alt 按 F5；期望：透传 Alt+F5；断言：帧 mods 含 LALT。
- R-1088 输入：按住左 Alt 按音量键；期望：透传 Alt+媒体键；断言：媒体键与 LALT 同帧。
- R-1089 输入：按住左 Alt 与左 Shift 按 d；期望：Alt+D；断言：帧 mods 含 LALT 与 LSFT。
- R-1090 输入：按住左 Alt 与左 Ctrl 按 f；期望：影子优先；断言：不发 PageDown。
- R-1091 输入：单独按左 Alt；期望：发 LALT；断言：宿主收到 LALT 按下与抬起。
- R-1092 输入：单独按左 GUI；期望：发 LGUI；断言：宿主收到 LGUI 按下与抬起。
- R-1093 输入：鼠标模式按住 Shift 再按 J；期望：滚轮向下；断言：鼠标滚轮报告为 +1。
- R-1094 输入：鼠标模式按住 Shift 再按 K；期望：滚轮向上；断言：鼠标滚轮报告为 -1。
- R-1095 输入：鼠标模式无 Shift 按 J；期望：指针向下；断言：鼠标 Y 轴报告为正。
- R-1096 输入：鼠标模式无 Shift 按 K；期望：指针向上；断言：鼠标 Y 轴报告为负。
- R-1097 输入：鼠标模式按下 Shift；期望：不退出鼠标；断言：层仍为 MOUSE。
- R-1098 输入：鼠标模式松开 Shift；期望：影子清位；断言：shadow_mods 的 Shift 位为 0。
- R-1099 输入：鼠标模式 Shift 被吞；期望：影子仍有 Shift；断言：滚轮分支仍命中。
- R-1100 输入：鼠标模式按 J 检查分支；期望：查影子；断言：不新增 MOUSE_SHIFT 层。
- R-1101 输入：鼠标模式按 Ctrl；期望：退出鼠标；断言：层回原模式。
- R-1102 输入：鼠标模式按 Alt；期望：退出鼠标；断言：层回原模式。
- R-1103 输入：鼠标模式按 GUI；期望：退出鼠标；断言：层回原模式。
- R-1104 输入：退出鼠标时按着左键；期望：释放左键；断言：鼠标报告按钮位为 0。
- R-1105 输入：退出鼠标时指针在动；期望：停止并释放；断言：无残留移动报告。
- R-1106 输入：退出鼠标时滚轮在动；期望：停止；断言：无残留滚轮报告。
- R-1107 输入：退出鼠标后重识别退出键；期望：该键不被吞；断言：原模式按该键的语义执行一次。
- R-1108 输入：进入鼠标时记录来源；期望：退出可回；断言：mouse_return_layer 等于进入前模式层。
- R-1109 输入：从 NORMAL 进出鼠标；期望：回 NORMAL；断言：层为 normal_layer。
- R-1110 输入：从 VISUAL 进出鼠标；期望：回 VISUAL；断言：层为 visual_layer。
- R-1111 输入：从 VISUAL_LINE 进出鼠标；期望：回 VISUAL_LINE；断言：层为 visual_line_layer。
- R-1112 输入：从 Insert 进出鼠标；期望：回 Insert；断言：层为 base_layer。
- R-1113 输入：鼠标模式按右 Alt；期望：按短按/长按判定；断言：按下不触发“修饰键即退出”。
- R-1114 输入：D_OP 按 Shift+4；期望：d$；断言：影子有 Shift 时执行 VIM_OP_DDOL。
- R-1115 输入：D_OP 按无 Shift 的 4；期望：非法；断言：不执行 d$。
- R-1116 输入：D_OP 按 Shift+g；期望：dG；断言：执行 VIM_OP_DG。
- R-1117 输入：D_OP 按无 Shift 的 g；期望：dgg 记忆；断言：g_pending==true。
- R-1118 输入：C_OP 按 Shift+4；期望：c$；断言：执行 VIM_OP_CDOL。
- R-1119 输入：C_OP 按 Shift+g；期望：cG；断言：执行 VIM_OP_CG。
- R-1120 输入：Y_OP 按 Shift+4；期望：y$；断言：执行 VIM_OP_YDOL。
- R-1121 输入：Y_OP 按 Shift+g；期望：yG；断言：执行 VIM_OP_YG。
- R-1122 输入：D_OP 第一次按 g；期望：不发键；断言：零帧且 g_pending 置位。
- R-1123 输入：D_OP 第二次按 g；期望：dgg；断言：执行 VIM_OP_DGG。
- R-1124 输入：dgg 执行后；期望：清记忆；断言：g_pending==false。
- R-1125 输入：D_OP 按 g 后按非 g；期望：清记忆并重识别；断言：g_pending==false。
- R-1126 输入：D_OP 按 g 后按 Esc；期望：清记忆；断言：g_pending==false。
- R-1127 输入：切模式时检查 g；期望：清记忆；断言：g_pending==false。
- R-1128 输入：C_OP 按两次 g；期望：cgg；断言：执行 VIM_OP_CGG。
- R-1129 输入：Y_OP 按两次 g；期望：ygg；断言：执行 VIM_OP_YGG。
- R-1130 输入：Shift+Esc 在 Insert 下按左 Shift；期望：发 ~；断言：帧为 LSFT+Grave。
- R-1131 输入：Shift+Esc 在 Insert 下按右 Shift；期望：发 `；断言：帧为 Grave 且不带 Shift。
- R-1132 输入：Shift+Esc 先松 Shift 后松 Esc；期望：仍按快照判定；断言：仍输出 ~ 或 `。
- R-1133 输入：Shift+Esc 检查右 Shift 被吞；期望：影子仍记录；断言：shadow_mods 含 RSFT。
- R-1134 输入：Caps+C 检查判定；期望：查影子；断言：Caps 物理位在影子中置位。
- R-1135 输入：Caps+字母；期望：Ctrl+字母；断言：不依赖 get_mods。
- R-1136 输入：Alt 透传检查层表；期望：不新增层；断言：layer_count()==16。
- R-1137 输入：鼠标滚轮检查层表；期望：不新增层；断言：没有 mouse_shift 字段。
- R-1138 输入：d$/dG 检查层表；期望：不新增层；断言：没有 d_op_shift 字段。
- R-1139 输入：dgg 检查层表；期望：不新增层；断言：没有 dgg 字段。
- R-1140 输入：检查影子更新顺序；期望：先更新影子再判断；断言：同一事件内影子已包含本键修饰位。
- R-1141 输入：检查影子判断位置；期望：在 glue 查表前；断言：执行表选择使用影子结果。
- R-1142 输入：检查影子优先级；期望：高于层映射；断言：Alt+数字仍透传而不记计数。
- R-1143 输入：检查影子生命周期；期望：跨层切换保留；断言：切层后 shadow_mods 不变。
- R-1144 输入：检查影子生命周期；期望：跨模式切换保留；断言：进 VISUAL 后 shadow_mods 不变。
- R-1145 输入：检查影子生命周期；期望：vim 关闭仍记录；断言：关闭后按 Shift 仍置位。
- R-1146 输入：检查影子生命周期；期望：Fn 期间仍记录；断言：Fn 按住时按 Alt 仍置位。
- R-1147 输入：检查影子实现；期望：不产生 pending；断言：影子更新零帧且不改计数。

## G11 Esc 四情况与宽限期

- R-1148 输入：Insert 宽限窗口外按下并松开 Esc；期望：切 Normal；断言：宿主零帧且层为 NORMAL。
- R-1149 输入：Insert 宽限窗口外按住 Esc 1s 再松开；期望：切 Normal；断言：宿主零帧。
- R-1150 输入：Insert 宽限窗口内按住 Esc 100ms 松开；期望：发真 Esc 留在 Insert；断言：2 帧 Esc 且层为 BASE。
- R-1151 输入：Insert 宽限窗口内按住 Esc 250ms 松开；期望：切 Normal；断言：零帧且清宽限。
- R-1152 输入：Normal 空闲按下并松开 Esc；期望：发真 Esc 进 Insert；断言：2 帧 Esc 且层为 BASE。
- R-1153 输入：Normal 空闲按 Esc 后检查窗口；期望：开 3s；断言：grace_deadline==release+3000。
- R-1154 输入：Visual 按 Esc；期望：退选区回 Normal；断言：补发恰好一个 Esc tap。
- R-1155 输入：Visual-Line 按 Esc；期望：退选区回 Normal；断言：补发恰好一个 Esc tap。
- R-1156 输入：D_OP 按 Esc；期望：退出未完成命令；断言：回 NORMAL 且原样发一个 Esc tap。
- R-1157 输入：C_OP 按 Esc；期望：退出回原模式；断言：Esc 不吞、宿主收到一次 Esc。
- R-1158 输入：Y_OP 按 Esc；期望：退出回原模式；断言：Esc 不吞、宿主收到一次 Esc。
- R-1159 输入：INDENT 按 Esc；期望：退出回 NORMAL；断言：Esc 原样发出。
- R-1160 输入：Z_OP 按 Esc；期望：退出回 NORMAL；断言：Esc 原样发出。
- R-1161 输入：G 层按 Esc；期望：回原模式；断言：不消费该 Esc。
- R-1162 输入：按住 Fn 时按 Esc；期望：不进入本判定；断言：esc 判定状态不更新。
- R-1163 输入：按住 Fn 短按 Esc；期望：无功能；断言：宿主零帧。
- R-1164 输入：按住 Fn 长按 Esc 3s；期望：EEPROM reset；断言：reset 触发一次。
- R-1165 输入：Esc 按住期间按其它键；期望：不取消判定；断言：仍按 press 到 release 的时长判定。
- R-1166 输入：Esc press 后关闭 vim 再 release；期望：丢弃判定；断言：release 仍吞掉且零帧。
- R-1167 输入：Esc press 时按着左 Shift；期望：记快照；断言：shift_snapshot 含 LSFT。
- R-1168 输入：Esc press 时按着右 Shift；期望：记快照；断言：shift_snapshot 含 RSFT。
- R-1169 输入：先松 Shift 再松 Esc；期望：仍按快照输出；断言：左 Shift 情况仍得 ~。
- R-1170 输入：Insert 下左 Shift+Esc；期望：~；断言：宿主收到 LSFT+Grave。
- R-1171 输入：Insert 下右 Shift+Esc；期望：`；断言：宿主收到 Grave 且无 Shift。
- R-1172 输入：Insert 下右 Shift+Esc 检查修饰；期望：右 Shift 剥离；断言：帧 mods 不含 RSFT。
- R-1173 输入：Normal 下左 Shift+Esc；期望：走 Esc 判定；断言：不输出 ~。
- R-1174 输入：Visual 下左 Shift+Esc；期望：走 Esc 判定；断言：不输出 ~。
- R-1175 输入：Insert 宽限外左 Shift+Esc；期望：输出 ~ 而不是切模式；断言：不切 NORMAL。
- R-1176 输入：Insert 宽限内左 Shift+Esc；期望：输出 ~ 且不重置窗口；断言：grace_deadline 不变。
- R-1177 输入：Esc 按下；期望：成对吞；断言：按下事件零帧且入栈。
- R-1178 输入：Esc 抬起；期望：按判定结果处理；断言：要么零帧要么恰好 2 帧。
- R-1179 输入：检查 Esc 判定位置；期望：在 release 完成；断言：press 不决定发不发键。
- R-1180 输入：检查 Esc 判定依赖；期望：不依赖周期钩子；断言：无 matrix_scan 调用。
- R-1181 输入：检查宽限开启条件；期望：只由 Normal 空闲 Esc；断言：其它路径 grace_deadline 不变。
- R-1182 输入：从 i 进入 Insert；期望：无宽限；断言：is_in_grace()==false。
- R-1183 输入：从 a 进入 Insert；期望：无宽限；断言：is_in_grace()==false。
- R-1184 输入：从 o 进入 Insert；期望：无宽限；断言：is_in_grace()==false。
- R-1185 输入：从 Caps 开 vim 进入 Insert；期望：无宽限；断言：is_in_grace()==false。
- R-1186 输入：开机进入 Insert；期望：无宽限；断言：is_in_grace()==false。
- R-1187 输入：宽限内再按真 Esc；期望：重置计时；断言：新 deadline 从本次 release 起算。
- R-1188 输入：宽限过期后再按 Esc；期望：恢复切换语义；断言：回 NORMAL 零帧。
- R-1189 输入：宽限内检查 RGB；期望：橙色；断言：状态色为 #FF8000。
- R-1190 输入：宽限外检查 RGB；期望：绿色；断言：状态色为 #00FF00。
- R-1191 输入：宽限过期检查 RGB；期望：绿色；断言：橙覆盖为 0。
- R-1192 输入：宽限内按非 Esc 键；期望：橙灯不变；断言：状态色仍为橙。
- R-1193 输入：宽限内切 VISUAL；期望：橙灯灭；断言：状态色为紫。
- R-1194 输入：宽限内关 vim；期望：橙灯灭；断言：状态色为红。
- R-1195 输入：检查宽限计时位宽；期望：32 位；断言：使用 timer_read32 或 timer_elapsed32。
- R-1196 输入：连续输入 70s；期望：无假橙；断言：is_in_grace()==false。
- R-1197 输入：Insert 下 Esc press 时 vim 开启；期望：按 Insert 规则；断言：宽限外零帧切 NORMAL。
- R-1198 输入：Normal 下 Esc press 时 vim 开启；期望：发真 Esc；断言：2 帧且进 Insert。
- R-1199 输入：Visual 下 Esc press 时 vim 开启；期望：补一个 Esc；断言：2 帧且回 NORMAL。
- R-1200 输入：D_OP 下 Esc press 时 vim 开启；期望：透传；断言：2 帧且回 NORMAL。
- R-1201 输入：Esc press 后 Fn 按下；期望：不取消判定；断言：release 仍按原模式处理。
- R-1202 输入：Esc press 后 Caps 按下；期望：不取消判定；断言：release 仍按原模式处理。
- R-1203 输入：Esc press 后鼠标进入；期望：不取消判定；断言：release 仍按快照模式处理。
- R-1204 输入：Esc 长按 199ms 在宽限内；期望：真 Esc；断言：2 帧。
- R-1205 输入：Esc 长按 200ms 在宽限内；期望：回 Normal；断言：零帧。
- R-1206 输入：Esc 长按 201ms 在宽限内；期望：回 Normal；断言：零帧。
- R-1207 输入：Esc 短按在宽限外；期望：回 Normal；断言：零帧。
- R-1208 输入：Esc 短按在 Normal 空闲；期望：真 Esc；断言：2 帧。
- R-1209 输入：Esc 的 ~ 输出；期望：用 tap 成对发出；断言：Grave press 与 release 各一帧。
- R-1210 输入：Esc 的 ` 输出；期望：用 tap 成对发出；断言：不带 Shift 的 Grave 两帧。
- R-1211 输入：检查 Esc 孤儿 release；期望：不存在；断言：release 帧必须能对应 press 或属于透传键。
- R-1212 输入：检查 Esc 状态清理；期望：判定完成后清状态；断言：esc_pressed==false 且快照清零。

## G12 边界、变异、流程

- R-1213 输入：同时吞下 8 个键的按下；期望：全部可追踪；断言：栈深为 8。
- R-1214 输入：栈满后吞第 9 个键；期望：不挤掉有效项；断言：栈中前 8 项不变。
- R-1215 输入：栈满后第 9 个键抬起；期望：宁可放行；断言：宿主收到该 release。
- R-1216 输入：按后按先松顺序操作 4 个键；期望：逐一匹配；断言：每次抬起都命中正确栈项。
- R-1217 输入：交错按下与抬起 6 个键；期望：不乱序；断言：栈操作后进先出且不误配。
- R-1218 输入：按下 A 层键、切 B 层、再抬起；期望：物理位置匹配；断言：抬起被正确消费。
- R-1219 输入：检查源码；期望：不启用严格层释放；断言：STRICT_LAYER_RELEASE 未定义。
- R-1220 输入：检查源码；期望：不使用无缓存处理；断言：process_record_nocache 调用为 0。
- R-1221 输入：检查发键路径；期望：无阻塞等待；断言：wait_ms 调用为 0。
- R-1222 输入：检查发键路径；期望：无固定延时；断言：delay 调用为 0。
- R-1223 输入：检查发射结构；期望：无队列；断言：不存在 emit_queue 字段。
- R-1224 输入：检查录制上限；期望：64 键；断言：REC_MAX==64。
- R-1225 输入：检查动作上限；期望：256；断言：单条命令动作计数上限为 256。
- R-1226 输入：执行超长行选；期望：到上限停止扩展；断言：不产生非法键序。
- R-1227 输入：计算 9dd 键数；期望：可算；断言：动作数约 30。
- R-1228 输入：计算 6dd 键数；期望：按公式；断言：动作数为 N+4 个 tap。
- R-1229 输入：计算 3x 键数；期望：按 count 乘；断言：3×单次键数。
- R-1230 输入：检查键数断言；期望：每条命令都有；断言：执行表每条都有期望键数。
- R-1231 输入：少发一个键；期望：测试失败；断言：键数断言捕获少发。
- R-1232 输入：多发一个键；期望：测试失败；断言：键数断言捕获多发。
- R-1233 输入：编写新测试；期望：先红后绿；断言：实现前运行必须失败。
- R-1234 输入：制造真实红灯；期望：因功能缺失失败；断言：不是故意写错断言导致。
- R-1235 输入：运行帧断言；期望：帧感知；断言：比较完整帧序列而非只比较最终状态。
- R-1236 输入：运行变异门禁；期望：关键断言非空转；断言：删除被测分支后测试失败。
- R-1237 输入：运行 make test；期望：全绿；断言：退出码为 0。
- R-1238 输入：运行 make glue-test；期望：全绿；断言：退出码为 0。
- R-1239 输入：运行功能套件；期望：全绿；断言：无失败用例。
- R-1240 输入：运行矩阵测试；期望：无新增失败；断言：NEW-FAIL 数为 0。
- R-1241 输入：逐分支核对规格；期望：全分支覆盖；断言：每个模式与命令分支都有规则。
- R-1242 输入：三路并行写规则；期望：三份独立产出；断言：合并时不去重、取并集。
- R-1243 输入：合并发现同一行为不同期望；期望：依规格裁决；断言：冲突条目标注裁决依据章节。
- R-1244 输入：评审发现缺分支；期望：回到补写；断言：补写后重新评审直到通过。
- R-1245 输入：修改规格文档；期望：文档先行；断言：代码改动前文档已更新。
- R-1246 输入：修改规格文档；期望：人工确认后提交；断言：确认后立即 git commit 且工作区干净。
- R-1247 输入：编译配置；期望：层号两两不同；断言：_Static_assert 通过。
- R-1248 输入：编译配置；期望：16 层不超过上限；断言：层数断言通过。
- R-1249 输入：编译配置；期望：LM 层号 ≤15；断言：编译期检查通过。
- R-1250 输入：运行期检查层号；期望：非法配置被拒绝；断言：init 返回错误。
- R-1251 输入：检查键码产出；期望：封闭；断言：层只产出键码表登记值。
- R-1252 输入：检查键码表；期望：每条都有测试；断言：VIM_* 键码测试覆盖率为 100%。
- R-1253 输入：检查层表；期望：每层都有测试；断言：16 层覆盖率 100%。
- R-1254 输入：执行边界值 199ms；期望：短按；断言：分支为 short。
- R-1255 输入：执行边界值 200ms；期望：长按；断言：分支为 long。
- R-1256 输入：执行边界值 2999ms；期望：窗口内；断言：in_grace==true。
- R-1257 输入：执行边界值 3000ms；期望：窗口外；断言：in_grace==false。
- R-1258 输入：执行 32 位回绕；期望：判断正确；断言：elapsed 不因回绕变负。
- R-1259 输入：同时按左右 Shift；期望：不重复补修饰；断言：宿主只收到一个 Shift 按下。
- R-1260 输入：同时按左右 Alt；期望：影子两位都记录；断言：LALT 与 RALT 位可同时为 1。
- R-1261 输入：快速连按同一键 10 次；期望：无丢失；断言：10 组 press/release 完整。
- R-1262 输入：慢速按住同一键；期望：原生连发；断言：固件不额外合成帧。
- R-1263 输入：在命令中途切层；期望：状态不残留；断言：命令结束后层正确且 count==0。
- R-1264 输入：在命令中途关 vim；期望：强制回 BASE；断言：无非法帧且层为 BASE。
- R-1265 输入：在命令中途按 Fn；期望：Fn 优先；断言：命令暂停且不产生 VIM 帧。
- R-1266 输入：在命令中途进鼠标；期望：退出后回原模式；断言：mouse_return_layer 正确。
- R-1267 输入：固件冷启动；期望：vim 关闭；断言：vim_enabled==false。
- R-1268 输入：EEPROM reset 后启动；期望：vim 关闭；断言：vim_enabled==false。
- R-1269 输入：冷启动检查 RGB；期望：红；断言：状态色为 #FF0000。
- R-1270 输入：键盘无 RGB；期望：功能不受影响；断言：所有非 RGB 用例通过。
- R-1271 输入：键盘无电池；期望：电量键空跑；断言：按下后吞键且不崩溃。
- R-1272 输入：键盘无蓝牙；期望：蓝牙键空跑；断言：厂商动作不存在时吞键。
- R-1273 输入：Fn 层遇到无法实现的功能；期望：拦截后吞键；断言：不泄漏到宿主。
- R-1274 输入：Fn 层按下未定义键；期望：吞掉；断言：零帧。
- R-1275 输入：按键盘原厂 bootloader 组合；期望：不被拦截；断言：原厂组合原样生效。
- R-1276 输入：按保命组合 Ctrl+Alt+Del；期望：由布局定义触发；断言：组合不被 vim 吞掉。
- R-1277 输入：按 Fn+L 与 Fn+右上角；期望：休眠/唤醒；断言：动作被触发且无字符泄漏。

RULES: total=1277 groups=12



---

# 合计

三稿共 4044 条（A 1270 + B 1497 + C 1277，全部保留，未去重）。

---

# 补丁：冲突裁决与缺口补写

> 本补丁按 README（1830→1836 行版）裁决 A/B/C 三稿之间的冲突，并补写评审指出的缺口。
> 每条冲突给出唯一期望；此后以本条为准，三稿中与它相反的条目作废。

## 一、冲突裁决（16 条）

```
  C-01  宽限期内按 250ms Esc
        裁决：回 Normal、零帧（不发 Esc）
        依据：§1.1 判定表「Insert（宽限窗口内）≥200ms → Normal，宿主零帧」

  C-02  开机状态
        裁决：开机 vim 关闭、层为 BASE、灯为红
        依据：§1.2「默认：开机时 vim 关闭，键盘是普通键盘」

  C-03  vim 关闭时的 Caps
        裁决：发 CapsLock（普通键盘行为），不发左 Ctrl
        依据：§1.2「关闭 = 恢复普通键盘」

  C-04  行级 p 的前置序列
        裁决：End ↓↑ → → ↓↑ → Shift+Enter ↓↑ → Ctrl+V ↓↑（末尾无 Esc）
        依据：§3.3.2「行级 p：先 End、→，再在下一行新建」

  C-05  NORMAL_SHIFT 层的 Esc 位
        裁决：该格为 KC_TRNS，按 Esc 后走 §1.1 的 Normal 空闲判定（真 Esc + 进 Insert + 开窗）
        依据：§1.1 判定表 + §2.2「白名单外吞掉」不适用于 Esc 位

  C-06  VISUAL_G 层的 Esc
        裁决：先回 VISUAL，再按 VISUAL 的 Esc 规则 → 退选区回 NORMAL、恰好 1 个 Esc
        依据：§2.8b「Esc 先回层再按 Esc 规则」

  C-07  VISUAL 内的 Enter / Space / Backspace / Tab
        裁决：吞掉、零帧、层不变
        依据：§3.3.9「未列出的键在 Visual 内为非法键：保持并吞键」

  C-08  d3w（操作符后计数）
        裁决：不支持。D_OP 层里数字位吞掉；三稿中「d3w 生效」的条目作废
        依据：§3.2「操作符后不支持计数，要写 3dw」

  C-09  INDENT 层的非目标键
        裁决：回 NORMAL 并重新识别该键（可能触发缩进以外的命令）
        依据：§2.0.1「非目标键立即回原模式并重新识别」

  C-10  宽限期内切到 VISUAL 的灯色
        裁决：橙灯熄灭、转紫
        依据：§1.3「橙是 Insert 后 3 秒宽限期的覆盖色，只在 Insert 生效」
        不误伤：B 稿 R-1398（Insert 宽限内橙灯）保留，本裁决只针对「切到 VISUAL 之后」

  C-11  大写 W / B / E
        裁决：可用，发 Ctrl+→ / Ctrl+← / Ctrl+→
        依据：§2.2 已列 w/b/e → VIM_W/B/E_UPPER；§3.3.1 的旧状态注已删

  C-12  X 的键码
        裁决：VIM_X_UPPER（不是 KC_BSPC）
        依据：§2.2「X → VIM_X_UPPER，不能直接映射 KC_BSPC」

  C-13  VISUAL_SHIFT 的 d
        裁决：字符选 → Shift+End ↓↑ → Ctrl+X ↓↑（删到行尾，不含换行）；
              行选 → Home ↓↑ → Shift+End ↓↑ → Shift+→ ↓↑ → Ctrl+X ↓↑（删整行）
        依据：§2.6 / §2.7 的 d 行为按当前模式分支

  C-14  3D 的帧数
        裁决：一次 Ctrl+X，覆盖 3 行选区；不是三次 Ctrl+X
        依据：§4.5b「操作符先选范围，再执行一次 Ctrl+X」

  C-15  独立层
        裁决：不存在 NORMAL_G / VISUAL_G / VISUAL_LINE_G / VISUAL_LINE_SHIFT；
              一律复用 g_layer 与 visual_shift_layer
        依据：§2.0.0 的 16 层表

  C-16  鼠标模式里的 Esc
        裁决：退出鼠标模式、回到进入前模式，再按该模式的 Esc 规则处理
        依据：§三.4「退出并重新识别该键码」
```

## 二、缺口补写（按评审 G01–G20）

### G01 Fn+2 … Fn+8（7 条）

- X-0001 输入：按住 Fn 按 2；期望：发恰好 1 帧 F2；断言：帧内容为 F2、无数字帧。
- X-0002 输入：按住 Fn 按 3；期望：发 F3；断言：帧内容为 F3、无数字帧。
- X-0003 输入：按住 Fn 按 4；期望：发 F4；断言：帧内容为 F4、无数字帧。
- X-0004 输入：按住 Fn 按 5；期望：发 F5；断言：帧内容为 F5、无数字帧。
- X-0005 输入：按住 Fn 按 6；期望：发 F6；断言：帧内容为 F6、无数字帧。
- X-0006 输入：按住 Fn 按 7；期望：发 F7；断言：帧内容为 F7、无数字帧。
- X-0007 输入：按住 Fn 按 8；期望：发 F8；断言：帧内容为 F8、无数字帧。

### G02 Insert 下右 Shift + 2..8（7 条）

- X-0008 输入：Insert 下按住右 Shift 按 2；期望：发 F2、不发 Shift+2；断言：帧为 F2、无 Shift 修饰。
- X-0009 输入：同上按 3；期望：发 F3；断言：帧为 F3、无 Shift。
- X-0010 输入：同上按 4；期望：发 F4；断言：帧为 F4、无 Shift。
- X-0011 输入：同上按 5；期望：发 F5；断言：帧为 F5、无 Shift。
- X-0012 输入：同上按 6；期望：发 F6；断言：帧为 F6、无 Shift。
- X-0013 输入：同上按 7；期望：发 F7；断言：帧为 F7、无 Shift。
- X-0014 输入：同上按 8；期望：发 F8；断言：帧为 F8、无 Shift。

### G03 VISUAL 的计数词移动（2 条）

- X-0015 输入：VISUAL 下按 3 再按 b；期望：Ctrl+Shift+← 出现 3 次；断言：帧计数为 3。
- X-0016 输入：VISUAL 下按 3 再按 e；期望：Ctrl+Shift+→ 出现 3 次；断言：帧计数为 3。

### G04 VISUAL_LINE 的计数词移动（3 条）

- X-0017 输入：VISUAL_LINE 下按 3 再按 w；期望：Shift+↓ 出现 3 次；断言：帧计数为 3、行范围扩 3 行。
- X-0018 输入：VISUAL_LINE 下按 3 再按 b；期望：Shift+↑ 出现 3 次；断言：帧计数为 3。
- X-0019 输入：VISUAL_LINE 下按 3 再按 e；期望：Shift+↓ 出现 3 次；断言：帧计数为 3。

### G05 VIM_VIS_* 12 个键码（12 条）

- X-0020 输入：glue 收到 VIM_VIS_H（count=1）；期望：发 Shift+← 一次；断言：帧为 Shift+←。
- X-0021 输入：VIM_VIS_J；期望：Shift+↓；断言：帧为 Shift+↓。
- X-0022 输入：VIM_VIS_K；期望：Shift+↑；断言：帧为 Shift+↑。
- X-0023 输入：VIM_VIS_L；期望：Shift+→；断言：帧为 Shift+→。
- X-0024 输入：VIM_VIS_W；期望：Ctrl+Shift+→；断言：帧为 Ctrl+Shift+→。
- X-0025 输入：VIM_VIS_B；期望：Ctrl+Shift+←；断言：帧为 Ctrl+Shift+←。
- X-0026 输入：VIM_VIS_E；期望：Ctrl+Shift+→；断言：帧为 Ctrl+Shift+→。
- X-0027 输入：VIM_VIS_0；期望：Shift+Home；断言：帧为 Shift+Home。
- X-0028 输入：**字符选下** glue 收到 VIM_VIS_CARET；期望：Shift+Home（首非空白近似）；断言：帧为 Shift+Home（行选下应零帧）。
- X-0029 输入：**字符选下** glue 收到 VIM_VIS_DOL；期望：Shift+End；断言：帧为 Shift+End、不含 Shift+→（行选下应零帧）。
- X-0030 输入：VIM_VIS_G；期望：Ctrl+Shift+End；断言：帧为 Ctrl+Shift+End。
- X-0031 输入：VIM_VIS_GG；期望：Ctrl+Shift+Home；断言：帧为 Ctrl+Shift+Home。

### G06 外部剪贴板默认字符级（1 条）

- X-0032 输入：未执行过任何 yank，直接按 p；期望：先发 →、再 Ctrl+V；断言：首帧为 Right、last_yank_kind 为字符级。

### G07 x/X 不写寄存器（2 条）

- X-0033 输入：Normal 按 x；期望：只发 Delete，不发 Ctrl+C；断言：帧无 Ctrl+C、last_yank_kind 不变。
- X-0034 输入：Normal 按 x 后按 p；期望：粘贴的是外部内容（先 → 再 Ctrl+V）；断言：首帧 Right。

### G08 流程第 3 / 4 步（3 条）

- X-0035 输入：实现前运行全部测试；期望：失败（pass=0、skip=0）；断言：通过数为 0。
- X-0036 输入：三份实现产出后审核；期望：选中一份、其余**保留作参考**；断言：有唯一选优结论、三份文件都在。
- X-0037 输入：选优实现未通过自测；期望：回到第 4 步重写；断言：不得进入第 5 步。

### G09 非法键矩阵（3 条）

- X-0038 输入：VISUAL 下按 Tab；期望：零帧、层不变；断言：帧数为 0、mode 仍 VISUAL。
- X-0039 输入：VISUAL_LINE 下按 Enter；期望：零帧、层不变；断言：帧数为 0。
- X-0040 输入：VISUAL_LINE 下按 Space；期望：零帧、层不变；断言：帧数为 0。

### G10 右 Shift + 字母（2 条）

- X-0041 输入：Insert 下按住右 Shift 按 a；期望：补左 Shift、发大写 A；断言：帧含 Shift+A。
- X-0042 输入：Normal 下按住右 Shift 按 a；期望：不补左 Shift，a 按 vim 语义进 Insert；断言：无 Shift 帧。

### G11 Fn + Alt / GUI（2 条）

- X-0043 输入：按住 Fn 再按左 Alt；期望：零帧、不进 vim 层、影子记下 Alt；断言：帧数为 0、影子 Alt 置位。
- X-0044 输入：按住 Fn 再按左 GUI；期望：零帧、影子记下 GUI；断言：帧数为 0、影子 GUI 置位。

### G12 物理方向键 + count（1 条）

- X-0045 输入：Normal 按 3 再按物理 →；期望：发 3 次 Right；断言：Right 帧计数为 3。

### G13 前缀层非目标格（1 条）

- X-0046 输入：检查 g_layer 的非 g 格；期望：非修饰键格为 VIM_PASSTHRU，修饰键格（Shift/Ctrl/Alt/GUI）为 KC_NO；断言：两类各按约定。

### G14 VISUAL_SHIFT 的 Esc（1 条）

- X-0047 输入：VISUAL 下按住 Shift 按 Esc；期望：退选区回 NORMAL、恰好 1 个 Esc；断言：Esc 帧计数为 1、mode 为 NORMAL。

### G15 Y_OP 的 g 后非 g（1 条）

- X-0048 输入：Y_OP 下按 g 再按 j；期望：回 NORMAL 执行 j（下移），无 Ctrl+C；断言：Ctrl+C 帧计数为 0、层为 NORMAL。

### G16 Fn 处理顺序优先级（3 条）

- X-0049 输入：Fn+Esc 按住 3s 同时 bootloader 组合也成立；期望：只执行 bootloader；断言：无 EEPROM reset 副作用。
- X-0050 输入：按住 Fn 时按 Shift+Esc；期望：Fn 优先，不进 vim 的 Shift+Esc（不发 ~/`）；断言：无 ~ 或 ` 帧。
- X-0051 输入：Fn+T 与某个 vim 键同时按；期望：只执行 Fn+T（有线模式）；断言：无 vim 帧。

### G17 3i 的 64 键口径（2 条）

- X-0052 输入：3i 后输入 64 个字符键再 Esc；期望：重放 3 遍；断言：字符帧总数为 64×3。
- X-0053 输入：3i 后输入 65 个字符键再 Esc；期望：只插 1 遍、仍补 1 个 Left；断言：字符帧总数为 65、末尾 Left 存在。
  （口径：64 指**字符键**，不含入口 i 与数字 3，依据 §3.3.6）

### G18 空文档（3 条）

- X-0054 输入：空文档（0 行）按 dd；期望：发固定序列 Home ↓↑、Home ↓↑、Shift+End ↓↑、Shift+→ ↓↑、Ctrl+X ↓↑（键盘读不到屏幕，无法知道文档为空）；断言：帧序固定、不报错。
- X-0055 输入：空文档按 gg / G；期望：Ctrl+Home / Ctrl+End 各一次、不报错；断言：帧正常。
- X-0056 输入：空文档按 V d；期望：进入行选发 Home、Shift+End，d 再补 Shift+→ 后发 Ctrl+X；断言：帧序为 Home,Shift+End,Shift+→,Ctrl+X，层回 NORMAL。

### G19 gJ 与 } （2 条）

- X-0057 输入：Normal 按 g 再按 Shift+j；期望：**行为不作保证**（Shift+j 会先激活 SHIFT 层，可能执行 J 的合并行）；断言：只验证层序列，不断言是否合并——依据 §3.4.4。
- X-0058 输入：Normal 按 Shift+]（}）；期望：吞键、零帧；断言：帧数为 0。

### G20 录制与重放顺序（1 条）

- X-0059 输入：3i 输入 abc 后 Esc；期望：先 a b c，再补 2 遍 abc，最后 1 个 Left；断言：帧序列为 abcabcabc、末尾 Left。

PATCH16: conflicts=16 gaps=20 rules=59

## 三、作废清单（与裁决相反的旧条目）

> 以下条目与「二、冲突裁决」相反，**作废**，实现时不得按它们断言。

```
  C-08 d3w 不支持（D_OP 里数字吞掉）——以下条目作废：
    A 稿：R-0205 R-0327 R-0450 R-0789 R-0827 R-0861 R-0896 R-0965 R-1213
    B 稿：R-0918 R-0919
    C 稿：R-0291 R-0292 R-0794 R-0795 R-0824 R-0900

  C-07 VISUAL 内 Enter/Space/Backspace 吞掉——以下条目作废：
    B 稿：R-0884 R-0888 R-0889（若与 C-07 相反）

  注意（不误伤）：以下条目**保留**
    C 稿 R-0549（Shift+Esc 走判定）、R-0550 R-0551（Shift+F5/媒体键透传）
    B 稿 R-1398（Insert 宽限内橙灯，正确）

  C-04 行级 p 前置为 End+→（不是 Shift+Enter）——以下条目作废：
    A 稿：R-0096 R-0756

  C-05 NORMAL_SHIFT 的 Esc 走判定——以下条目作废：
    A 稿：R-0467 R-1170 R-0553

  C-06 VISUAL_G 的 Esc 应退到 NORMAL——B 稿 R-0800 只断言中间态，以 A 稿 R-1179 为准

  C-09 INDENT 非目标键应重识别——C 稿 R-0893 的「吞掉或回退」作废

  C-10 宽限内切 VISUAL 转紫——只针对「切到 VISUAL 之后」；B 稿 R-1398（Insert 宽限内橙灯）**保留**

  C-12 X 用 VIM_X_UPPER——A 稿 R-0473/R-0474 需加键码断言，不得只断言 Backspace

  C-13 VISUAL_SHIFT 的 d 删到行尾——A 稿 R-0531 的「或」作废

  C-14 3D 一次 Ctrl+X——C 稿 R-0558 的「三次或等价」作废

  C-15 无独立 G/VLINE_SHIFT 层——README 标题已改，按 16 层表

  C-16 鼠标 Esc 退出后重识别——B 稿 R-1405「不发 Esc」作废

  其它
    B 稿 R-1005（INDENT 不切换方向）作废，以 A R-0897 / C R-0881 为准
    B 稿 R-0916（g 后按 d）作废，g 层非 g 键回 NORMAL 重识别
    C 稿 R-0315（VISUAL_LINE 按 V 零帧）作废，以 R-0317 为准
    C 稿 R-0447（G 层 Esc 回 NORMAL）作废，应先回模式层再按 Esc 规则
    C 稿 R-0898（Z_OP 非 Z 键透传）作废，应回 NORMAL 重识别
    B 稿 R-1107–R-1110（3d$/3d0/3dG/3dgg 按 count 展开）作废，
      G/gg 丢计数（§3.3.7），3d$ 只取一次
    补丁 X-0036「其余作废」改为「其余作参考，不作废」
    补丁 X-0046 只要求「g 层非 g 格为 VIM_PASSTHRU」，不约束 Shift 行为
```

## 四、再补五条缺口

- X-0060 输入：三份测试代码完成后合并；期望：三份都保留、能编译、能运行；断言：合并后 `make test` 可执行。
- X-0061 输入：三份实现中选优后自测；期望：选优实现必须自测通过；断言：自测报告存在且全绿。
- X-0062 输入：Fn 层的 RGB 键（RGB_MOD 等）；期望：由键盘 keymap 定义、本规范不覆盖；断言：Fn 层 RGB 位不产生 vim 帧、不进入 vim 层。
- X-0063 输入：Fn 层按鼠标相关键；期望：Fn 层没有鼠标键，零帧；断言：帧数为 0。
- X-0064 输入：检查 INDENT 层与 Z_OP 层的非目标格；期望：非数字、非修饰键格为 VIM_PASSTHRU，数字位吞掉，修饰键格 KC_NO；断言：三类各按约定。

PATCH16B: voids=11 groups rules=5

## 五、剩余冲突裁决（14 条）与作废补充

```
  D-01  NORMAL_SHIFT 的 Enter / Tab / Backspace / Space / 方向键
        裁决：全部吞掉、零帧（§2.2 白名单外一律吞）
        作废：C 稿 R-0544~R-0548（透传）
        不误伤：C 稿 R-0549（Shift+Esc 走判定）、R-0550/R-0551（Shift+F5/媒体键透传）保留

  D-02  3p（数字后粘贴）
        裁决：只粘一次（VIM_P 无 ×N，§4.5b）
        作废：B 稿 R-0473、R-1087

  D-03  计数后按 0
        裁决：0 是命令，执行后 count 清零（§2.0.1「命令执行完清零」）
        作废：A 稿 R-0363、R-0916

  D-04  INDENT 内按 <
        裁决：反缩进（§2.10e「< → VIM_OP_LT」）
        作废：B 稿 R-1005

  D-05  D_OP 的 g 后按 d
        裁决：回 NORMAL 重识别，再进 D_OP（§2.0.1）
        作废：B 稿 R-0916

  D-06  VISUAL_LINE 按 V
        裁决：切回 VISUAL（§2.7 v 是双向切换）
        作废：C 稿 R-0315

  D-07  NORMAL 的 G 层按 Esc
        裁决：先回 NORMAL，再按 §1.1 的 Normal 空闲判定（真 Esc + 进 Insert + 开窗）
        作废：C 稿 R-0447

  D-08  Z_OP 非 Z 键
        裁决：回 NORMAL 重识别；q 在 NORMAL 是吞掉
        作废：C 稿 R-0898

  D-09  3d$ / 3d0 / 3dG / 3dgg
        裁决：$ 0 G gg 不按 count 展开，各取一次（G/gg 丢计数，§3.3.7）
        作废：B 稿 R-1107、R-1108、R-1109、R-1110

  D-10  行级 p 的序列
        裁决：End ↓↑ → → ↓↑ → Shift+Enter ↓↑ → Ctrl+V ↓↑（末尾无 Esc）
        作废：C-04 裁决里的 Esc（§3.3.2 行级 p 不含 Esc）

  D-11  g_layer 的 Shift 格
        裁决：修饰键格（Shift/Ctrl/Alt/GUI）写 KC_NO，只吞不重识别；
              其余非 g 格写 VIM_PASSTHRU
        说明：X-0046 限定为「非修饰键格」

  D-12  右 Shift + 字母的模式限定
        裁决：只在 Insert 与 vim 关闭时补左 Shift；
              Normal / Visual / VISUAL_LINE 下右 Shift 只作临时修饰，字母走 vim 语义
        作废：B 稿 R-0652、C 稿 R-0562 中未限定模式的部分

  D-13  Fn 层 RGB 键与鼠标键
        裁决：RGB 键由键盘 keymap 定义（本规范不覆盖）；Fn 层不产生鼠标动作
        说明：X-0062 / X-0063 已补，不要求逐键枚举

  D-14  流程第 2 / 4 步
        裁决：测试代码三路产出→合并→可编译可运行；自测通过→进入第 5 步
        说明：X-0060 / X-0061 已补
```

**D-15 收尾约定**：本补丁（五节）与前面二、三、四节共同构成 TESTING-v3 的最终裁决层。
实现时**只按裁决层**，A/B/C 三稿中与裁决相反的条目一律作废（清单见第三节与本节的「作废」行）。

PATCH16C: conflicts=14 voids=12

## 六、补最后六条缺口与一条裁决

```
  E-01  行级 p 的完整序列
        裁决：End ↓↑ → → ↓↑ → Shift+Enter ↓↑ → Ctrl+V ↓↑（无末尾 Esc）
        依据：§3.3.2「先 End、→」+ §3.3.4「Shift+Enter 新建行」
        补丁：C-04 里多写的 Esc 已删（见 D-10）

  E-02  操作符层 1-9 吞掉
        裁决：d/c/y/>/< 之后按 **无 Shift** 的 1-9 → 零帧、count 不变、层不变
              （带 Shift 的 4/6/g 走各自分支，见 X-0106~X-0110）
        依据：§3.2「操作符后不支持计数」
        正例：d3w 退化为 dw（按 d 后按 3 被吞，再按 w 执行 dw）

  E-03  3D 只发一次 Ctrl+X
        裁决：一次 Ctrl+X，覆盖 3 行选区
        依据：§4.5b「先选范围再执行一次 Ctrl+X」

  E-04  鼠标 Esc 的重识别
        裁决：退出鼠标模式回原模式，再按该模式的 Esc 规则
              NORMAL → 真 Esc + 进 Insert + 开窗；VISUAL → 退选区 + 恰好 1 Esc

  E-05  gJ 的误触
        裁决：行为不作保证；只断言层序列（g → G 层，Shift+j → J 的合并行可能触发）
        依据：§3.4.4 注

  E-06  流程第 4 步「其余作参考」
        裁决：三份实现选优后，未选中的两份**保留作参考**，不作废
        依据：§5.4
```

**补充规则**：

- X-0065 输入：Normal 按 y 再按 y 后按 p；期望：帧序为 End,→,Shift+Enter,Ctrl+V；断言：末尾无 Esc。
- X-0066 输入：D_OP 下按 1-9；期望：零帧、count 不变、层仍 D_OP；断言：帧数为 0、count 不变。
- X-0067 输入：Normal 按 3 再按 D；期望：Ctrl+X 恰好出现 1 次；断言：Ctrl+X 帧计数为 1。
- X-0068 输入：鼠标模式按 Esc；期望：回原模式后按该模式规则（NORMAL 发真 Esc + 进 Insert）；断言：Esc 帧 1 个、层为 BASE。
- X-0069 输入：Normal 按 g 再按 Shift+j；期望：层序列为 NORMAL→G→（可能 SHIFT）；断言：只验证层序列，不断言是否合并。
- X-0070 输入：三份实现选优后；期望：未选中两份保留作参考；断言：三份文件都还在。

**X-0041 / X-0042 修正**：

```
  X-0041（改）输入：Insert 下按住右 Shift 按 a
             期望：补左 Shift、发大写 A
             断言：帧含 Shift + A
  X-0042（改）输入：Normal 下按住右 Shift 按 a
             期望：不补左 Shift，a 按 vim 语义进 Insert
             断言：无 Shift 帧
```

PATCH16D: gaps=6 rules=6 fix=2

## 七、收口：补充作废、修正三条补丁、补三条缺口

### 7.1 补充作废（K1/K2/K3/K11）

```
  与 C-01 相反（宽限内 250ms 仍发真 Esc）——作废：
    A 稿 R-0133

  与 C-02 相反（开机即 Insert / 绿灯 / 第一次 Esc 切 NORMAL）——作废：
    A 稿 R-0127 R-1146
    B 稿 R-0189 R-0190 R-1385
    C 稿 R-0140 C:R-1186

  与 C-03 相反（vim 关闭时 Caps 仍发左 Ctrl）——作废：
    A 稿 R-0255 R-0629

  与 D-03 相反（VISUAL 按 0 后 count 仍为 3）——作废：
    A 稿 R-0683
```

### 7.2 修正三条补丁

```
  C-08 修正（与 d$/dG 影子判断不冲突）
    D_OP 层的 4 位：**按影子判断**
      无 Shift → 吞掉（不支持 d3w / d3$ 这类数字计数）
      有 Shift → VIM_OP_DDOL（d$）
    D_OP 层的 g 位：
      无 Shift → VIM_OP_DG_OR_GG（第一次 g；再按 g = dgg）
      有 Shift → VIM_OP_DG（dG）
    其余数字位（1/2/3/5/6/7/8/9）：吞掉；0 是 Home 命令，正常执行

  X-0054 修正（空文档 dd 与 V d 的区别）
    空文档按 dd → Home,Home,Shift+End,Shift+→,Ctrl+X
    空文档按 V d → Home,Shift+End,Shift+→,Ctrl+X（V 已发 Home）
    （不是零帧：§4.5b 的序列是固定的，键盘读不到屏幕，无法知道文档是空的）

  X-0046 修正（不约束修饰键格）
    g_layer 的非 g 格：**非修饰键格**写 VIM_PASSTHRU；修饰键格（Shift/Ctrl/Alt/GUI）写 KC_NO

  K16 裁决（$/0 是否按 count 展开）
    $ 和 0 **不按 count 展开**（与 G/gg 一致，各取一次）
    依据：§4.5b 的 VIM_OP_DDOL / VIM_OP_D0 均无 ×N；若要展开需先在规格里补
```

### 7.3 补三条缺口

- X-0071 输入：VISUAL_LINE 下按住 Shift 按 6；期望：行选不变（不产生字符扩选帧）；断言：帧数为 0、行范围不变。
- X-0072 输入：VISUAL_LINE 下按住 Shift 按 Esc；期望：回 VISUAL_LINE 再按行选 Esc 规则 → NORMAL、恰好 1 个 Esc；断言：Esc 帧计数为 1、层为 NORMAL。
- X-0073 输入：先 yy（行级）再 s 再 p；期望：s 置字符级，p 按字符级（先 → 再 Ctrl+V）；断言：首帧为 Right、last_yank_kind 为字符级。

PATCH16E: voids=10 fix=4 rules=3

## 八、最终收口（D-07 / D-12 / 缺口 7 条 / 冲突 6 条）

### 8.1 两条裁决修正

```
  D-07（改）G 层按 Esc
        裁决：先回原模式层（NORMAL / VISUAL / VISUAL_LINE），
              再按该模式的 Esc 规则处理——**不在 G 层内直接发键**
              依据：§1.1「操作符/前缀层内 Esc → 回原模式」+ §2.8「不消费」
              G 层本身不发 Esc；发不发由回层后的规则决定

  D-12（改）vim 关闭时的右 Shift
        裁决：vim 关闭时右 Shift 就是普通修饰键（宿主收到 RSFT），
              **不补左 Shift**——「补左 Shift」只发生在 vim 开启的 Insert 下
              依据：§2.9「关闭期间右 Shift 与普通修饰键无异」
              作废：A 稿 R-0256、C 稿 R-0639 中「关闭时补左 Shift」的部分
```

### 8.2 补七条缺口

- X-0074 输入：Normal 按 3 再按 C；期望：先 Home、Shift+Down×2、Shift+End、Ctrl+X 一次，再进 Insert；断言：Shift+Down 出现 2 次、Ctrl+X 1 次。
- X-0075 输入：Normal 按 3 再按 Y；期望：Home,Home,Shift+Down×3,Ctrl+C,Esc,Up；断言：Ctrl+C 1 次、Shift+Down 3 次。
- X-0076 输入：Normal 按 3 再按 $；期望：只发一次 End（不展开）；断言：End 帧计数为 1。
- X-0077 输入：Normal 按 3 再按 0；期望：只发一次 Home（不展开）；断言：Home 帧计数为 1。
- X-0078 输入：VISUAL 按 0 后；期望：count 清零；断言：随后按 j 只移动 1 行。
- X-0079 输入：检查 g_layer 的修饰键格；期望：Shift/Ctrl/Alt/GUI 四位为 KC_NO；断言：这四格不是 VIM_PASSTHRU。
- X-0080 输入：Normal 按 d 再按 3 再按 w；期望：3 被吞、w 执行 dw（删一个词）；断言：Ctrl+Shift+→ 出现 1 次、Ctrl+X 1 次。
- X-0081 输入：Insert 下进鼠标模式后按 Esc；期望：回 Insert 后按 Insert 的 Esc 规则（吞键进 Normal、无 Esc 帧）；断言：Esc 帧数为 0。
- X-0082 输入：Normal 下按住右 Shift 按 Esc；期望：走 §1.1 的 Normal 空闲判定（真 Esc + 进 Insert + 开窗）；断言：Esc 帧 1 个、层为 BASE。
- X-0083 输入：VISUAL 下按 Shift+y；期望：Ctrl+C ↓↑, Esc ↓↑，回 NORMAL；断言：Ctrl+C 1 次、Esc 1 次。
- X-0084 输入：VISUAL_LINE 下按 Shift+d；期望：Home,Shift+End,Shift+→,Ctrl+X；断言：首帧 Home、Ctrl+X 1 次。
- X-0085 输入：INDENT 层按 3；期望：吞掉、层不变；断言：帧数为 0、层仍 INDENT。
- X-0086 输入：Z_OP 层按 3；期望：吞掉、层不变；断言：帧数为 0、层仍 Z_OP。

### 8.3 三条作废/保留澄清

```
  INDENT / Z_OP 的数字位：按 E-02 吞掉、层不变
    → X-0064 的「非目标格 VIM_PASSTHRU」**不适用于数字位**（数字有其专用处理）
  作废：A 稿 R-0898（「3 再 w = 缩进三行」）
  VISUAL_SHIFT 的 y：统一为 Ctrl+C + Esc（与 §4.5b 的 VIM_Y_UPPER 不同，属可视专用）
    → C 稿 R-0741（VIM_Y_UPPER）在可视场景作废（B 稿 R-0741 是 Caps 规则，不动）
  3D/3C/3Y 的 count 展开：见 8.2 的 X-0074/X-0075，已与 §4.5b 的补充一致
```

PATCH16F: fix=2 gaps=13 voids=2

### 8.4 补充作废（执行表 04:49 改动对应的旧断言）

```
  与「VIM_I 原地、VIM_A 右移、VIM_O End+Shift+Enter」相反——作废：
    A 稿 R-0339 R-0340 R-0341 R-0969 R-0970 R-0971
    B 稿 R-0400 R-0401 R-0402
    C 稿 R-0058

  与「VISUAL_SHIFT 的 4/6 用 VIM_VIS_DOL / VIM_VIS_CARET」相反——作废：
    A 稿 R-0286 R-0287
```

## 九、原文同步（10 缺口 + 10 冲突一次修完）

### 9.1 修原文

```
  X-0054（改）空文档 dd 的固定序列
    正确序列：Home ↓↑, Home ↓↑, Shift+End ↓↑, Shift+→ ↓↑, Ctrl+X ↓↑
    （两个 Home：第一个归零列，第二个归行首）

  X-0075（改）3Y 的固定序列
    正确序列：Home ↓↑, Home ↓↑, Shift+Down ↓↑×N, Ctrl+C ↓↑, Esc ↓↑, Up ↓↑

  X-0064（改）INDENT / Z_OP 的非目标格
    非目标格：非数字、非修饰键 → VIM_PASSTHRU
    数字位（0-9）：吞掉（不写 VIM_PASSTHRU）
    修饰键格：KC_NO

  X-0041 / X-0042 重编号（同号两义）
    原 G10 的两条（Normal+a / Visual+h）改编号为 X-0087 / X-0088
    保持 X-0041 = Insert+a（补左 Shift）、X-0042 = Normal+a（不补）

  X-0046（改）g_layer 的非 g 格
    非 g、非修饰键格 → VIM_PASSTHRU；修饰键格（Shift/Ctrl/Alt/GUI）→ KC_NO
```

### 9.2 补充作废

```
  与「VIM_I 原地、VIM_A 右移、VIM_O End+Shift+Enter」相反——作废：
    A 稿 R-0942 R-0943 R-0946
    B 稿 R-1127 R-1128

  与 C-13 的固定行选序列相反——作废：
    A 稿 R-0741（VISUAL_LINE 的 Shift+d 用 Ctrl+Shift+End 或 Shift+→）

  与 D-12（改）「只有 Insert 补左 Shift」冲突——作废：
    C 稿 R-0563（右 Shift+左 Ctrl+C）

  误作废纠正——**恢复**（它们不是与裁决相反，只是不完整）：
    A 稿 R-0096 R-0756（行级 p，但断言缺中间的 Right——以 X-0099 为准）
```

### 9.3 D-12 与 D-15 收口

```
  D-12 最终版（覆盖旧 D-12）
    Insert 下右 Shift+字母 → 补左 Shift、发大写字母
    Normal / VISUAL / VISUAL_LINE 下 → 不补，字母走 vim 语义
    vim 关闭时 → 右 Shift 是普通修饰键（宿主收到 RSFT），不补左 Shift

  D-15 最终版（覆盖旧的「五节为最终层」）
    本文件从「一、冲突裁决」到「十、最小修复」的全部内容共同构成最终裁决层；
    任何编号出现过两次的（D-12、X-0041/42、X-0054、X-0075、X-0064、X-0046），
    以**节号更大的一节**为准（十 > 九 > 八 > … > 一）。
```

### 9.4 补十九正向规则

- X-0089 输入：glue 收到 VIM_I；期望：不发任何键、进 Insert；断言：帧数为 0、层为 BASE。
- X-0090 输入：glue 收到 VIM_A；期望：→ ↓↑ 后进 Insert；断言：帧为 Right、层为 BASE。
- X-0091 输入：glue 收到 VIM_O；期望：End ↓↑, Shift+Enter ↓↑ 后进 Insert；断言：帧序为 End,Shift+Enter。
- X-0092 输入：Normal 下 p（字符级）；期望：→ 先发，再 Ctrl+V；断言：首帧为 Right、随后 Ctrl+V。
- X-0093 输入：C_OP 下**无 Shift** 按 1-9；期望：零帧、count 不变、层仍 C_OP；断言：帧数为 0、count 值与按下前相同、层仍 C_OP。
- X-0106 输入：C_OP 下按住 Shift 按 4；期望：c$（Shift+End+Ctrl+X）后进 Insert；断言：Ctrl+X 1 次、层为 BASE。
- X-0107 输入：C_OP 下按住 Shift 按 g；期望：cG（Ctrl+Shift+End+Ctrl+X）后进 Insert；断言：Ctrl+X 1 次、层为 BASE。
- X-0094 输入：Y_OP 下**无 Shift** 按 1-9；期望：零帧、count 不变、层仍 Y_OP；断言：帧数为 0、count 值与按下前相同、层仍 Y_OP。
- X-0108 输入：Y_OP 下按住 Shift 按 4；期望：y$（Shift+End+Ctrl+C+Esc）；断言：Ctrl+C 1 次、Esc 1 次、层回 NORMAL。
- X-0109 输入：Y_OP 下按住 Shift 按 g；期望：yG（Ctrl+Shift+End+Ctrl+C+Esc）；断言：Ctrl+C 1 次、Esc 1 次、层回 NORMAL。
- X-0095 输入：Normal 按 3 再按 D；期望：Home,Shift+Down×2,Shift+End,Shift+→,Ctrl+X；断言：Shift+Down 2 次、Ctrl+X 1 次。
- X-0096 输入：D_OP 按 3 再按 $（Shift+4）；期望：3 被吞、$ 执行 d$（Shift+End+Ctrl+X）；断言：Ctrl+X 1 次、无 Shift+Down。
- X-0097 输入：D_OP 按 3 再按 0；期望：3 被吞、0 执行 d0（Shift+Home+Ctrl+X）；断言：Ctrl+X 1 次。
- X-0098 输入：D_OP 按 Shift+6；期望：吞掉（d^ 不提供）；断言：帧数为 0、层仍 D_OP。
- X-0099 输入：Normal 按 V 进行选、y 复制、再按 p 粘贴；期望：进入行选发 Home,Shift+End；y 先补 Shift+→ 再发 Ctrl+C,Esc；p 发 End,→,Shift+Enter,Ctrl+V（末尾无 Esc）；断言：完整帧序为 Home,Shift+End,Shift+→,Ctrl+C,Esc,End,→,Shift+Enter,Ctrl+V。
- X-0100 输入：VISUAL（字符选）下按 Shift+4；期望：VIM_VIS_DOL → Shift+End；断言：帧为 Shift+End、不含 Shift+→。
- X-0104 输入：VISUAL_LINE（行选）下按 Shift+4；期望：不发键、行范围不变；断言：帧数为 0。
- X-0101 输入：VISUAL（字符选）下按 Shift+6；期望：VIM_VIS_CARET → Shift+Home；断言：帧为 Shift+Home。
- X-0105 输入：VISUAL_LINE（行选）下按 Shift+6；期望：不发键、行范围不变；断言：帧数为 0。

PATCH16G: fix=6 voids=6 rules=13

## 十、最小修复（第 3 轮 9ca2fc69 的四组）

### 10.1 README §3.4.2 与 D-12 统一

```
  §3.4.2 的右 Shift 条改为：
    「右 Shift（仅 vim 开启时）：单独不发送；
      在 **Insert** 下与字母同按 → 临时补左 Shift（右Shift+a = A）；
      在 Normal / VISUAL / VISUAL_LINE 下 → 不补，字母走 vim 语义；
      vim 关闭时 → 右 Shift 就是普通修饰键（宿主收到 RSFT）」

  恢复（不误作废）：C 稿 R-0563（右Shift+Ctrl+C 在 Insert 下 = Ctrl+Shift+C）
  作废（与上面相反）：C 稿 R-0563 中「无模式限定」的部分——已在 9.2 作废，此处恢复为「仅 Insert 有效」
```

### 10.2 补充作废与撤销误作废

```
  补充作废（与 04:49 执行表 / 各项裁决相反）：
    C 稿 R-0057（VIM_I → Home）
    C 稿 R-0059（VIM_A → End）
    C 稿 R-0060（VIM_O → Home,Shift+Enter,Up）
    C 稿 R-1013 R-1014 R-1015
    B 稿 R-1140（下方开行 Home+Up）
    C 稿 R-0745 R-0746（VISUAL_SHIFT 的 4/6 用 VIM_DOLLAR/VIM_CARET）
    B 稿 R-1002（INDENT 数字退出为计数）
    B 稿 R-1014（Z_OP 数字回 NORMAL）
    C 稿 R-0831（D_OP 按 g 后按 3 重识别计数）
    B 稿 R-1078（进入 Z_OP 时计数丢失）
    C 稿 R-0714（VISUAL_LINE 按 V 零帧）

  撤销误作废（它们不与裁决相反）：
    A 稿 R-0256（关闭时 RSFT+A）——恢复
    C 稿 R-0639（宿主收到 RShift）——恢复
    C 稿 R-0058——恢复
    B 稿 R-0741（Caps 在 Z_OP，与可视 y 无关）——恢复
```

### 10.3 落地 X-0087 / X-0088 并补鼠标 Esc 两模式

- X-0087（与 X-0042 同义，任选其一执行）输入：Normal 下按住右 Shift 按 a；期望：不补左 Shift，a 按 vim 语义进 Insert；断言：无 Shift 帧、层为 BASE。
- X-0088 输入：VISUAL 下按住右 Shift 按 h；期望：不补左 Shift，h 扩展选区；断言：无 Shift 帧、层仍 VISUAL。
- X-0102 输入：VISUAL 进鼠标模式后按 Esc；期望：回 VISUAL 再按可视 Esc 规则 → 退选区 + 恰好 1 Esc；断言：Esc 帧 1 个、层为 NORMAL。
- X-0103 输入：VISUAL_LINE 进鼠标模式后按 Esc；期望：回 VISUAL_LINE 再按行选 Esc 规则 → NORMAL + 1 Esc；断言：Esc 帧 1 个。

### 10.4 序列口径统一

```
  X-0056（改）空文档 V d
    Home ↓↑, Shift+End ↓↑, Shift+→ ↓↑, Ctrl+X ↓↑（补上 Shift+→）
    说明：行选进入本身已发 Home,Shift+End，所以 d 只补 Shift+→

  X-0075（改）3Y 的 count 展开
    Home,Home,Shift+Down×N,Ctrl+C,Esc,Up（N 就是 count，不写 N−1）
    依据：VIM_Y_UPPER 基模板本身就是 Shift+Down×1，count=3 时展开为 ×3

  X-0095（改）3D 的 Home 次数
    与 X-0074（3C）统一为 **一个 Home**：
    Home ↓↑, Shift+Down ↓↑×(N−1), Shift+End ↓↑, Shift+→ ↓↑, Ctrl+X ↓↑

  VISUAL 的 y（§4.5b 规则 1 要求拆键码）
    README §2.6 的 y 改用 VIM_VIS_Y（Ctrl+C + Esc，回 NORMAL）
    VIM_Y_UPPER 只用于 NORMAL_SHIFT 的 Y（行级复制）
```

PATCH16H: fix=4 voids=11 restore=4 rules=4

### 10.5 补充作废与新缺口

```
  作废（与 VISUAL_SHIFT 的 4/6 新键码相反）：
    B 稿 R-0280（VISUAL_SHIFT 把 1-9/0 全写 KC_NO）

  重新作废（10.2 恢复有误）：
    C 稿 R-0058（断言 VIM_I 发两个 Home，与新表 VIM_I 零帧相反）

  低危修正：
    9.1 中 X-0075 的 ×(N−1) 表述作废，统一用 10.4 的 ×N
    7.2 中「dd 与 V d 一样」改为「dd 发 Home,Home；V d 发 Home（进入时已发一次）」
```

### 10.6 第 5 轮补丁（B 稿作废与 C/Y 的 Shift+6）

```
  作废（只针对可视场景的旧编号；B 稿的 R-0741/R-0745/R-0746 是 Caps 规则，**不得作废**）：
    C 稿 R-0741（可视 y 用 VIM_Y_UPPER）
    （可视 4/6 的旧断言已由 8.4 作废 A:R-0286/0287、由 10.2 作废 C:R-0745/0746）

  补规则：
    X-0110 输入：C_OP 下按住 Shift 按 6；期望：吞掉（c^ 不提供）；断言：帧数为 0、层仍 C_OP、count 不变。
    X-0111 输入：Y_OP 下按住 Shift 按 6；期望：吞掉（y^ 不提供）；断言：帧数为 0、层仍 Y_OP、count 不变。
    X-0112 输入：行选下按 Shift+c；期望：Home,Shift+End,Shift+→,Ctrl+X,Shift+Enter,← → 进 Insert（留空行）；断言：Ctrl+X 1 次、Shift+Enter 1 次、层为 BASE。
    X-0113 输入：字符选下按 Shift+c；期望：Shift+End,Ctrl+X 后进 Insert；断言：Ctrl+X 1 次、层为 BASE。
```

### 10.7 第 5 轮最后三条作废

```
  作废：本段原有的「B 稿 R-0741/R-0745/R-0746」三条**撤回**——
        它们是 Caps 相关规则（Caps 在 Z_OP 保持 Ctrl、松开不残留、vim 关闭时清理），
        与可视 y / 可视 4-6 无关，属于误伤。
        可视 y 的旧断言已在 10.6 处理（C:R-0741）。

  补两条规则：
    X-0114 输入：VISUAL_SHIFT 按 g；期望：VIM_VIS_G → Ctrl+Shift+End；断言：帧为 Ctrl+Shift+End、不是 Ctrl+End。
    X-0115 输入：NORMAL_SHIFT 按 g；期望：VIM_G_UPPER → Ctrl+End；断言：帧为 Ctrl+End、不带 Shift。
```

### 10.8 V c / V s 的留空行尾串（**只行选**）

```
  裁决：**只有 VISUAL_LINE 的 c / s**（以及行选下的 Shift+c）在 Ctrl+X 之后补 Shift+Enter,←，
        让整行位置留一个空行并进入 Insert——与 cc/S 等价。
        **字符选的 c / s 不补**：它删的是选中的字符，原地进 Insert 即可；
        补 Shift+Enter,← 会在行中间硬插一个换行，破坏内容。

  作废：C 稿 R-0708（只断言 Ctrl+X 后进 BASE，漏了行选的留空行）
  补规则：
    X-0116 输入：**字符选**下按 c；期望：Ctrl+X → 进 Insert；断言：Shift+Enter 帧数为 0、层为 BASE。
    X-0117 输入：**行选**下按 c；期望：Shift+→,Ctrl+X,Shift+Enter,← → 进 Insert；断言：Shift+Enter 1 次、Left 1 次。
    X-0118 输入：**字符选**下按 s；期望：Ctrl+X → 进 Insert；断言：Shift+Enter 帧数为 0。
    X-0119 输入：**行选**下按 s；期望：Shift+→,Ctrl+X,Shift+Enter,← → 进 Insert；断言：Shift+Enter 1 次。
```

### 10.9 行选 g 与 cc/S 帧序收口

```
  §2.7 行选的 g 已改为 VIM_VIS_G（与 §2.6 一致，同一物理格不会产出两个码）

  作废：
    C 稿 R-0742（断言 VISUAL_SHIFT 按 g 产出 VIM_G_UPPER）
    C 稿 R-0708（断言 V c 只有 Ctrl+X 后进 BASE，漏 Shift+Enter,←）
```

### 10.10 误伤纠正说明

```
  误作废已撤回：B 稿 R-0741 / R-0745 / R-0746（Caps 规则，不是可视场景）
  已确认作废：C 稿 R-0741（可视 y）、R-0742（行选 g）、R-0708（V c 帧序）
  保留不动：B 稿 R-0797 / R-0852（可视 y 只断言 Ctrl+C,Esc，不含旧键码）
```

### 10.11 行选 Shift+→ 的方向限定

```
  补规则：
    X-0120 输入：VISUAL_LINE 向上扩选（按 k）后按 d；期望：不发 Shift+→，直接 Ctrl+X；
                 断言：Shift+→ 帧数为 0、Ctrl+X 1 次。
  依据：§3.3.9「DOWN 态补一次 Shift+Right」——向上选时顶部已含换行，再补会多选一行。
```
