#pragma once
#include <cstdint>
#include <cstddef>
#include <array>
#include <Arduino.h>

class ComPin {
public:
    virtual ~ComPin() = default;
    virtual void drive_low() = 0;
    virtual void release() = 0;
    virtual bool is_high() const = 0;
};

enum ComStage { comBegin, comData };

struct Clock {
    virtual ~Clock() = default;
    virtual std::uint32_t now_us() const = 0;
    virtual void delay_us(std::uint32_t duration) const = 0;
};

struct Pulse {
    bool high;
    std::uint32_t duration_us;
};

struct Capture {
    std::array<Pulse, 128> pulses{};
    std::size_t count = 0;
};

// Abstract source of captures: the real RMT hardware or a test fake
struct CaptureSource {
    virtual ~CaptureSource() = default;
    virtual bool setup(int gpio) = 0;
    virtual bool start() = 0;
    virtual bool try_take(Capture& out) = 0;
    virtual bool take(Capture& out, std::uint32_t timeout_ms) = 0;
    virtual bool is_handshake_valid(const Capture& cap);
};
