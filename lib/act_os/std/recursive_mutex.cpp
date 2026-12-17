// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_os/recursive_mutex.hpp"

namespace act::os
{

void RecursiveMutex::lock()
{
    m_native.lock();
}

void RecursiveMutex::unlock()
{
    m_native.unlock();
}

} // namespace act::os
