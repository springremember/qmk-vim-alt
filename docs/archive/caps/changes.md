# Caps 模块变更记录

> 本文从各文档对 `caps/changes.md` 的引用重建（原文件在 NFS 故障中丢失）。
> 引用来源：`vim/changes.md`、`docs/键盘迁移计划.md`、`docs/全面审查报告.md`、`qmk/on-device-checklist.md`

---

## 2.0.0（2026-12，层化重构）

**Caps = Ctrl**（用户定稿）。

- `Caps` 键按下 = 左 `Ctrl` 按下
- 松开 = 释放
- 与其他键组合 = `Ctrl+键`（如 `Caps+C` = `Ctrl+C`）
- **Caps 模式废弃**：`F1-F12` + `Ctrl+键` 的旧模式删除
- `Fn+Caps` = `VIM_TOGGLE`（开关 vim）

---

## 1.1.0（2026-09）

**Caps 模式**（现已废弃，记录历史）：

- `Fn+Caps` 单击 = 开关 vim
- 裸 `Caps` 单击 = 无任何效果
- `Caps` **按下即进入 Caps 模式**（不等 200ms）
  - `1`–`0`/`-`/`=` → `F1`–`F12`（**不带 Ctrl**）
  - 其余全部键 → `Ctrl+该键`
  - `Esc` → `Ctrl+Esc`（不触发 vim Esc 切换）
- 按下期间未按其它键就抬起 → 撤销本次进入（不误发键、不改 vim 状态）
- 松开 `Caps` → 退出（反注册所有键与 Ctrl，防卡键）
- `Caps` 始终被消费（永不作 Caps Lock）

**取代 1.0.0**：历史上曾为「单击开关 vim / 长按临时 Normal」，已废弃。

---

## 1.0.0（初始）

- `Caps` 单击 = 开关 vim（开=Insert 起）
- `Caps` 长按 = 临时 Normal
- `Fn+Caps` 无特殊（等同裸 Caps）

---

## 引用处的说明

`vim/changes.md:75` 说：
> Caps 按下即进入 Caps 模式（不等 200ms），按下期间未按其它键就抬起则撤销

`docs/键盘迁移计划.md:7` 说：
> "Caps 单击开关 vim / 长按临时 Normal" 已被 `caps/changes.md` 1.1.0 取代

`docs/全面审查报告.md:52` 说：
> `Fn+Caps`「退出/开关 Vim」语义含混（`kv_disable` 主开关 or 退到 Insert？）

---

**版本**：2.0.0（Caps = Ctrl）
