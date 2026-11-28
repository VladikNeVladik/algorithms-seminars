// Copyright 2026 Vladislav Aleinik
#ifndef HEADER_GUARD_TRIE_H_INCLUDED
#define HEADER_GUARD_TRIE_H_INCLUDED

#include <stdint.h>
#include <stdbool.h>

#define LEAF_NODE_MAX_NIBBLES 63U

typedef struct
{
    // Поле, содержащее динамический тип узла.
    uint8_t flags;
    uint8_t padding;
    // Индекс следующего узла в массиве.
    uint16_t next[16];
    uint64_t value;
} BRANCH_NODE;

typedef struct
{
    // Поле, содержащее:
    // - Динамический тип узла.
    // - Кол-во полубайт.
    uint8_t flags;
    // От 0 до 14 полубайт.
    uint8_t nibbles[(LEAF_NODE_MAX_NIBBLES+1U)/2U];
    uint64_t value;
} LEAF_NODE;

typedef union
{
    // Поле, содержащее:
    // - Динамический тип узла.
    uint8_t flags;
    BRANCH_NODE branch;
    LEAF_NODE leaf;
} TRIE_NODE;

typedef struct
{
    // Массив для выделения узлов.
    TRIE_NODE* array;
    // Ёмкость массива для выделения узлов.
    uint16_t capacity;
    // Кол-во выделенных байт.
    uint16_t size;

    uint16_t root;
} PATRICIA_TRIE;

void trie_init(PATRICIA_TRIE* trie);
void trie_insert(PATRICIA_TRIE* trie, uint8_t* nibbles, uint16_t size, uint64_t value);
bool trie_search(PATRICIA_TRIE* trie, uint8_t* nibbles, uint16_t size, uint64_t* value);
void trie_print(PATRICIA_TRIE* trie);

#endif // HEADER_GUARD_TRIE_H_INCLUDED
