// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_os/mutex.hpp"

namespace act::os
{

void Mutex::lock()
{
    m_native.lock();
}

bool Mutex::try_lock()
{
    return m_native.try_lock();
}

void Mutex::unlock()
{
    m_native.unlock();
}

} // namespace act::os
