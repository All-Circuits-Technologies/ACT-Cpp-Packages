// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_os/clock.hpp"

#include "esp_timer.h"

namespace act::os
{

// One counter for both cores, started before the constructors of the globals. It can be read in an
// interrupt
Clock::time_point Clock::now() noexcept
{
    return time_point(duration(esp_timer_get_time()));
}

} // namespace act::os
