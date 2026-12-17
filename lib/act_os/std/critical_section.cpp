// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_os/critical_section.hpp"

namespace act::os
{

void CriticalSection::lock()
{
    m_native.mutex.lock();
}

void CriticalSection::unlock()
{
    m_native.mutex.unlock();
}

} // namespace act::os
