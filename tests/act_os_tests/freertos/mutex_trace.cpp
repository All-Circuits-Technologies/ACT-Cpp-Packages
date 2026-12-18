// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "FreeRTOS.h"

// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): incremented by the kernel
int deletedMutexesNb = 0;
