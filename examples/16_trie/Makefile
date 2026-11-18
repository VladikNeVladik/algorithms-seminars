# Copyright 2024 Vladislav Aleinik

# Compilation flags:
CFLAGS=\
	-O2                          \
	-Wall                        \
	-Werror                      \
	-Wformat-security            \
	-Wignored-qualifiers         \
	-Winit-self                  \
	-Wswitch-default             \
	-Wfloat-equal                \
	-Wpointer-arith              \
	-Wtype-limits                \
	-Wempty-body                 \
	-Wno-logical-op              \
	-Wstrict-prototypes          \
	-Wold-style-declaration      \
	-Wold-style-definition       \
	-Wmissing-parameter-type     \
	-Wmissing-field-initializers \
	-Wnested-externs             \
	-Wno-pointer-sign            \
	-Wno-unused-result           \
	-std=gnu99                   \
	-lm

INCLUDES=\
	trie.h \
	utils.h

build/test: test.c trie.c $(INCLUDES)
	@mkdir -p build
	@$(CC) trie.c test.c ${CFLAGS} -o build/test

run: build/test
	@./build/test

.PHONY: run

# Подключаем тестовую инфраструктуру.
PROGRAM=test
PROGRAM_NAME=16_trie
TESTS = 00 01

include ../../homework/common.mk