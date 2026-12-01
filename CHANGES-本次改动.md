# 本次 README 改动对照（e3f1e3c → f64d01e）

行数：1341 → 1402（+291 / −230）

## 1. 层表（§2.0.0）
```
改前  18 层，Alt/GUI 无层、鼠标无 Shift 层、操作符无 g 子层
改后  24 层，新增：
        normal_alt_layer / normal_gui_layer   （Alt/GUI 组合透传）
        mouse_shift_layer                     （滚轮）
        delete_op_g_layer / change_op_g_layer / yank_op_g_layer （dgg/cgg/ygg）
      caps_hold_layer 触发 LT(…) → LM(…, MOD_LCTL)，层内「全空」→「全 KC_TRNS」
      新增「Shift 归属总规则」：需要 Shift 的字符只进 *_SHIFT 层，非 SHIFT 层同位 KC_NO
```

## 2. Esc（§1.1）
```
改前  6 分支图 + 实现约束只有「<200ms 补发真 Esc」一维
改后  四情况判定表：Insert 无宽限→零帧进 Normal；宽限内<200ms→发真 Esc；
      宽限内≥200ms→零帧进 Normal；Normal 空闲→真 Esc+进 Insert+开窗
      Visual→退选区补 1 Esc；操作符/前缀层内→回原模式零帧
      删掉「不得依赖周期钩子（task 没有调用点）」；Shift+Esc 改用 get_mods 判定
```

## 3. emit（§4.1 / §4.4）
```
改前  press 立即 + release 由 task 在 VIM_TAP_GAP_MS 后发出 + EMIT_CAP=256 队列
改后  成对发键（press→release 紧跟）+ 消费栈抵消；无队列、无 task、无容量上限
      清修饰范围从「清 Ctrl」扩到「清全部物理修饰（Ctrl/Shift/Alt/GUI）」
      §4.4 从「队列容量 256、8 倍余量」改为「无队列、无溢出策略，只保留 REC_MAX=64」
```

## 4. NORMAL 层（§2.1）
```
改前  含 0/^/$/x/X + i/a/o/p/u/s/J/w/b/e + Z/>/</d/c/y + 数字
改后  只留不需要 Shift 的：h/j/k/l、0、x、X、i/a/o/p/u/s/w/b/e、d/c/y、数字
      ^ $ Z > < J S V G 全部移到 §2.2（NORMAL_SHIFT）
      Alt/GUI 从「层里显式写 BASE 值」（无层）改为「进 normal_alt_layer/normal_gui_layer」
```

## 5. NORMAL_SHIFT（§2.2）
```
改前  白名单 12 键：d/c/y/w/b/e/g/x/p/a/i/o
改后  按物理位置重写，新增：
        v→TO(visual_line)  z→TO(z_layer)  .→TO(indent)  ,→TO(indent)
        j→VIM_J_UPPER  s→VIM_S_UPPER  4→VIM_DOLLAR  6→VIM_CARET
        x→VIM_X_UPPER（原来直映 KC_BSPC，带 Shift 会变前进删除）
      删除「H/J/K/L 不能模拟」里的 J（J 现在提供）
```

## 6. 两个可视 SHIFT 层（§2.6 / §2.7）
```
改前  只有 D/C/Y
改后  VISUAL_SHIFT 补 v→TO(visual_line)、g→VIM_G_UPPER、4→$、6→^
      VISUAL_LINE_SHIFT 补 v→TO(visual)、g→VIM_G_UPPER
      删除两处过时的「实现状态：D/C/Y 送不到」注
```

## 7. pending（§2.0.1）
```
改前  「pending 只剩一种：计数」+ 别处又说「计数也不算 pending」→ 黄灯永不亮
改后  pending = 已记录未消费的计数；黄灯 = Normal 且 count 已记录；
      清零条件：命令执行完 / Esc / 切层 / vim 关闭
```

## 8. 层数口径
```
改前  14 行「13+5」、36 行「8 模式层 + 1 Caps」、层表 18 行 —— 三种说法
改后  统一为「24 层，见 §2.0.0」
```

## 9. 键码表（§4.6）
```
改前  混列死码（VIM_ZERO/VIM_G_LOWER/VIM_G）与缺项（8 个 *_UPPER、*GG、GT_W）
改后  按实际产出分组重建：单键 / 计数 / 大写与符号 / 前缀子层 / 操作符 / 缩进 /
      归一化 / 模式开关；注明 x/X 不走 glue
```

## 10. 鼠标章节（第三章）
```
改前  三.1 进出写「TO(mouse_layer) 直接进出」；三.2 只有 h/j/k/l/Space/Enter；
      Shift+J/K 滚轮与「Shift press 被吞」矛盾
改后  进入记模式、退出 layer_move 回去；mouse_layer 加 ↑/↓ 滚轮；
      新增 mouse_shift_layer 承载 Shift+J/K；右 Alt 的 press 不参与退出规则
```

## 11. fn 章节
```
改前  只有规则 1/2/3 一句话；键位缺 Fn+T；处理顺序与键位表对不上
改后  补回原因（为什么会泄漏、QK61 层永不关闭的实例）、音量原规范备注、
      保命键最高优先级、强制覆盖边界；新增 Fn+T=有线模式；
      唤醒 / Ctrl+Alt+Del 键位标注「由各键盘布局自定」；处理顺序列到子项
```

## 12. 规则细则
```
D26      空插入一律不补 → 按入口分：a/A 补 1 个 ←，i/o/O 不补，cc 保留特例
dgg      「留在本层等第二个 g」（做不到）→ TO(delete_op_g_layer)
dd 末行  「可删末行、不留空行」→ 补一句「末行无换行时留一个空行（已知偏差）」
$        字符级可视补 Shift+→（含换行）→ 只到 Shift+End；行级才补
V y p    「只发 Ctrl+V」→ 按行级规则在下一行新建粘贴
```

## 13. 结构与编号
```
改前  2.11a-e 排在 2.9 之前、缺 2.10；二/三章用 2.x/3.x 与第一章重号
改后  2.10a-e 移到 2.9 之后；第二/三章改 二.1-二.4 / 三.1-三.4
      修掉两处重复标题（2.0.1 与 2.3 各重复一次）
      修悬空引用「见 §2.5 已知偏差」→ §3.3.9
```
