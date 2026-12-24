// SPDX-License-Identifier: LGPL-2.1-only
//
// src/plugin/led.h
// XPlane Plugin for HoneyComb Bravo Throttle Controller
//
// Copyright (C) 2005 Isaac Gelado

#ifndef LED_H_
#define LED_H_

#include <XPLM/XPLMUtilities.h>

#include <optional>
#include <chrono>
#include <iomanip>
#include <tuple>

#include <cstdint>
#include <cstring>

#include <hidapi.h>

#include "logger.h"

namespace state {
class state;
}

namespace led {

static const size_t LED_NR_BANKS = 4;
static const size_t LED_NR_BITS = 8;
using led_id = std::tuple<uint8_t, uint8_t>;

class led_mask {
    uint8_t banks_[LED_NR_BANKS];
    friend class led_state;
public:
    inline
    led_mask() noexcept {
        ::memset(banks_, 0, sizeof(banks_));
    }

    inline
    void update(const led_id & id, bool value) noexcept {
        if(value == true) {
            banks_[std::get<0>(id)] |= (1 << std::get<1>(id));
        }
    }

    inline
    void update(const led_id & id, const std::optional<bool> & value) noexcept {
        if(value.has_value()) update(id, value.value());
    }

    std::string describe() const {
        std::ostringstream output;
        output << std::hex << std::setfill('0');
        for(size_t n = 0; n < LED_NR_BANKS; ++n) {
            if(n != 0) output << ' ';
            output << std::setw(2) << static_cast<unsigned int>(banks_[n]);
        }
        return output.str();
    }
};

class led_state {
protected:
    #pragma pack(push, 1)
    struct hid_data {
        uint8_t id_;
        uint8_t banks_[LED_NR_BANKS];
        uint8_t reserved_[64 - LED_NR_BANKS];
    };
    #pragma pack(pop)

    using buffer_type = uint8_t[sizeof(hid_data)];

    union {
        hid_data   state_;
        buffer_type  buffer_;
    } u;
    hid_device_ * hid_;
    bool synchronized_ = false;
    unsigned int consecutive_failures_ = 0;
    std::chrono::steady_clock::time_point next_probe_ {};
    std::chrono::steady_clock::time_point next_retry_ {};

    friend class state::state;
public:
    // Consecutive failed writes after which the device is considered gone.
    static constexpr unsigned int max_consecutive_failures = 3;
    // Delay before retrying a failed write (adjustable for tests).
    static inline std::chrono::steady_clock::duration retry_interval = std::chrono::seconds(5);

    // While steady, resend the unchanged report this often so an unplugged
    // device is noticed through the normal write-failure path.
    static inline std::chrono::steady_clock::duration probe_interval = std::chrono::seconds(5);

    // Adopt a freshly opened handle and force the next update to resend.
    void attach(hid_device_ * hid) noexcept;
    void detach() noexcept;
    inline bool connection_lost() const noexcept {
        return consecutive_failures_ >= max_consecutive_failures;
    }

    led_state() noexcept;
    led_state(led_state &&) noexcept;

#if !defined(NDEBUG)
    void dump_state() const noexcept;

    inline
    bool
    get_led(const led_id & id) const noexcept {
        return (u.state_.banks_[std::get<0>(id)] & (static_cast<uint8_t>(1) << std::get<1>(id))) != 0;
    }
#endif

    void update(const led_mask & mask);
    void turn_off();

};

// Upper button bar LEDs
static constexpr led_id LED_AP_HDG = { uint8_t{0}, uint8_t{0} };
static constexpr led_id LED_AP_NAV = { uint8_t{0}, uint8_t{1} };
static constexpr led_id LED_AP_APR = { uint8_t{0}, uint8_t{2} };
static constexpr led_id LED_AP_REV = { uint8_t{0}, uint8_t{3} };
static constexpr led_id LED_AP_ALT = { uint8_t{0}, uint8_t{4} };
static constexpr led_id LED_AP_VS =  { uint8_t{0}, uint8_t{5} };
static constexpr led_id LED_AP_IAS = { uint8_t{0}, uint8_t{6} };

static constexpr led_id LED_AP =     { uint8_t{0}, uint8_t{7} };

// Landing Gear LEDs
static constexpr led_id LED_LDG_L_GREEN = { uint8_t{1}, uint8_t{0} };
static constexpr led_id LED_LDG_L_RED =   { uint8_t{1}, uint8_t{1} };
static constexpr led_id LED_LDG_N_GREEN = { uint8_t{1}, uint8_t{2} };
static constexpr led_id LED_LDG_N_RED =   { uint8_t{1}, uint8_t{3} };
static constexpr led_id LED_LDG_R_GREEN = { uint8_t{1}, uint8_t{4} };
static constexpr led_id LED_LDG_R_RED =   { uint8_t{1}, uint8_t{5} };

// Status LEDs
static constexpr led_id LED_ANC_MSTR_WARN = { uint8_t{1}, uint8_t{6} };
static constexpr led_id LED_ANC_ENG_FIRE  = { uint8_t{1}, uint8_t{7} };
static constexpr led_id LED_ANC_OIL       = { uint8_t{2}, uint8_t{0} };
static constexpr led_id LED_ANC_FUEL      = { uint8_t{2}, uint8_t{1} };
static constexpr led_id LED_ANC_ANTI_ICE  = { uint8_t{2}, uint8_t{2} };
static constexpr led_id LED_ANC_STARTER   = { uint8_t{2}, uint8_t{3} };
static constexpr led_id LED_ANC_APU       = { uint8_t{2}, uint8_t{4} };
static constexpr led_id LED_ANC_MSTR_CTN  = { uint8_t{2}, uint8_t{5} };
static constexpr led_id LED_ANC_VACUUM    = { uint8_t{2}, uint8_t{6} };
static constexpr led_id LED_ANC_HYD       = { uint8_t{2}, uint8_t{7} };
static constexpr led_id LED_ANC_AUX_FUEL  = { uint8_t{3}, uint8_t{0} };
static constexpr led_id LED_ANC_PRK_BRK   = { uint8_t{3}, uint8_t{1} };
static constexpr led_id LED_ANC_VOLTS     = { uint8_t{3}, uint8_t{2} };
static constexpr led_id LED_ANC_DOOR      = { uint8_t{3}, uint8_t{3} };



} // namespace led

#endif
