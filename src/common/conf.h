// SPDX-License-Identifier: LGPL-2.1-only
//
// src/common/conf.h
// XPlane Plugin for HoneyComb Bravo Throttle Controller
//
// Copyright (C) 2005 Isaac Gelado

#ifndef CONF_H_
#define CONF_H_

#include "logger.h"

#include <yaml-cpp/yaml.h>

#include <concepts>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <expected>
#include <string>
#include <type_traits>
#include <vector>

namespace conf {

// Validates profile structure and values without resolving simulator DataRefs.
std::expected<void, std::string> validate_file(const std::string & path);
std::expected<void, std::string> validate_path(const std::filesystem::path & path);
template<typename Path>
    requires std::same_as<std::remove_cvref_t<Path>, std::filesystem::path>
inline std::expected<void, std::string> validate_file(const Path & path) {
    return validate_path(path);
}

class key {
protected:
    std::string key_;
    bool invert_;
    std::optional<int> index_;
    std::vector<std::string> values_;

    inline
    key(std::string && key, bool invert, std::optional<int> index,
            std::vector<std::string> && values) noexcept :
        key_(key),
        invert_(invert),
        index_(index),
        values_(std::move(values))
    {}

public:
    static 
    std::expected<key, int>
    build(const YAML::Node & node);

    key(key && other) noexcept = default;

    key &
    operator=(key && other) noexcept = default;

    inline
    const std::string &
    path() const noexcept { return this->key_; }

    inline
    bool
    inverted() const noexcept { return this->invert_; }

    inline
    const std::optional<int> &
    index() const noexcept { return this->index_; }

    inline
    const std::vector<std::string> &
    values() const noexcept { return this->values_; }
};

class value {
protected:
    std::vector<key> keys_;

    inline
    value(std::vector<key> && keys) noexcept :
        keys_(std::move(keys))
    {}

public:
    static
    std::expected<value, int>
    build(const YAML::Node & node);

    inline
    const std::vector<key> &
    keys() const noexcept { return keys_; }

    inline
    bool
    empty() const noexcept { return this->keys_.empty(); }
};

class airspeed {
protected:
    key is_mach_;
    conf::value value_;

    inline
    airspeed(key && is_mach, conf::value && value) noexcept :
        is_mach_(std::move(is_mach)),
        value_(std::move(value))
    {}
public:

    static
    std::expected<airspeed, int>
    build(const YAML::Node & node);

    inline
    const key &
    is_mach() const noexcept { return this->is_mach_; }

    inline
    const conf::value &
    value() const noexcept { return this->value_; }

};

class autopilot_dial {
protected:
    std::optional<airspeed> ias_;
    std::optional<value> course_;
    std::optional<value> heading_;
    std::optional<value> vs_;
    std::optional<value> alt_;

    inline
    autopilot_dial(
        std::optional<airspeed> && ias,
        std::optional<value> && course,
        std::optional<value> && heading,
        std::optional<value> && vs,
        std::optional<value> && alt
    ) noexcept :
        ias_(std::move(ias)),
        course_(std::move(course)),
        heading_(std::move(heading)),
        vs_(std::move(vs)),
        alt_(std::move(alt))
    {}

public:
    static
    std::expected<autopilot_dial, int>
    build(const YAML::Node & node);

    inline
    const std::optional<airspeed> &
    ias() const { return this->ias_; }

    inline
    const std::optional<value> &
    course() const { return this->course_; }

    inline
    const std::optional<value> &
    heading() const { return this->heading_; }

    inline
    const std::optional<value> &
    vs() const { return this->vs_; }

    inline
    const std::optional<value> &
    alt() const { return this->alt_; }
};

class autopilot_mode {
protected:
    std::optional<value> hdg_;
    std::optional<value> nav_;
    std::optional<value> apr_;
    std::optional<value> rev_;
    std::optional<value> alt_;
    std::optional<value> vs_;
    std::optional<value> ias_;
    value ap_;

