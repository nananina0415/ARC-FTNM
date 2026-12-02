/*
 * Functions for dealing with linked lists of goodies
 *
 * @(#)list.c	4.12 (Berkeley) 02/05/99
 *
 * Rogue: Exploring the Dungeons of Doom
 * Copyright (C) 1980-1983, 1985, 1999 Michael Toy, Ken Arnold and Glenn Wichman
 * All rights reserved.
 *
 * See the file LICENSE.TXT for full copyright and licensing information.
 */

#include <stdlib.h>
#include <curses.h>
#include "core/rogue.h"

#ifdef MASTER
int total = 0;			/* total dynamic memory bytes */
#endif

struct game_item {
    THING thing;
    struct game_item *previous, *next;
};
struct item_label {
    char *text;
    struct item_label *next;
};

static struct game_item *game_items;
static struct item_label *item_labels;

void swap_game_item_storage(void)
{
    static struct game_item *saved_items;
    static struct item_label *saved_labels;
    struct game_item *items = game_items;
    struct item_label *labels = item_labels;
    game_items = saved_items;
    item_labels = saved_labels;
    saved_items = items;
    saved_labels = labels;
}

char *keep_item_label(char *label)
{
    if (!label)
        return NULL;
    struct item_label *entry = malloc(sizeof *entry);
    if (!entry) {
        free(label);
        return NULL;
    }
    entry->text = label;
    entry->next = item_labels;
    item_labels = entry;
    return label;
}

void reset_game_items(void)
{
    while (game_items)
        discard(&game_items->thing);
    while (item_labels) {
        struct item_label *entry = item_labels;
        item_labels = entry->next;
        free(entry->text);
        free(entry);
    }
}

/*
 * detach:
 *	takes an item out of whatever linked list it might be in
 */

void
_detach(THING **list, THING *item)
{
    if (*list == item)
	*list = next(item);
    if (prev(item) != NULL)
	item->l_prev->l_next = next(item);
    if (next(item) != NULL)
	item->l_next->l_prev = prev(item);
    item->l_next = NULL;
    item->l_prev = NULL;
}

/*
 * _attach:
 *	add an item to the head of a list
 */

void
_attach(THING **list, THING *item)
{
    if (*list != NULL)
    {
	item->l_next = *list;
	(*list)->l_prev = item;
	item->l_prev = NULL;
    }
    else
    {
	item->l_next = NULL;
	item->l_prev = NULL;
    }
    *list = item;
}

/*
 * _free_list:
 *	Throw the whole blamed thing away
 */

void
_free_list(THING **ptr)
{
    THING *item;

    while (*ptr != NULL)
    {
	item = *ptr;
	*ptr = next(item);
	discard(item);
    }
}

/*
 * discard:
 *	Free up an item
 */

void
discard(THING *item)
{
    struct game_item *entry = (struct game_item *)item;
    if (entry->previous)
        entry->previous->next = entry->next;
    else
        game_items = entry->next;
    if (entry->next)
        entry->next->previous = entry->previous;
#ifdef MASTER
    total--;
#endif
    free(entry);
}

/*
 * new_item
 *	Get a new item with a specified size
 */
THING *try_new_item(void)
{
    struct game_item *entry = calloc(1, sizeof *entry);
    if (!entry)
        return NULL;
    entry->next = game_items;
    if (game_items)
        game_items->previous = entry;
    game_items = entry;
#ifdef MASTER
    total++;
#endif
    return &entry->thing;
}

THING *
new_item()
{
    THING *item = try_new_item();
    if (!item)
        my_exit(EXIT_FAILURE);
    return item;
}
