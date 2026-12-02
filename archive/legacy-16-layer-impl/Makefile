# qmk-vim-fn — 主机侧测试（不参与 QMK 固件构建）
#
#   make test    跑全部 360 个行为用例（实现：src/vim_impl.c）
#   make list    列出用例名
#   make clean   清理构建产物
#
# 固件集成：把 src/vim_impl.c 放进键盘 keymap 目录即可（强定义 vim_cfg /
# keymaps / process_record_user / matrix_scan_user / keyboard_post_init_user）。

SUT ?= $(abspath src/vim_impl.c)

.PHONY: test list clean self-test

test:
	$(MAKE) -C test -B test SUT=$(SUT)

self-test:
	$(MAKE) -C test -B self-test

list:
	$(MAKE) -C test -B list

clean:
	$(MAKE) -C test clean
