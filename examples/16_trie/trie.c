#include <stdlib.h>
#include <stdio.h>
#include <assert.h>

#include "trie.h"

#define FLAGS_TYPE              0x80
#define FLAGS_TYPE_LEAF         0x80
#define FLAGS_TYPE_BRANCH       0x00
#define FLAGS_VALUE_VALID       0x40

#define FLAGS_LENGTH 0x3F

#define INVALID_NODE 0xFFFFU

uint8_t nibble_get(uint8_t* nibbles, uint8_t index)
{
    uint8_t pos   = index/2U;
    uint8_t shift = (1U - (index & 1U)) * 4U;

    return (nibbles[pos] >> shift) & 0x0FU;
}

void nibble_set(uint8_t* nibbles, uint16_t index, uint8_t nibble)
{
    uint16_t pos   = index/2U;
    uint16_t shift = (1U - (index & 1U)) * 4U;

    nibbles[pos] &= ~(0x0FU << shift);
    nibbles[pos] |= (nibble << shift);
}

uint32_t trie_alloc_node(PATRICIA_TRIE* trie)
{
    if (trie->size == trie->capacity)
    {
        trie->capacity *= 2U;
        if (trie->capacity == 0U)
        {
            printf("dynamic_array_alloc: Reached reallocation limit\n");
            exit(EXIT_FAILURE);
        }

        // Пробуем выделить массив увеличенного размера.
        trie->array = reallocarray(trie->array, trie->capacity, sizeof(TRIE_NODE));
        if (trie->array == NULL)
        {
            printf("dynamic_array_alloc: Unable to reallocate array\n");
            exit(EXIT_FAILURE);
        }
    }

    // Индекс нового выделенного узла в массиве.
    uint16_t index = trie->size;

    // Увеличиваем кол-во выделенных элементов.
    trie->size += 1;

    return index;
}

BRANCH_NODE* branch_node_init(PATRICIA_TRIE* trie, uint32_t index)
{
    BRANCH_NODE* node = (BRANCH_NODE*) &trie->array[index];
    node->flags = FLAGS_TYPE_BRANCH;

    for (uint8_t i = 0U; i < 16U; ++i)
    {
        node->next[i] = INVALID_NODE;
    }
}

void trie_init(PATRICIA_TRIE* trie)
{
    trie->array = (TRIE_NODE*) calloc(64U, sizeof(TRIE_NODE));
    if (trie->array == NULL)
    {
        printf("dynamic_array_init: Unable to allocate node\n");
        exit(EXIT_FAILURE);
    }

    trie->size = 0U;
    trie->capacity = 64U;

    trie->root = INVALID_NODE;
}

uint16_t* trie_append_branch_chain(
    PATRICIA_TRIE* trie,
    uint8_t* nibbles,
    uint16_t size,
    uint16_t current,
    uint16_t* prevNext, 
    uint16_t chainSize)
{
    assert(current + chainSize <= size);

    for (uint16_t i = 0U; i < chainSize; ++i)
    {
        // Выделяем новый узел.
        uint16_t nodeIndex = trie_alloc_node(trie);
        // Устаналиваем указатель на следующий узел у предыдущего узла.
        *prevNext = nodeIndex;

        // Помечаем новый узел как промежуточный.
        BRANCH_NODE* branch = branch_node_init(trie);
        branch->flags = FLAGS_TYPE_BRANCH;
        
        uint8_t nibble = nibble_get(nibbles, current + i);

        // Запрашиваем отложенную запись индекса следующего узла в массиве узлов.
        prevNext = &branch->next[nibble];
    }

    return prevNext;
}

