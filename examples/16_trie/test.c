// Copyright 2024 Vladislav Aleinik
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "trie.h"
#include "utils.h"

#define STRING_SIZE 100U

int main(void)
{
	// Инициализируем префиксном дереве.
	PATRICIA_TRIE trie;
	trie_init(&trie);

	char input[STRING_SIZE + 1U];
	uint64_t i = 0U;
	while (true)
	{
		// Считываем новую строку.
		int ret = scanf("%100s", input);
		if (ret != 1)
		{
			return EXIT_SUCCESS;
		}

		int len = strlen(input);

		if (len > 0 && input[len] == '\n')
		{
			input[len] = '\0';
			len -= 1;
		}

		// Производим поиск строки в префиксном дереве.
		uint64_t value;
		bool found = trie_search(&trie, input, len * 2U, &value);
		if (found)
		{
			printf("FOUND %lu\n", value);
		}
		else
		{
			printf("INSERT \"%s\"\n", input);
			trie_insert(&trie, input, len * 2U, i);
			++i;
		}

		// trie_print(&trie);
	}
}
