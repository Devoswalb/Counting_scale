#include "semantic_validator.h"
#include "core/model/event_types.h"
#include "domain_capabilities.h"
#include "core/model/bitmask.h"
#include "core/model/domain_types.h"
#include "core/model/param_types.h"
#include "core/model/response_types.h"

Response validate_semantics(Event *ev)
{
    if (!ev)
        return {RESP_ERR_EVENT, "Event error"};

    const DomainCapabilities *caps =
        get_domain_capabilities(ev->domain);

    if (!caps)
        return {RESP_ERR_COMMAND, "Domain error"};

    // HELP y FACTORY valen para cualquier dominio y no llevan parámetro; qué
    // dominios tienen configuración que restablecer lo decide domain_factory.
    if (ev->type == EVT_HELP || ev->type == EVT_FACTORY)
        return {RESP_OK, ""};

    // 1️⃣ Validar comando permitido
    if (!(caps->supported_cmds_mask & BIT32(ev->type)))
        return {RESP_ERR_COMMAND, "Command error sem"};

    // 2️⃣ Validar parámetro (si existe)
    if (ev->param < PARAM_COUNT)
    {
        if (ev->param != 0) // 0 significa "no param" en tu diseño actual
        {
            if (!(caps->supported_params_mask & BIT64(ev->param)))
                return {RESP_ERR_COMMAND, "Param error"};
        }
    }

    // validar rangos de parametro
    if (ev->param != PARAM_UNKNOW)
    {
        if (!(caps->supported_params_mask & BIT64(ev->param)))
            return {RESP_ERR_COMMAND, "Value out of range"};

        // Un GET no lleva valor (siempre 0): solo se comprueba el rango al escribir.
        // Los parámetros sin rango (textos) los valida su dominio.
        const ParamRange &range = caps->param_ranges[ev->param];
        if (ev->type != EVT_GET && range.has_range)
        {
            if (ev->value < range.min || ev->value > range.max)
                return {RESP_ERR_COMMAND, "Param value error"};
        }
    }

    // validar rangos de dominio


    if (ev->id < caps->id_range.min || ev->id > caps->id_range.max)
        return {RESP_ERR_COMMAND, "Domain ID range error"};


    return {RESP_OK, ""};
}