void trie_append_branch_leaf_chain(
    PATRICIA_TRIE* trie,
    uint8_t* nibbles,
    uint16_t size,
    uint16_t current,
    uint16_t* prevNext,
    uint64_t value)
{
    // Количесто полубайт, которое осталось записать. 
    uint16_t nibblesLeft = size - current;
    if (nibblesLeft > LEAF_NODE_MAX_NIBBLES)
    { // Оставшиеся полубайты не поместятся в листовой узел.
        uint16_t chainSize = nibblesLeft - LEAF_NODE_MAX_NIBBLES;

        prevNext = trie_append_branch_chain(
            trie, nibbles, size, current, prevNext, chainSize);

        current += chainSize;
        nibblesLeft = LEAF_NODE_MAX_NIBBLES;
    } // Оставшиеся полубайты поместятся в листовой узел.

    // Выделяем новый узел.
    uint16_t nodeIndex = trie_alloc_node(trie);
    // Устаналиваем указатель на следующий узел у предыдущего узла.
    *prevNext = nodeIndex;

    // Помечаем новый узел как листовой.
    LEAF_NODE* leaf = (LEAF_NODE*) &trie->array[nodeIndex];
    // Инициализируем поля листового узла.
    leaf->flags |= FLAGS_TYPE_LEAF | FLAGS_VALUE_VALID;
    leaf->flags |= nibblesLeft & FLAGS_LENGTH;
    leaf->value = value;

    for (uint8_t i = 0U; i < nibblesLeft; ++i, ++current)
    {
        uint8_t nibble = nibble_get(nibbles, current);
        nibble_set(leaf->nibbles, i, nibble);
    }
}

