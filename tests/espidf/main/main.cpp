// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file main.cpp
 * @brief Runs the checks at the first boot, then the mistakes, one per boot
 */

#include "checks.hpp"
#include "harness.hpp"

#include "esp_system.h"
#include "freertos/FreeRTOS.h"

#include <format>

extern "C" void app_main()
{
    act::espidf_tests::Print(
        std::format("act_os_espidf_tests: boot, reset reason {}, {} cores, tick {} Hz",
                    static_cast<int>(esp_reset_reason()),
                    configNUMBER_OF_CORES,
                    configTICK_RATE_HZ));
    if (act::espidf_tests::StartBoot())
    {
        act::espidf_tests::CheckOs();
        act::espidf_tests::CheckLibs();
    }
    act::espidf_tests::RunMistakes();
}
