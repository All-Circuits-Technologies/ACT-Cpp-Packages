// SPDX-FileCopyrightText: 2026 Benoit Rolandeau <benoit.rolandeau@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_property_core/services/abs_property_manager.hpp"

#include "act_property_core/properties/abs_registered_property.hpp"
#include "act_property_core/services/abs_property_store.hpp"

#include "act_logger/logger.hpp"

namespace act::property
{

namespace
{
    /** @brief Sub-logger category for a property manager */
    constexpr const char *LoggerCategory = "property";
} // namespace

AbsPropertyManager::AbsPropertyManager(const act::logger::Logger &parentLogger)
    : m_logger(LoggerCategory, parentLogger)
{
}

bool AbsPropertyManager::init()
{
    AbsPropertyStore &store = accessStore();
    if (!store.init())
    {
        m_logger.error("Failed to initialize the property store");
        return false;
    }

    for (AbsRegisteredProperty *property : m_properties)
    {
        if (!property->seedIntoStore())
        {
            m_logger.errorStream()
                << "Failed to seed property '" << property->getKey() << "' into the store";
            return false;
        }
    }

    return true;
}

void AbsPropertyManager::registerProperty(AbsRegisteredProperty &property)
{
    m_properties.push_back(&property);
}

void AbsPropertyManager::unregisterProperty(AbsRegisteredProperty &property)
{
    std::erase(m_properties, &property);
}

const act::logger::Logger &AbsPropertyManager::accessLogger() const
{
    return m_logger;
}

} // namespace act::property
