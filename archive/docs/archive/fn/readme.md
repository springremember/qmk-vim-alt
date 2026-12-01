# Fn 层规范（fn/readme）

> 本文从各文档对 `fn/readme` 的引用重建（原文件在 NFS 故障中丢失）。
> 引用来源：`docs/键盘迁移计划.md`、`docs/全面审查报告.md`、`qmk/on-device-checklist.md`、`vim/changes.md`

---

## 1. 基础规则

### 规则 1：Fn 层未定义的键一律吞键

**Fn 层未定义的键（含修饰键）一律吞键**（`fn/readme` 1.3.0）。

原因：Fn 层是修饰层，不吞会泄漏宿主（如 Fn+h 变成 h）。

### 规则 2：层键豁免

**myfn 键自身及一切 QK 层键（`MO`/`LT`/`LM`/`TT`/`OSL`）press/release 一律放行**。

原因：Fn = `MO(layer)`，其**释放**到达时 Fn 层仍激活 → 若落入 `default: return false`，**层永不关闭**（QK61 曾实际触发，键盘整体失效）。

### 规则 3：只实现自己能实现的功能

`fn/readme` §1/§5「只实现自己能实现的功能」——做不到的功能**拦截后吞键（空跑）**，不泄漏。

---

## 2. 键位

### 2.1 F 区

```
Fn + 1..0 ──→ F1-F10
Fn + -    ──→ F11
Fn + =    ──→ F12
```

### 2.2 音量【强制覆盖】

```
Fn + ← ──→ 音量-
Fn + → ──→ 音量+
```

> **强制覆盖**：即使键盘原有其他功能，也强制用这个映射。
> （项目原规范为 `Fn+[`/`]`，后改为方向左右。）

### 2.3 电量

```
Fn + Space ──→ 电量显示
```

### 2.4 蓝牙/无线

```
Fn + Q ──→ BLE1
Fn + W ──→ BLE2
Fn + E ──→ BLE3
Fn + R ──→ 2.4G
```

### 2.5 VIM_TOGGLE

```
Fn + Caps ──→ VIM_TOGGLE ──→ 开关 vim
```

### 2.6 保命/初始化

```
Fn + Esc（长按 3s）──→ 初始化（EEPROM reset）
Fn + 右 Shift + Esc ──→ bootloader
```

> **优先级最高**：`Fn+RShift+Esc` → bootloader 是保命键，**须用物理修饰键影子判定**（吞掉 RShift 后 `get_mods()` 不再含 RShift，组合会失效）。
> 其 `wait_ms(50)` 属保命键特例，不受「引擎禁用 `wait_ms`」约束。

### 2.7 休眠/唤醒

```
Fn + L        ──→ 休眠
Fn + 右上角    ──→ 唤醒
```

> **注意**：`docs/键盘迁移计划.md` 记录 NUT65 v2.11 实现、QK61 空跑。
> 前提：无物理开关 + 非 USB 有线，否则空跑。

---

## 3. 处理顺序

```
process_record_user
  │
  ├── 1. 键盘专属（Fn+Esc 3s reset / Ctrl+Alt+Del / Shift+Esc）
  │
  ├── 2. myfn（Fn+L / Fn+右上角 / Fn+T / Fn+Space）
  │        └── Fn+Q/W/E/R 由厂商处理
  │
  └── 3. 其他
```

---

## 4. 与其他模块的关系

| 模块 | 关系 |
|---|---|
| vim 引擎 | Fn 层按键**不经过** vim 引擎 |
| Caps | `Fn+Caps` = `VIM_TOGGLE` |
| RGB | Fn 层的 RGB 键（`RGB_MOD` 等）由键盘定义 |
| 鼠标 | Fn 层无鼠标键 |

---

## 5. 待确认

1. **音量**：方向左右（用户最新）vs `[`/`]`（原规范）——**以方向左右为准**
2. **媒体键**：Air75 实际无媒体键（是 F1-F12 + 蓝牙 + 系统 + RGB）
3. **休眠/唤醒**：QK61 空跑，NUT65 实现

---

**版本**：1.3.0（从引用重建）