    inline
    autopilot_mode(
        std::optional<value> && hdg,
        std::optional<value> && nav,
        std::optional<value> && apr,
        std::optional<value> && rev,
        std::optional<value> && alt,
        std::optional<value> && vs,
        std::optional<value> && ias,
        value && ap
    ) noexcept :
        hdg_(std::move(hdg)),
        nav_(std::move(nav)),
        apr_(std::move(apr)),
        rev_(std::move(rev)),
        alt_(std::move(alt)),
        vs_(std::move(vs)),
        ias_(std::move(ias)),
        ap_(std::move(ap))
    {}
public:

    static
    std::expected<autopilot_mode, int>
    build(const YAML::Node & node);

    inline
    const std::optional<value> &
    hdg() const { return this->hdg_; }

    inline
    const std::optional<value> &
    nav() const { return this->nav_; }

    inline
    const std::optional<value> &
    apr() const { return this->apr_; }

    inline
    const std::optional<value> &
    rev() const { return this->rev_; }

    inline
    const std::optional<value> &
    alt() const { return this->alt_; }

    inline
    const std::optional<value> &
    vs() const { return this->vs_; }

    inline
    const std::optional<value> &
    ias() const { return this->ias_; }

    inline
    const value &
    ap() const { return this->ap_; }
};

class autopilot {
protected:
    autopilot_mode mode_;
    std::optional<autopilot_dial> dials_;

    inline
    autopilot(autopilot_mode && mode, std::optional<autopilot_dial> && dials) noexcept :
        mode_(std::move(mode)),
        dials_(std::move(dials))
    {}
public:

    static
    std::expected<autopilot, int>
    build(const YAML::Node & node);

    inline
    const autopilot_mode &
    mode() const noexcept { return this->mode_; }

    inline
    const std::optional<autopilot_dial> &
    dials() const noexcept { return this->dials_; }
};

class gear_signals {
protected:
    value safe_;
    value unsafe_;

    inline
    gear_signals(value && safe, value && unsafe) :
        safe_(std::move(safe)),
        unsafe_(std::move(unsafe))
    {}
public:

    static
    std::expected<gear_signals, int>
    build(const YAML::Node & node);

    inline
    const value &
    safe() const { return this->safe_; }

    inline
    const value &
    unsafe() const { return this->unsafe_; }
};

class gear {
protected:
    gear_signals left_;
    gear_signals nose_;
    gear_signals right_;

    inline
    gear(gear_signals && left, gear_signals && nose, gear_signals && right) :
        left_(std::move(left)),
        nose_(std::move(nose)),
        right_(std::move(right))
    {}
public:

    static
    std::expected<gear, int>
    build(const YAML::Node & node);

    inline
    const gear_signals &
    left() const { return this->left_; }

    inline
    const gear_signals &
    nose() const { return this->nose_; }

    inline
    const gear_signals &
    right() const { return this->right_; }
};

class system {
protected:
    value volts_;
    std::optional<conf::gear> gear_;

    inline
    system(value && volts, std::optional<conf::gear> && gear) :
        volts_(std::move(volts)),
        gear_(std::move(gear))
    {}
public:

    static
    std::expected<system, int>
    build(const YAML::Node & node);

    inline
    const value &
    volts() const { return this->volts_; }

    inline
    const std::optional<conf::gear> &
    gear() const { return this->gear_; }
};

class annunciator {
protected:
    std::optional<value> master_warn_;
    std::optional<value> eng_fire_;
    std::optional<value> oil_low_;
    std::optional<value> fuel_low_;
    std::optional<value> anti_ice_;
    std::optional<value> starter_;
    std::optional<value> apu_;
    std::optional<value> master_caution_;
    std::optional<value> vacuum_low_;
    std::optional<value> hydro_low_;
    std::optional<value> aux_fuel_;
    std::optional<value> parking_brake_;
    std::optional<value> volt_low_;
    std::optional<value> door_open_;

