# /tmp/testsuite-b/Makefile — 纯 C11，无外部依赖。
#
#   make test        编译并运行**行为用例**；实现未完成时应为 pass=0（X-0035）
#   make self-test   只跑夹具自检（6 条，应全绿，证明帧模型本身可用）
#   make list        列出全部用例名
#   ./test_host --filter=子串   只跑名字含该子串的用例
#   make clean
#
# 被测实现（下一轮）只需把 .c 放进 sut/ 目录即可自动编入；
# 若没有 sut/*.c，则使用 stub/qmk.c 里的 weak 空实现 —— 可编译、可运行、行为用例全红。

CC      ?= cc
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra -I.
SUT     ?= $(wildcard sut/*.c)
BIN      = test_host

.PHONY: test self-test list clean

$(BIN): test_host.c stub/qmk.c stub/qmk.h $(SUT)
	$(CC) $(CFLAGS) -o $@ test_host.c stub/qmk.c $(SUT)

test: $(BIN)
	./$(BIN)

self-test: $(BIN)
	./$(BIN) --harness

list: $(BIN)
	./$(BIN) --list

clean:
	rm -f $(BIN)
