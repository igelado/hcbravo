// SPDX-License-Identifier: LGPL-2.1-only
//
// src/plugin/knob.cpp
// XPlane Plugin for HoneyComb Bravo Throttle Controller
//
// Copyright (C) 2005 Isaac Gelado


#include "knob.h"
#include "logger.h"
#include "state.h"

#include <XPLM/XPLMUtilities.h>

#include <algorithm>
#include <cmath>
#include <expected>

#undef max

namespace knob {

struct descriptor {
    const char * path;
    const char * desc;
    XPLMCommandRef commands::* cmd;
};

descriptor commands::descriptors[] = {
    { "HCBravo/ALT", "Autopilot Altitude Knob", &commands::sel_alt_ },
    { "HCBravo/VS", "Autopilot Vertical Speed Knob", &commands::sel_vs_ },
    { "HCBravo/HDG", "Autopilot Heading Knob", &commands::sel_hdg_ },
    { "HCBravo/CRS", "Autopilot Course Knob", &commands::sel_crs_ },
    { "HCBravo/IAS", "Autopilot Indicated Air Speed Knob", &commands::sel_ias_ },
};

struct factor {
    const float slow;
    const float fast;
};

// Upper bounds for the dials (ALT in feet, VS in feet per minute).
static constexpr float max_altitude = 100000.0f;
static constexpr float max_vertical_speed = 9900.0f;

static const factor factors[] = {
    { 100.0f, 1000.0f },    // ALT
    { 100.0f, 500.0f },     // VS
    { 1.0f, 10.0f },    // HDG
    { 1.0f, 10.0f },    // CRS
    { 1.0f, 5.0f }      // IAS
};

#if !defined(NDEBUG)
static const char * selector_name(selector value) noexcept {
    static constexpr const char * names[] = {"ALT", "VS", "HDG", "CRS", "IAS"};
    return names[static_cast<size_t>(value)];
}
#endif

static inline
float
normalize_heading(float value) noexcept
{
    value = std::fmod(value, 360.0f);
    value = std::round(value);
    if(value < 0.0f) value += 360.0f;
    if(value >= 360.0f) value -= 360.0f;
    return value;
}


int
commands::ap_knob_select(XPLMCommandRef cmd, [[maybe_unused]] XPLMCommandPhase phase, void * ref) noexcept
{
    commands * self = reinterpret_cast<commands *>(ref);

    selector next;
    if(cmd == self->sel_alt_) {
        next = selector::alt;
    }
    else if(cmd == self->sel_vs_) {
        next = selector::vs;
    }
    else if(cmd == self->sel_hdg_) {
        next = selector::hdg;
    }
    else if(cmd == self->sel_crs_) {
        next = selector::crs;
    }
    else if(cmd == self->sel_ias_) {
        next = selector::ias;
    }
    else { return 1; }
    if(next != self->active_) {
        self->active_ = next;
        self->last_cmd_ = {};
    }
#if !defined(NDEBUG)
    if(phase == xplm_CommandBegin && logger::diagnostics::enabled(logger::diagnostic_category::knobs))
        logger::debug() << "[Knob debug] Selected " << selector_name(self->active_);
#endif
    return 0;
}




template<selector Sel, commands::dir Dir>
static inline
float
get_update_value(bool fast) noexcept {
    auto index = static_cast<size_t>(Sel);
    float value = fast ? factors[index].fast : factors[index].slow;
    return value * static_cast<int>(Dir);
}


template<commands::dir Dir>
inline
int
commands::ap_knob_update(void * ref) noexcept
{
   commands * self = reinterpret_cast<commands *>(ref);
#if !defined(NDEBUG)
    logger::diagnostic_scope snapshot(logger::diagnostics::selected() & logger::diagnostic_bit(logger::diagnostic_category::datarefs));
#endif

    // No plane is slected
    if(!self->state_.active_plane()) {
#if !defined(NDEBUG)
        if(logger::diagnostics::enabled(logger::diagnostic_category::knobs)) logger::debug() << "[Knob debug] No active aircraft; command ignored";
#endif
        return 0;
    }
    auto plane = self->state_.active_plane().value(); 

    // The plane has no autopilot 
    if(!plane->autopilot()) {
#if !defined(NDEBUG)
        if(logger::diagnostics::enabled(logger::diagnostic_category::knobs)) logger::debug() << "[Knob debug] No autopilot; command ignored";
#endif
        return 0;
    }
    // The plance has no autopilot dials
    if(!plane->autopilot().value().dials()) {
#if !defined(NDEBUG)
        if(logger::diagnostics::enabled(logger::diagnostic_category::knobs)) logger::debug() << "[Knob debug] No autopilot dials; command ignored";
#endif
        return 0;
    }

    const auto & dials = plane->autopilot().value().dials().value();

    auto now = std::chrono::steady_clock::now();
    auto elapsed = now - self->last_cmd_;
    // We set 250ms as threshold for now
    bool fast = std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count() < 250;
    switch(self->active_) {
        case selector::alt:
            if(!dials.alt()) return 0;
            dials.alt().value().set(
                std::clamp(
                    dials.alt().value().get() + get_update_value<selector::alt, Dir>(fast),
                    0.0f, max_altitude
                )
            );
            break;

        case selector::vs:
            if(!dials.vs()) return 0;
            dials.vs().value().set(
                std::clamp(
                    dials.vs().value().get() + get_update_value<selector::vs, Dir>(fast),
                    -max_vertical_speed, max_vertical_speed
                )
            );
            break;
        case selector::hdg:
            if(!dials.heading()) return 0;
            dials.heading().value().set(
                normalize_heading(
                    dials.heading().value().get() + get_update_value<selector::hdg, Dir>(fast)
                )
            );
            break;
        case selector::crs:
            if(!dials.course()) return 0;
            dials.course().value().set(
                normalize_heading(
                    dials.course().value().get() + get_update_value<selector::crs, Dir>(fast)
                )
            );
            break;
        case selector::ias:
            if(!dials.ias()) return 0;
            dials.ias().value().set(
                std::max(
                0.0f,
                dials.ias().value().get() + 
                    ((dials.ias().value().unit() == profile::airspeed_unit::Knots) ?
                        get_update_value<selector::ias, Dir>(fast) : 
                        get_update_value<selector::ias, Dir>(fast) * 0.01f)
                )
            );
            break;
    }
    
    self->last_cmd_ = now;
#if !defined(NDEBUG)
    if(logger::diagnostics::enabled(logger::diagnostic_category::knobs)) {
        logger::debug() << "[Knob debug] Adjusted " << selector_name(self->active_)
                       << " direction=" << (Dir == dir::inc ? "increase" : "decrease") << " fast=" << fast;
    }
#endif
    return 0;
}

int
commands::ap_knob_up([[maybe_unused]] XPLMCommandRef cmd, XPLMCommandPhase phase, void * ref) noexcept
{
    if(phase != xplm_CommandEnd) return 0;
    return ap_knob_update<dir::inc>(ref);
}
 

int
commands::ap_knob_down([[maybe_unused]] XPLMCommandRef cmd, XPLMCommandPhase phase, void * ref) noexcept
{
    if(phase != xplm_CommandEnd) return 0;
    return ap_knob_update<dir::dec>(ref);
}



error::result_type<commands::ptr_type>
commands::init(const state::state & state) noexcept
{
    ptr_type ret(new commands(state));
    for(const auto & desc  : descriptors) {
        ret.get()->*desc.cmd = XPLMCreateCommand(desc.path, desc.desc);
        if(ret.get()->*desc.cmd == nullptr) {
            logger::info() << "Failed to register Selection Command";
            return std::unexpected(error::error::api_command);
        }
        XPLMRegisterCommandHandler(ret.get()->*desc.cmd, ap_knob_select, 1, reinterpret_cast<void *>(ret.get()));
    }
    ret->inc_ = XPLMCreateCommand("HCBravo/Inc", "Autopilot Knob Up");
    if(ret->inc_ == nullptr) {
        logger::info() << "Failed to register Inc Command";
        return std::unexpected(error::error::api_command);
    }
    ret->dec_ = XPLMCreateCommand("HCBravo/Dec", "Autopilot Knob Down");
    if(ret->dec_ == nullptr) {
        logger::info() << "Failed to register Dec Command";
        return std::unexpected(error::error::api_command);
    }

    XPLMRegisterCommandHandler(ret->inc_, ap_knob_up, 1, reinterpret_cast<void *>(ret.get()));
    XPLMRegisterCommandHandler(ret->dec_, ap_knob_down, 1, reinterpret_cast<void *>(ret.get()));
 
    return ret;
}

commands::~commands() noexcept {
    if(this->dec_ != nullptr) XPLMUnregisterCommandHandler(this->dec_, ap_knob_down, 1, this);
    if(this->inc_ != nullptr) XPLMUnregisterCommandHandler(this->inc_, ap_knob_up, 1, this);

    for(const auto & desc: descriptors) {
        if(this->*desc.cmd != nullptr) XPLMUnregisterCommandHandler(this->*desc.cmd, ap_knob_select, 1, this);
    }
}

} // namespace knob
