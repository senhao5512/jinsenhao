// SPDX-License-Identifier: BSD-2-Clause-Patent
#include <cassert>
#include <cstdio>

#include "../board/opd2515/package/Opd2515ButtonsProto.h"

using namespace opd2515_buttons;

static constexpr uint64_t kMs = 1000000ULL;

int main() {
    // 1. Short tap (< 2500 ms) triggers power short-tap on release and never long-press shutdown
    {
        ButtonHoldState s = {};
        initButtonHoldState(s);
        assert(s.longPressMs == kDefaultPowerLongPressMs);

        auto r0 = stepButtonTransition(s, 0u, kBtnPowerBit, 100ULL * kMs);
        assert(r0.powerPressedEdge && !r0.triggerPowerShortTap);
        assert(!checkPowerLongPress(s, 100ULL * kMs));
        assert(!checkPowerLongPress(s, 2599ULL * kMs)); // 2499 ms

        auto r1 = stepButtonTransition(s, kBtnPowerBit, 0u, 2599ULL * kMs);
        assert(r1.powerReleasedEdge && r1.triggerPowerShortTap);
        assert(!checkPowerLongPress(s, 5000ULL * kMs));
    }

    // 2. Long press (>= 2500 ms) fires shutdown exactly once and suppresses release short-tap
    {
        ButtonHoldState s = {};
        initButtonHoldState(s);

        (void)stepButtonTransition(s, 0u, kBtnPowerBit, 1000ULL * kMs);
        assert(!checkPowerLongPress(s, 3499ULL * kMs));
        assert(checkPowerLongPress(s, 3500ULL * kMs));
        // Idempotent: must NOT re-fire on subsequent poll ticks while still held
        assert(!checkPowerLongPress(s, 3525ULL * kMs));
        assert(!checkPowerLongPress(s, 5000ULL * kMs));

        // Releasing after long-press must NOT toggle screen lock
        auto rel = stepButtonTransition(s, kBtnPowerBit, 0u, 5200ULL * kMs);
        assert(rel.powerReleasedEdge && !rel.triggerPowerShortTap);

        // Next fresh short press works normally again
        (void)stepButtonTransition(s, 0u, kBtnPowerBit, 6000ULL * kMs);
        auto rel2 = stepButtonTransition(s, kBtnPowerBit, 0u, 6120ULL * kMs);
        assert(rel2.triggerPowerShortTap);
    }

    // 3. Power + VolUp / VolDown brightness combo cancels long-press shutdown for the entire hold
    {
        ButtonHoldState s = {};
        initButtonHoldState(s);

        (void)stepButtonTransition(s, 0u, kBtnPowerBit, 100ULL * kMs);
        auto c1 = stepButtonTransition(s, kBtnPowerBit, kBtnPowerBit | kBtnVolUpBit, 300ULL * kMs);
        assert(c1.triggerBrightUp && !c1.triggerVolUpDown);
        auto c2 = stepButtonTransition(s, kBtnPowerBit | kBtnVolUpBit, kBtnPowerBit, 500ULL * kMs);
        assert(c2.triggerVolUpUp);

        // Even if Power remains held past 2500 ms after the combo, shutdown must NOT fire
        assert(!checkPowerLongPress(s, 4000ULL * kMs));
        auto rel = stepButtonTransition(s, kBtnPowerBit, 0u, 4100ULL * kMs);
        assert(!rel.triggerPowerShortTap);

        // Same for Power + VolDown
        (void)stepButtonTransition(s, 0u, kBtnPowerBit, 5000ULL * kMs);
        auto d1 = stepButtonTransition(s, kBtnPowerBit, kBtnPowerBit | kBtnVolDownBit, 5200ULL * kMs);
        assert(d1.triggerBrightDown && !d1.triggerVolDownDown);
        (void)stepButtonTransition(s, kBtnPowerBit | kBtnVolDownBit, kBtnPowerBit, 5400ULL * kMs);
        assert(!checkPowerLongPress(s, 9000ULL * kMs));
        auto relD = stepButtonTransition(s, kBtnPowerBit, 0u, 9100ULL * kMs);
        assert(!relD.triggerPowerShortTap);
    }

    // 4. Disable (0) and bounds clamping [1000..6000 ms]
    {
        assert(clampPowerLongPressMs(0u) == 0u);
        assert(clampPowerLongPressMs(200u) == kMinPowerLongPressMs);
        assert(clampPowerLongPressMs(12000u) == kMaxPowerLongPressMs);
        assert(clampPowerLongPressMs(3000u) == 3000u);

        ButtonHoldState s = {};
        initButtonHoldState(s, 0u);
        (void)stepButtonTransition(s, 0u, kBtnPowerBit, 10ULL * kMs);
        assert(!checkPowerLongPress(s, 10000ULL * kMs));

        initButtonHoldState(s, 1200u);
        (void)stepButtonTransition(s, 0u, kBtnPowerBit, 100ULL * kMs);
        assert(!checkPowerLongPress(s, 1299ULL * kMs));
        assert(checkPowerLongPress(s, 1300ULL * kMs));
    }

    // 5. Clock wrap/backwards safety & poll interval accuracy while powerHeld during LPM/screenOff
    {
        ButtonHoldState s = {};
        initButtonHoldState(s);
        (void)stepButtonTransition(s, 0u, kBtnPowerBit, 1000ULL * kMs);
        assert(!checkPowerLongPress(s, 500ULL * kMs));

        assert(recommendedButtonPollMs(true, true, true, true) == 15u);
        assert(recommendedButtonPollMs(false, true, true, true) == 25u);
        assert(recommendedButtonPollMs(false, false, true, true) == 150u);
        assert(recommendedButtonPollMs(false, false, false, true) == 30u);
        assert(recommendedButtonPollMs(false, false, false, false) == 25u);
    }

    std::puts("PASS: buttons_host_test (short-tap, 2500ms long-press shutdown, combo cancel, bounds, LPM poll ASan+UBSan)");
    return 0;
}
