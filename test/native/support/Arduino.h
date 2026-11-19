#pragma once

#include <stdint.h>
#include <string>

// Superficie mínima de GPIO, reloj y serial utilizada en las pruebas de PC.
constexpr uint8_t INPUT = 0;
constexpr uint8_t INPUT_PULLUP = 5;
constexpr uint8_t OUTPUT = 1;
constexpr uint8_t LOW = 0;
constexpr uint8_t HIGH = 1;

void pinMode(uint8_t pin, uint8_t mode);
void digitalWrite(uint8_t pin, uint8_t value);
int digitalRead(uint8_t pin);
uint32_t analogReadMilliVolts(uint8_t pin);
bool ledcAttach(uint8_t pin, uint32_t freq, uint8_t resolution);
bool ledcWrite(uint8_t pin, uint32_t duty);
unsigned long millis();

class FakeSerial
{
public:
    void begin(unsigned long) {}
    size_t setTxBufferSize(size_t size) { return size; }
    int available() const;
    int read();
    void write(char value);
    void print(const char *text);
    void println(const char *text);
    void inject(const std::string &text);
    void reset();
    const std::string &output() const { return sent; }

private:
    std::string received;
    std::string sent;
    size_t read_index = 0;
};

extern FakeSerial Serial;
