#include "domain_scale.h"

#include <math.h>

#include "modules/console/console.h"
#include "modules/scale/scale.h"

static void print_scale(void)
{
    Console_Print(MSG_OUT, "SCALE 0 %.2f g %s %s", static_cast<double>(scale_net_g()),
                  scale_is_stable() ? "STABLE" : "UNSTABLE", scale_is_simulated() ? "SIM" : "HX711");
}

static void handle_set(const Event &evt)
{
    switch (evt.param)
    {
    case PARAM_TARE:
        if (evt.value != 1)
        {
            Console_Print(MSG_ERR, "Usage: SET SCALE 0 TARE 1");
            return;
        }
        scale_tare();
        Console_Print(MSG_OUT, "SCALE 0 tared");
        break;
    case PARAM_ADD:
        if (!scale_is_simulated() || !scale_sim_add_mg(evt.value))
        {
            Console_Print(MSG_ERR, "SCALE: ADD only works with the simulator");
            return;
        }
        Console_Print(MSG_OUT, "SCALE 0 SIM load %.3f g", scale_sim_load_mg() / 1000.0);
        break;
    case PARAM_VALUE:
    case PARAM_STATE:
        Console_Print(MSG_ERR, "SCALE: %s is read-only", evt.param == PARAM_VALUE ? "VALUE" : "STATE");
        break;
    default:
        Console_Print(MSG_ERR, "Usage: SET SCALE 0 TARE 1 | ADD <mg>");
        break;
    }
}

void machine_scale_handle(const Event &evt)
{
    if (evt.id != 0)
        return;
    switch (evt.type)
    {
    case EVT_GET:
        print_scale();
        break;
    case EVT_SET:
        handle_set(evt);
        break;
    default:
        Console_Print(MSG_ERR, "SCALE: command not supported");
        break;
    }
}

static bool scale_get(uint8_t id, ParamType param, int32_t *out)
{
    if (id != 0)
        return false;
    switch (param)
    {
    case PARAM_VALUE:
        *out = static_cast<int32_t>(lroundf(scale_net_g() * 1000.0f));
        return true;
    case PARAM_STATE:
        *out = scale_is_stable() ? 1 : 0;
        return true;
    default:
        return false;
    }
}

static const DomainOps SCALE_OPS = {machine_scale_handle, scale_get, nullptr};

const DomainOps *domain_scale_ops(void)
{
    return &SCALE_OPS;
}
