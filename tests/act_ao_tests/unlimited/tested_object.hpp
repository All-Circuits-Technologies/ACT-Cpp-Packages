// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_ao/active_object.hpp"

#include <cstddef>

namespace act::ao
{

/** @brief Whether the objects of test_active_object.cpp have the capacity it asks for */
constexpr bool IS_LIMITED = false;

/** @brief The objects of test_active_object.cpp: without a limit, whatever capacity it asks for */
template <typename TMsg, std::size_t /*CAPACITY*/>
using TestedObject = HeapActiveObject<TMsg>;

} // namespace act::ao
