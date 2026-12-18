// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

/**
 * @file kernel.hpp
 * @brief The headers of the kernel, with the paths of ESP-IDF
 */

#include "sdkconfig.h"

// The Amazon SMP kernel, which ESP-IDF can build instead, has another API
#if CONFIG_FREERTOS_SMP
#error "act_os runs on the FreeRTOS of ESP-IDF: turn CONFIG_FREERTOS_SMP off in sdkconfig"
#endif

#include "freertos/FreeRTOS.h" // IWYU pragma: export
#include "freertos/semphr.h"   // IWYU pragma: export
#include "freertos/task.h"     // IWYU pragma: export

// Where configMINIMAL_STACK_SIZE is, for each architecture
#include "freertos/FreeRTOSConfig_arch.h" // IWYU pragma: export
