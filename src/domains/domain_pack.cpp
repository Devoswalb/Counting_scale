#include "domain_pack.h"

#include "config/machine_config.h"
#include "modules/console/console.h"
#include "modules/packing/packing.h"
#include "modules/persistence/persistence.h"

using weigh::PackState;

static const char *const STATE_NAMES[] = {"IDLE", "WAIT_BAG", "EMPTY", "LOADED", "VERIFY"};
static const char *const VERDICT_NAMES[] = {"CONFORM", "MISSING", "EXTRA", "DOUBTFUL", "INVALID"};

static void print_pack(void)
{
    const weigh::PackCounter &c = packing_counter();
    const weigh::PackStats &s = c.stats();
    const PackConfig &cfg = machine_config_get()->pack;
    Console_Print(MSG_OUT, "PACK 0 %s package=%u target=%ld VERIFY=%u VBOOST=%u VSPAN=%u (now 1/%u)",
                  STATE_NAMES[static_cast<int>(c.state())], static_cast<unsigned>(c.package()),
                  static_cast<long>(c.target()), static_cast<unsigned>(cfg.verify_every),
                  static_cast<unsigned>(cfg.boost_every), static_cast<unsigned>(cfg.boost_span),
                  static_cast<unsigned>(c.verify_every_now()));
    Console_Print(MSG_OUT, "  closed=%u conform=%u missing=%u extra=%u doubtful=%u invalid=%u corrected=%u verified=%u mismatches=%u",
                  static_cast<unsigned>(s.packages), static_cast<unsigned>(s.conform), static_cast<unsigned>(s.missing),
                  static_cast<unsigned>(s.extra), static_cast<unsigned>(s.doubtful), static_cast<unsigned>(s.invalid),
                  static_cast<unsigned>(s.corrected), static_cast<unsigned>(s.verified),
                  static_cast<unsigned>(s.mismatches));
    if (c.has_last())
    {
        const weigh::Weighing &w = c.last();
        Console_Print(MSG_OUT, "  last %u/%u: %.2f g -> %ld pcs %s P=%.2f%% short=%.4f%% over=%.2f%%",
                      static_cast<unsigned>(w.package), static_cast<unsigned>(w.attempt), static_cast<double>(w.net_g),
                      static_cast<long>(w.result.k_hat), VERDICT_NAMES[static_cast<int>(w.result.verdict)],
                      w.result.p_k_hat * 100.0, w.result.p_short * 100.0, w.result.p_over * 100.0);
    }
    if (packing_lot_pending())
        Console_Print(MSG_OUT, "  lot pending: %u packages, proposed %04u%s. SET PACK 0 LOT <n> | -1",
                      static_cast<unsigned>(packing_lot_packages()), static_cast<unsigned>(packing_lot_entry()),
                      packing_lot_repeated() ? " (repeated)" : "");
}

static void set_verify(ParamType param, int32_t value)
{
    PackConfig &cfg = machine_config_edit()->pack;
    if (param == PARAM_VERIFY)
        cfg.verify_every = static_cast<uint16_t>(value);
    else if (param == PARAM_VBOOST)
        cfg.boost_every = static_cast<uint16_t>(value);
    else
        cfg.boost_span = static_cast<uint16_t>(value);
    machine_config_mark_dirty();
    packing_apply_config();
    print_pack();
}

static void handle_set(const Event &evt)
{
    switch (evt.param)
    {
    case PARAM_TARE:
        if (!packing_tare_bag())
            Console_Print(MSG_ERR, "PACK: tare the bag with counting started and no package on the tray");
        break;
    case PARAM_KREAL:
        if (!packing_submit(static_cast<uint16_t>(evt.value)))
            Console_Print(MSG_ERR, "PACK: no verification pending");
        break;
    case PARAM_LOT:
        if (!packing_lot_answer(evt.value))
            Console_Print(MSG_ERR, "PACK: no lot to save (stop a counting with packages first)");
        break;
    case PARAM_VERIFY:
    case PARAM_VBOOST:
    case PARAM_VSPAN:
        set_verify(evt.param, evt.value);
        break;
    case PARAM_STATE:
    case PARAM_COUNTER:
        Console_Print(MSG_ERR, "PACK: STATE and COUNT are read-only");
        break;
    default:
        Console_Print(MSG_ERR, "Usage: SET PACK 0 TARE 1 | KREAL <n> | LOT <n>|-1 | VERIFY <n> | VBOOST <n> | VSPAN <n>");
        break;
    }
}

void machine_pack_handle(const Event &evt)
{
    if (evt.id != 0)
        return;
    switch (evt.type)
    {
    case EVT_GET:
        print_pack();
        break;
    case EVT_SET:
        handle_set(evt);
        break;
    case EVT_START:
        if (packing_lot_pending())
            Console_Print(MSG_ERR, "PACK: answer the lot question first (SET PACK 0 LOT <n> | -1)");
        else if (!packing_start())
            Console_Print(MSG_ERR, "PACK: finish a sampling first (START SAMPLE 0 ... STOP SAMPLE 0)");
        break;
    case EVT_STOP:
        if (packing_counter().state() == PackState::IDLE)
            Console_Print(MSG_ERR, "PACK: not counting");
        else
        {
            packing_stop();
            print_pack();
        }
        break;
    case EVT_SAVE:
        machine_config_mark_dirty();
        machine_config_save();
        break;
    default:
        Console_Print(MSG_ERR, "PACK: command not supported");
        break;
    }
}

static bool pack_get(uint8_t id, ParamType param, int32_t *out)
{
    if (id != 0)
        return false;
    const PackConfig &cfg = machine_config_get()->pack;
    switch (param)
    {
    case PARAM_STATE:
        *out = static_cast<int32_t>(packing_counter().state());
        return true;
    case PARAM_COUNTER:
        *out = packing_counter().stats().packages;
        return true;
    case PARAM_VERIFY:
        *out = cfg.verify_every;
        return true;
    case PARAM_VBOOST:
        *out = cfg.boost_every;
        return true;
    case PARAM_VSPAN:
        *out = cfg.boost_span;
        return true;
    case PARAM_KREAL:
        *out = packing_entry();
        return true;
    case PARAM_LOT:
        *out = packing_lot_pending() ? packing_lot_entry() : -1;
        return true;
    default:
        return false;
    }
}

static const DomainOps PACK_OPS = {machine_pack_handle, pack_get, nullptr};

const DomainOps *domain_pack_ops(void)
{
    return &PACK_OPS;
}