void trie_insert(PATRICIA_TRIE* trie, uint8_t* nibbles, uint16_t size, uint64_t value)
{
    if (trie->root == INVALID_NODE)
    { // Префиксное дерево пусто.
        // Прикрепляем цепочку BRANCH-узлов к корневому узлу.
       trie_append_branch_leaf_chain(trie, nibbles, size, 0, &trie->root, value);

        return;
    }
    // Префиксное дерево непусто.

    // Номер текущего полубайта.
    uint16_t current = 0U;
    // Индекс текущего узла.
    uint16_t nodeIndex = trie->root;
    // Указатель на индекс следующего узла у предшественника lastNode.
    uint16_t* prevNext = &trie->root;
    // Ищем место для вставки нового узла.
    while (current <= size)
    {
        // Указатель на текущий узел;
        TRIE_NODE* node = &trie->array[nodeIndex];

        // Определяем тип текущего узла в дереве.
        if ((node->flags & FLAGS_TYPE) == FLAGS_TYPE_LEAF)
        {   // Текущий узел - листовой.
            LEAF_NODE* leaf = &node->leaf;

            // Кол-во полубайт в узле.
            uint8_t length = leaf->flags & FLAGS_LENGTH;

            // Номер полубайта в рамках узла.
            uint8_t matchedNibbles = 0;
            uint8_t expectedNibble = 0;
            uint8_t searchedNibble = 0;

            // Номер полубайта в рамках узла.
            uint8_t matchedNibbles = 0;
            uint8_t expectedNibble = 0xFF;
            uint8_t searchedNibble = 0xFF;
            for (; matchedNibbles < length && current < size; ++matchedNibbles, ++current)
            {
                expectedNibble = nibble_get(leaf->nibbles, matchedNibbles);
                searchedNibble = nibble_get(nibbles, current);

                if (expectedNibble != searchedNibble)
                {   // Найден различающийся полубайт.
                    break;
                }

                matchedNibbles++;
                current++;
            }

            if (length == matchedNibbles && current == size)
            {   // Все полубайты искомого слова совпали.
                // Обновляем значение листового узла.
                leaf->value = value;
                leaf->flags |= FLAGS_VALUE_VALID;
                return;
            }

            // Переносим начало листового узла в цепочку узлов ветвления (возможно, пустую).
            prevNext = trie_append_branch_chain(
                trie, leaf->nibbles, length, 0, prevNext, matchedNibbles);

            uint16_t expectedChain;
            if (length > matchedNibbles)
            {
                expectedNibble = nibble_get(leaf->nibbles, matchedNibbles);

                // Создаём expected-цепочку (возможно, из пустого листового узла).
                trie_append_branch_leaf_chain(
                    trie, leaf->nibbles, length, matchedNibbles + 1, &expectedChain, leafValue);
            }

            uint16_t searchedChain;
            if (current < size)
            {
                searchedNibble = nibble_get(nibbles, current);
                
                // Создаём searched-цепочку (возможно, из пустого листового узла).
                trie_append_branch_leaf_chain(
                    trie, nibbles, size, current + 1, &searchedChain, value);
            }

            // Создаём узел ветвления.
            uint16_t branchIndex = trie_alloc_node(trie);
            // Устаналиваем указатель на следующий узел у предыдущего узла.
            *prevNext = branchIndex;

            // Помечаем новый узел как промежуточный.
            BRANCH_NODE* branch = branch_node_init(trie);
            branch->flags = FLAGS_TYPE_BRANCH;

            if (length > matchedNibbles)
            {
                branch->value = value;
            }
            else
            {
                branch->value = leafValue;
                branch->flags |= FLAGS_VALUE_VALID;
            }

            }

            branch->next[expectedNibble] = nodeIndex;
            // Сдвигаем полубайты листового узла.
            for (uint16_t i = 0; i < length - matchedNibbles; ++i)
            {
                branch->value = value;
                branch->flags |= FLAGS_VALUE_VALID;
            }
            leaf->flags = matchedNibbles & FLAGS_LENGTH;

            // Запрашиваем отложенную запись индекса следующего узла в массиве узлов.
            prevNext = &branch->next[searchedNibble];
            // Добавляем цепочку с вставляемым узлом.
            trie_append_branch_leaf_chain(trie, nibbles, size, current + 1, prevNext, value);

            // Все полубайты искомого слова совпали.
            // Обновляем значение листового узла.
            leaf->value = value;
            return true;
        }
        else
        {   // Текущий узел - ветвление.
            BRANCH_NODE* branch = (BRANCH_NODE*) nodePtr;

            if (current == size)
            {   
                // Обновляем значение узла ветвления.
                branch->value = value;
                branch->flags |= FLAGS_VALUE_VALID;
                return;
            }

            // Полубайт, на основе которого будем производить ветвление.
            uint8_t nibble = nibble_get(nibbles, current);

            nodeIndex = branch->next[nibble];
            prevNext = &branch->next[nibble];
            if (nodeIndex == INVALID_NODE)
            { // Интересующая нас ветвь не существует в префиксном дереве.
                // Добавляем цепочку с листовым узлом.
                trie_append_branch_leaf_chain(trie, nibbles, size, current + 1, prevNext, value);
                return true;
            }

            // Переходим к следующему узлу.
            current++;
        }
    }
}

bool trie_search(PATRICIA_TRIE* trie, uint8_t* nibbles, uint16_t size, uint64_t* value)
{
    if (trie->root == INVALID_NODE)
    { // Префиксное дерево пусто.
        return false;
    }

    // Номер текущего полубайта.
    uint16_t current = 0U;
    // Индекс текущего узла.
    uint16_t nodeIndex = trie->root;

    while (current <= size)
    {
        // Указатель на текущий узел;
        TRIE_NODE* node = &trie->array[nodeIndex];

        // Определяем тип следующего узла в дереве.
        if ((node->flags & FLAGS_TYPE) == FLAGS_TYPE_LEAF)
        {
            LEAF_NODE* leaf = &node->leaf;
            // Кол-во полубайт в узле.
            uint8_t length = leaf->flags & FLAGS_LENGTH;

            // Номер полубайта в рамках узла.
            uint8_t i = 0;
            for (; i < length && current < size; ++i, ++current)
            {
                uint8_t expectedNibble = nibble_get(leaf->nibbles, i);
                uint8_t searchedNibble = nibble_get(nibbles, current);

                if (expectedNibble != searchedNibble)
                {   // Найден различающийся полубайт.
                    return false;
                }
            }

            if (i < length || current < size)
            { // Узел содержит слишком мало или слишком много полубайт.
                return false;
            }

            // Все полубайты искомого слова совпали.
            if ((leaf->flags & FLAGS_VALUE_VALID) != 0)
            {
                // Записываем значение, хранящееся в узле.
                *value = leaf->value;
                return true;
            }
            else
            {
                return false;
            }
        }
        else
        {
            BRANCH_NODE* branch = &node->branch;

            if (current == size)
            { // Используем значение в узле ветвления.
                if ((branch->flags & FLAGS_VALUE_VALID) != 0)
                {
                    // Записываем значение, хранящееся в узле.
                    *value = branch->value;
                    return true;
                }
                else
                {
                    return false;
                }
            }

            // Полубайт, на основе которого будем производить ветвление.
            uint8_t nibble = nibble_get(nibbles, current);

            nodeIndex = branch->next[nibble];
            if (nodeIndex == INVALID_NODE)
            { // Интересующая нас ветвь не существует в префиксном дереве.
                return false;
            }

            // Переходим к следующему узлу.
            current++;
        }
    }

    // Полубайты в искомом слове закончились, а мы не дошли до листового узла.
    return false;
}

