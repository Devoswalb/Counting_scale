#include "hx711_protocol.h"

int32_t hx711_sign_extend(uint32_t raw24)
{
    raw24 &= 0xFFFFFFu;
    if (raw24 & 0x800000u)
        return static_cast<int32_t>(raw24 | 0xFF000000u);
    return static_cast<int32_t>(raw24);
}

int32_t hx711_shift_in(const Hx711Io &io, Hx711Gain gain)
{
    // Tiempos del datasheet: SCK en alto y en bajo al menos 0,2 µs; el dato es
    // válido 0,1 µs después del flanco de subida. 1 µs da margen de sobra.
    uint32_t raw = 0;
    const uint8_t pulses = static_cast<uint8_t>(gain);
    for (uint8_t i = 0; i < pulses; i++)
    {
        io.set_sck(true);
        if (io.wait_us)
            io.wait_us(1);
        if (i < 24)
            raw = (raw << 1) | (io.read_dout() ? 1u : 0u);
        io.set_sck(false);
        if (io.wait_us)
            io.wait_us(1);
    }
    return hx711_sign_extend(raw);
}

bool hx711_read_checked(const Hx711Io &io, Hx711Gain gain, int32_t *value)
{
    *value = hx711_shift_in(io, gain);
    return io.read_dout();
}
