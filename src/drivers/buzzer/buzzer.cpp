#include "buzzer.h"
#include <Arduino.h>

// Secuencia de notas sin bloquear: buzzer_play / buzzer_chime la cargan y
// buzzer_tick la avanza (encendido, pausa, siguiente nota...).

#define BUZZER_MAX_NOTES 4
#define BUZZER_GAP_MS 50   // pausa entre repeticiones de buzzer_play
#define BUZZER_LEGATO_MS 15 // pausa corta entre las notas de buzzer_chime

// Nota de buzzer_ok: La6 (1760 Hz) y su quinta, Mi7 (2640 Hz), en la zona
// donde el piezo suena fuerte.
#define BUZZER_OK_LOW 1760
#define BUZZER_OK_MS 80

struct Note
{
    uint16_t freq;
    uint16_t duration;
};

static uint8_t _pin;

static Note _notes[BUZZER_MAX_NOTES];
static uint8_t _note_count = 0;
static uint8_t _note_index = 0;
static uint16_t _gap_ms = BUZZER_GAP_MS;

static uint32_t _phase_start = 0;   // inicio de la fase actual
static uint32_t _phase_length = 0;  // duración de la fase actual
static uint8_t  _state = 0; // 0=idle, 1=on, 2=off_wait

void buzzer_init(uint8_t pin)
{
    _pin = pin;
    pinMode(_pin, OUTPUT);
}

static void start_note(void)
{
    tone(_pin, _notes[_note_index].freq);
    _state = 1;
    _phase_start = millis();
    _phase_length = _notes[_note_index].duration;
}

void buzzer_play(uint16_t freq, uint16_t duration, uint8_t repeat)
{
    if (repeat == 0)
        return;
    if (repeat > BUZZER_MAX_NOTES)
        repeat = BUZZER_MAX_NOTES;
    for (uint8_t i = 0; i < repeat; i++)
        _notes[i] = {freq, duration};
    _note_count = repeat;
    _note_index = 0;
    _gap_ms = BUZZER_GAP_MS;
    start_note();
}

void buzzer_chime(uint16_t first, uint16_t second, uint16_t duration)
{
    _notes[0] = {first, duration};
    _notes[1] = {second, static_cast<uint16_t>(duration * 2)};
    _note_count = 2;
    _note_index = 0;
    _gap_ms = BUZZER_LEGATO_MS;
    start_note();
}

void buzzer_ok(void)
{
    buzzer_chime(BUZZER_OK_LOW, BUZZER_OK_LOW * 3 / 2, BUZZER_OK_MS);
}

void buzzer_off(void)
{
    buzzer_chime(BUZZER_OK_LOW * 3 / 2, BUZZER_OK_LOW, BUZZER_OK_MS);
}

bool buzzer_busy(void)
{
    return _state != 0;
}

void buzzer_tick(void)
{
    if (_state == 0)
        return;

    // Resta sin signo: correcta aunque millis() dé la vuelta (cada ~49 días).
    if (millis() - _phase_start < _phase_length)
        return;

    switch (_state)
    {
        case 1: // estaba sonando → apagar
            noTone(_pin);
            _note_index++;

            if (_note_index >= _note_count)
            {
                _state = 0;
                return;
            }

            _state = 2;
            _phase_start = millis();
            _phase_length = _gap_ms;
            break;

        case 2: // pausa → siguiente nota
            start_note();
            break;
    }
}
