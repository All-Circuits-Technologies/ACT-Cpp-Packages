// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_foundation/pointer_callback.hpp"

namespace act::stream
{

/**
 * @brief A callable a stream can hold: called as const with a const T &, and that holds one pointer
 *        at most, see foundation::OnePointerCallable
 *
 * A stream keeps it in a foundation::PointerCallback. A delivery calls a copy on its own stack, so
 * a callback may destroy the subscription that holds it.
 */
template <typename TCallback, typename T>
concept StreamCallback = foundation::OnePointerCallable<TCallback, const T &>;

} // namespace act::stream
