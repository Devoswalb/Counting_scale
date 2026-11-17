#pragma once

#include <pgmspace.h>
#include "menu_types.h"

#define MENU_ITEM_MAX_TOKENS 5
#include "core/model/token_types.h"
#include "core/model/domain_types.h"
#include "core/model/event_types.h"

typedef struct
{
    uint8_t id;
    uint8_t parent;
    MenuItemType type;
    const char *label;
    const char *unit;
    Token tokens[MENU_ITEM_MAX_TOKENS];
} MenuItem;

extern const MenuItem menu_table[];
extern const uint8_t menu_table_size;
