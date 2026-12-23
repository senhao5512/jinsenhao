// SPDX-License-Identifier: BSD-2-Clause-Patent
// Zero-kernel-dependency physical button & Power long-press shutdown state machine
// for OPPO Pad Mini (OPD2515). Shared between Opd2515Buttons.cpp and Gate C host tests.

#pragma once

#include <stdint.h>

namespace opd2515_buttons {

constexpr uint32_t kBtnPowerBit   = 1u << 0;
constexpr uint32_t kBtnVolUpBit   = 1u << 1;
constexpr uint32_t kBtnVolDownBit = 1u << 2;

constexpr uint32_t kDefaultPowerLongPressMs = 2500u;
constexpr uint32_t kMinPowerLongPressMs     = 1000u;
constexpr uint32_t kMaxPowerLongPressMs     = 6000u;

struct ButtonHoldState {
    uint32_t stableMask;
    bool     comboUsed;
    bool     longPressFired;
    bool     powerDownValid;
    uint64_t powerDownNs;
    uint32_t longPressMs;
};

struct ButtonStepResult {
    bool triggerVolUpDown;
    bool triggerVolUpUp;
    bool triggerVolDownDown;
    bool triggerVolDownUp;
    bool triggerBrightUp;
    bool triggerBrightDown;
    bool triggerPowerShortTap;
    bool powerPressedEdge;
    bool powerReleasedEdge;
};

inline uint32_t clampPowerLongPressMs(uint32_t ms) {
    if (ms == 0u) return 0u;
    if (ms < kMinPowerLongPressMs) return kMinPowerLongPressMs;
    if (ms > kMaxPowerLongPressMs) return kMaxPowerLongPressMs;
    return ms;
}

inline void initButtonHoldState(ButtonHoldState &s, uint32_t longPressMs = kDefaultPowerLongPressMs) {
    s.stableMask     = 0u;
    s.comboUsed      = false;
    s.longPressFired = false;
    s.powerDownValid = false;
    s.powerDownNs    = 0ULL;
    s.longPressMs    = clampPowerLongPressMs(longPressMs);
}

inline ButtonStepResult stepButtonTransition(ButtonHoldState &s,
                                             uint32_t prev,
                                             uint32_t now,
                                             uint64_t nowNs) {
    ButtonStepResult r = {};
    const uint32_t pressed  = now & ~prev;
    const uint32_t released = prev & ~now;
    const bool pwrHeld = (now & kBtnPowerBit) != 0u;

    s.stableMask = now;

    if (pressed & kBtnPowerBit) {
        s.comboUsed      = false;
        s.longPressFired = false;
        s.powerDownValid = true;
        s.powerDownNs    = nowNs;
        r.powerPressedEdge = true;
    }

    if (pressed & kBtnVolUpBit) {
        if (pwrHeld) {
            s.comboUsed = true;
            r.triggerBrightUp = true;
        } else {
            r.triggerVolUpDown = true;
        }
    }
    if (released & kBtnVolUpBit) {
        r.triggerVolUpUp = true;
    }

    if (pressed & kBtnVolDownBit) {
        if (pwrHeld) {
            s.comboUsed = true;
            r.triggerBrightDown = true;
        } else {
            r.triggerVolDownDown = true;
        }
    }
    if (released & kBtnVolDownBit) {
        r.triggerVolDownUp = true;
    }

    if (released & kBtnPowerBit) {
        r.powerReleasedEdge = true;
        s.powerDownValid = false;
        if (!s.comboUsed && !s.longPressFired) {
            r.triggerPowerShortTap = true;
        }
        s.comboUsed = false;
        s.longPressFired = false;
    }

    return r;
}

inline bool checkPowerLongPress(ButtonHoldState &s, uint64_t nowNs) {
    if ((s.stableMask & kBtnPowerBit) == 0u) return false;
    if (!s.powerDownValid || s.comboUsed || s.longPressFired) return false;
    if (s.longPressMs == 0u) return false;
    if (nowNs < s.powerDownNs) return false;

    const uint64_t thresholdNs = static_cast<uint64_t>(s.longPressMs) * 1000000ULL;
    if ((nowNs - s.powerDownNs) < thresholdNs) return false;

    s.longPressFired = true;
    s.comboUsed = true;
    return true;
}

inline uint32_t recommendedButtonPollMs(bool debouncing,
                                        bool powerHeld,
                                        bool lpmSleep,
                                        bool screenOff) {
    if (debouncing) return 15u;
    if (powerHeld)  return 25u;
    if (lpmSleep)   return 150u;
    if (screenOff)  return 30u;
    return 25u;
}

} // namespace opd2515_buttons