    inline
    annunciator(
        std::optional<value> && master_warn,
        std::optional<value> && eng_fire,
        std::optional<value> && oil_low,
        std::optional<value> && fuel_low,
        std::optional<value> && anti_ice,
        std::optional<value> && starter,
        std::optional<value> && apu,
        std::optional<value> && master_caution,
        std::optional<value> && vacuum_low,
        std::optional<value> && hydro_low,
        std::optional<value> && aux_fuel,
        std::optional<value> && parking_brake,
        std::optional<value> && volt_low,
        std::optional<value> && door_open
    ) noexcept :
        master_warn_(std::move(master_warn)),
        eng_fire_(std::move(eng_fire)),
        oil_low_(std::move(oil_low)),
        fuel_low_(std::move(fuel_low)),
        anti_ice_(std::move(anti_ice)),
        starter_(std::move(starter)),
        apu_(std::move(apu)),
        master_caution_(std::move(master_caution)),
        vacuum_low_(std::move(vacuum_low)),
        hydro_low_(std::move(hydro_low)),
        aux_fuel_(std::move(aux_fuel)),
        parking_brake_(std::move(parking_brake)),
        volt_low_(std::move(volt_low)),
        door_open_(std::move(door_open))
    {}
public:

    static
    std::expected<annunciator, int>
    build(const YAML::Node & node);

    inline
    const std::optional<value> &
    master_warn() const { return this->master_warn_; }

    inline
    const std::optional<value> &
    eng_fire() const { return this->eng_fire_; }

    inline
    const std::optional<value> &
    oil_low() const { return this->oil_low_; }

    inline
    const std::optional<value> &
    fuel_low() const { return this->fuel_low_; }

    inline
    const std::optional<value> &
    anti_ice() const { return this->anti_ice_; }

    inline
    const std::optional<value> &
    starter() const { return this->starter_; }

    inline
    const std::optional<value> &
    apu() const { return this->apu_; }

    inline
    const std::optional<value> &
    master_caution() const { return this->master_caution_; }

    inline
    const std::optional<value> &
    vacuum_low() const { return this->vacuum_low_; }

    inline
    const std::optional<value> &
    hydro_low() const { return this->hydro_low_; }

    inline
    const std::optional<value> &
    aux_fuel() const { return this->aux_fuel_; }

    inline
    const std::optional<value> &
    parking_brake() const { return this->parking_brake_; }

    inline
    const std::optional<value> &
    volt_low() const { return this->volt_low_; }

    inline
    const std::optional<value> &
    door_open() const { return this->door_open_; }
};

class configuration {
protected:
    std::string name_;
    std::vector<std::string> aircrafts_;
    std::vector<std::string> models_;
    conf::system system_;
    std::optional<conf::autopilot> autopilot_;
    std::optional<conf::annunciator> annunciator_;

    inline
    configuration(
        std::string && name,
        std::vector<std::string> && aircrafts,
        std::vector<std::string> && models,
        conf::system && system,
        std::optional<conf::autopilot> && autopilot,
        std::optional<conf::annunciator> && annunciator
    ) noexcept :
        name_(std::move(name)),
        aircrafts_(std::move(aircrafts)),
        models_(std::move(models)),
        system_(std::move(system)),
        autopilot_(std::move(autopilot)),
        annunciator_(std::move(annunciator))
    {}
public:

    static
    std::expected<configuration, int>
    read(const std::string & path, YAML::Node * document = nullptr);

    static
    std::expected<configuration, int>
    read_file(const std::filesystem::path & path, YAML::Node * document = nullptr);

    static constexpr std::uintmax_t max_file_size = 1024 * 1024;

    inline
    const std::string &
    name() const noexcept { return this->name_; }

    inline
    const std::vector<std::string> &
    aircrafts() const noexcept { return this->aircrafts_; }

    inline
    const std::vector<std::string> &
    models() const noexcept { return this->models_; }

    inline
    const conf::system &
    system() const noexcept { return this->system_; }

    inline
    const std::optional<conf::autopilot> &
    autopilot() const noexcept { return this->autopilot_; }

    inline
    const std::optional<conf::annunciator> &
    annunciator() const noexcept { return this->annunciator_; }
};

} // namespace conf

#endif
