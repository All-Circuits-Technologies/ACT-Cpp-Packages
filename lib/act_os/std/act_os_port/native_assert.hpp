// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include <cassert> // IWYU pragma: export

/** @brief The assertion of the C library, which NDEBUG drops */
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage): an assertion gives the file and the line
#define ACT_OS_ASSERT(condition) assert(condition)