// Максимальная глубина печати дерева
#define MAX_PRINT_DEPTH 40U

void print_level(uint16_t level, int state[MAX_PRINT_DEPTH])
{
    for (size_t lvl = 0U; lvl < level; lvl++)
    {
        switch (state[lvl])
        {
            case 0:
                printf("    ");
                break;
            case 1:
                printf(" │  ");
                break;
            case 2:
                printf("    ");
                break;
            default: break;
        }
    }
}

uint8_t branch_last_nibble(BRANCH_NODE* branch)
{
    for (uint8_t i = 15; i < 16; --i)
    {
        if (branch->next[i] != INVALID_NODE)
        {
            return i;
        }
    }

    return 16;
}

void trie_print_recursive(PATRICIA_TRIE* trie, uint16_t nodeIndex, uint16_t level, int state[MAX_PRINT_DEPTH])
{
    if (level == MAX_PRINT_DEPTH)
    {
        return;
    }

    state[level] = 0;

    // Указатель на текущий узел;
    TRIE_NODE* node = &trie->array[nodeIndex];

    if ((node->flags & FLAGS_TYPE) == FLAGS_TYPE_LEAF)
    {
        LEAF_NODE* leaf = &node->leaf;
        // Кол-во полубайт в узле.
        uint8_t length = leaf->flags & FLAGS_LENGTH;

        print_level(level, state);
        printf("(V)=");
        if ((leaf->flags & FLAGS_VALUE_VALID) != 0)
        {
            printf("%lx {", leaf->value);
        }
        else
        {
             printf("X {");
        }
        for (uint8_t i = 0; i < length; ++i)
        {
            uint8_t nibble = nibble_get(leaf->nibbles, i);

            printf("%01x", nibble);
        }
        printf("}\n");
    }
    else
    {
        BRANCH_NODE* branch = &node->branch;

        print_level(level, state);
        if ((branch->flags & FLAGS_VALUE_VALID) != 0)
        {
            printf("[V]=%lx\n", branch->value);
        }
        else
        {
            printf("[V]=X\n");
        }

        uint8_t last = branch_last_nibble(branch);
        state[level] = 1;
        for (uint8_t nibble = 0U; nibble < 16U; ++nibble)
        {
            if (branch->next[nibble] != INVALID_NODE)
            {
                if (nibble == last)
                {
                    state[level] = 2;
                }

                print_level(level, state);
                printf("[%01x]──┐\n", nibble);

                trie_print_recursive(trie, branch->next[nibble], level + 1, state);
            }
        }
    }

    state[level] = 2;
}

void trie_print(PATRICIA_TRIE* trie)
{
    int state[MAX_PRINT_DEPTH];
    trie_print_recursive(trie, trie->root, 0, state);
}
