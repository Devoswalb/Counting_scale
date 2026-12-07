#include "domain_bulk.h"

#include "config/machine_config.h"
#include "modules/bulk/bulk_mode.h"
#include "modules/console/console.h"
#include "modules/persistence/persistence.h"

using weigh::BulkState;

static const char *const STATE_NAMES[] = {"IDLE", "WAIT_TARE", "WAIT_SAMPLE", "COUNTING"};

static void print_bulk(void)
{
    const weigh::BulkCounter &c = bulk_counter();
    const BulkConfig &cfg = machine_config_get()->bulk;
    Console_Print(MSG_OUT, "BULK 0 %s PIECES=%u CV=%u (%.1f%%) NOISE=%u mg TARGET=%lu",
                  STATE_NAMES[static_cast<int>(c.state())], static_cast<unsigned>(bulk_entry()),
                  static_cast<unsigned>(cfg.cv_permil), cfg.cv_permil / 10.0, static_cast<unsigned>(cfg.noise_mg),
                  static_cast<unsigned long>(cfg.target));
    if (c.state() != BulkState::COUNTING)
        return;
    Console_Print(MSG_OUT, "  sample %u pcs (%u enlargements), %.4f g each +-%.2f%%, can grow to %ld",
                  static_cast<unsigned>(c.sample_pieces()), static_cast<unsigned>(c.enlargements()), c.piece_g(),
                  c.piece_rel_error() * 196.0, static_cast<long>(c.enlarge_limit()));
    const weigh::BulkEstimate &e = c.estimate();
    if (e.valid)
        Console_Print(MSG_OUT, "  last %.2f g -> %ld +-%ld pcs (95%%), P(exact)=%.2f%%", static_cast<double>(e.net_g),
                      static_cast<long>(e.k_hat), static_cast<long>(e.margin), e.p_k_hat * 100.0);
    else
        Console_Print(MSG_OUT, "  last %.2f g: no estimate (empty tray or over capacity)", static_cast<double>(e.net_g));
}

static void take_sample(uint16_t n)
{
    switch (bulk_take_sample(n))
    {
    case BulkTake::OK:
        break;
    case BulkTake::NOT_STABLE:
        Console_Print(MSG_ERR, "BULK: reading not stable yet, try again");
        break;
    case BulkTake::TOO_LIGHT:
        Console_Print(MSG_ERR, "BULK: pieces lighter than the scale noise (NOISE): use more pieces or a finer scale");
        break;
    default:
        Console_Print(MSG_ERR, "BULK: bad sample");
        break;
    }
}

static void handle_set(const Event &evt)
{
    BulkConfig &cfg = machine_config_edit()->bulk;
    switch (evt.param)
    {
    case PARAM_TARE:
        if (!bulk_tare())
            Console_Print(MSG_ERR, "BULK: tare only right after START BULK 0");
        return;
    case PARAM_PIECES:
        cfg.sample_pieces = static_cast<uint16_t>(evt.value);
        machine_config_mark_dirty();
        bulk_set_entry(cfg.sample_pieces);
        if (bulk_counter().state() == BulkState::WAIT_SAMPLE)
            take_sample(cfg.sample_pieces);
        else
            print_bulk();
        return;
    case PARAM_CV:
        cfg.cv_permil = static_cast<uint16_t>(evt.value);
        break;
    case PARAM_NOISE:
        cfg.noise_mg = static_cast<uint16_t>(evt.value);
        break;
    case PARAM_TARGET:
        cfg.target = static_cast<uint32_t>(evt.value);
        break;
    case PARAM_STATE:
    case PARAM_VALUE:
    case PARAM_COUNTER:
        Console_Print(MSG_ERR, "BULK: STATE, VALUE and COUNT are read-only");
        return;
    default:
        Console_Print(MSG_ERR, "Usage: SET BULK 0 TARE 1 | PIECES <n> | TARGET <n> | CV <n> | NOISE <mg>");
        return;
    }
    machine_config_mark_dirty();
    bulk_apply_config();
    print_bulk();
}

void machine_bulk_handle(const Event &evt)
{
    if (evt.id != 0)
        return;
    switch (evt.type)
    {
    case EVT_GET:
        print_bulk();
        break;
    case EVT_SET:
        handle_set(evt);
        break;
    case EVT_START:
        if (!bulk_start())
            Console_Print(MSG_ERR, "BULK: a sampling is in progress (STOP SAMPLE 0 or cancel it first)");
        break;
    case EVT_STOP:
        if (bulk_counter().state() == BulkState::IDLE)
            Console_Print(MSG_ERR, "BULK: not counting");
        else
            bulk_stop();
        break;
    case EVT_SAVE:
        machine_config_mark_dirty();
        machine_config_save();
        break;
    default:
        Console_Print(MSG_ERR, "BULK: command not supported");
        break;
    }
}

static bool bulk_get(uint8_t id, ParamType param, int32_t *out)
{
    if (id != 0)
        return false;
    const BulkConfig &cfg = machine_config_get()->bulk;
    const weigh::BulkCounter &c = bulk_counter();
    switch (param)
    {
    case PARAM_STATE:
        *out = static_cast<int32_t>(c.state());
        return true;
    case PARAM_VALUE:
        *out = c.state() == BulkState::COUNTING && c.estimate().valid ? c.estimate().k_hat : 0;
        return true;
    case PARAM_COUNTER:
        *out = c.sample_pieces();
        return true;
    case PARAM_TARGET:
        *out = static_cast<int32_t>(cfg.target);
        return true;
    case PARAM_PIECES:
        *out = bulk_entry();
        return true;
    case PARAM_CV:
        *out = cfg.cv_permil;
        return true;
    case PARAM_NOISE:
        *out = cfg.noise_mg;
        return true;
    default:
        return false;
    }
}

static const DomainOps BULK_OPS = {machine_bulk_handle, bulk_get, nullptr};

const DomainOps *domain_bulk_ops(void)
{
    return &BULK_OPS;
}
