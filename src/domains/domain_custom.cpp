#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/utils/utils.h"
#include "domain_custom.h"
#include "config/machine_config.h"
#include "modules/console/console.h"
#include "modules/persistence/persistence.h"

#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))

static void custom_save(const Event &evt);
static void custom_get(const Event &evt);

static const CustomCommandEntry customCmdTable[] =
    {
        {EVT_SAVE, PARAM_UNKNOW, custom_save},
        {EVT_GET, PARAM_UNKNOW, custom_get},
};

void machine_custom_handle(const Event &evt)
{
    for (size_t i = 0; i < ARRAY_SIZE(customCmdTable); i++)
    {
        if (customCmdTable[i].type == evt.type &&
            customCmdTable[i].param == evt.param)
        {
            customCmdTable[i].handler(evt);
            return;
        }
    }

    Console_Print(MSG_ERR,
                  "CUSTOM: Command not supported in module(type=%d param=%d)\n",
                  evt.type,
                  evt.param);
}

static const DomainOps CUSTOM_OPS = {machine_custom_handle, NULL, NULL};

const DomainOps *domain_custom_ops(void)
{
    return &CUSTOM_OPS;
}

//----------------------------------
//--------COMMAND FUNCTIONS---------
//----------------------------------

static void custom_save(const Event &evt)
{
    if (evt.id >= CONFIG_CUSTOM_SLOTS || evt.val_string[0] == '\0')
    {
        Console_Print(MSG_ERR, "Usage: SAVE CUSTOM <id> \"text\"");
        return;
    }
    if (strlen(evt.val_string) >= CONFIG_CUSTOM_LEN)
    {
        Console_Print(MSG_ERR, "CUSTOM: text too long (max %u)", static_cast<unsigned>(CONFIG_CUSTOM_LEN - 1));
        return;
    }

    MachineConfig *cfg = machine_config_edit();
    utils_strcopy_safe(cfg->customer[evt.id], evt.val_string, sizeof(cfg->customer[evt.id]));
    machine_config_mark_dirty();
    machine_config_save();
}

static void custom_get(const Event &evt)
{
    if (evt.id >= CONFIG_CUSTOM_SLOTS)
        return;

    Console_Print(MSG_OUT, "CUSTOM %u=\"%s\"",
                  static_cast<unsigned>(evt.id),
                  machine_config_get()->customer[evt.id]);
}
