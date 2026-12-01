#include <curses.h>
#include "core/rogue.h"

THING *find_obj(int y, int x)
{
    for (THING *item = lvl_obj; item; item = next(item))
        if (item->o_pos.y == y && item->o_pos.x == x)
            return item;
    return NULL;
}

THING *monster_at(int y, int x)
{
    for (THING *monster = mlist; monster; monster = next(monster))
        if (monster->t_pos.y == y && monster->t_pos.x == x)
            return monster;
    return NULL;
}

int dungeon_symbol_at(int y, int x)
{
    const THING *monster = monster_at(y, x);
    return monster ? monster->t_disguise : ground_symbol_at(y, x);
}

int ground_symbol_at(int y, int x)
{
    const THING *item = find_obj(y, x);
    return item ? item->o_type : (int)terrain_at(y, x);
}
