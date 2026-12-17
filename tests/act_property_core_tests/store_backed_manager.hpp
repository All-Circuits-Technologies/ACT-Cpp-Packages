// SPDX-FileCopyrightText: 2026 Benoit Rolandeau <benoit.rolandeau@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file store_backed_manager.hpp
 * @brief Property manager base for the tests, working on a store owned by the test, and the
 *        fixture providing that store.
 *
 * The store outlives the managers built on it, so a test can build a second manager on the same
 * store to simulate the next start of an application.
 */

#pragma once

#include "recording_property_store.hpp"

#include "act_property_core/services/abs_property_manager.hpp"
#include "act_property_core/services/abs_property_store.hpp"

#include "act_test_common/recording_logger.hpp"

#include <gtest/gtest.h>

namespace act::property::test
{

/** @brief Manager reaching a store it does not own; derived classes declare the descriptors */
class StoreBackedManager : public AbsPropertyManager
{
  public:
    StoreBackedManager(const act::logger::Logger &logger, AbsPropertyStore &store)
        : AbsPropertyManager(logger),
          m_store(store)
    {
    }

    ~StoreBackedManager() override = default;

  protected:
    AbsPropertyStore &accessStore() override
    {
        return m_store;
    }

  private:
    AbsPropertyStore &m_store;
};

/** @brief Fixture owning a logger and a recording store */
class StoreBackedManagerTest : public ::testing::Test
{
  protected:
    [[nodiscard]] const act::logger::Logger &getLogger()
    {
        return m_logger.logger();
    }

    [[nodiscard]] RecordingPropertyStore &getStore()
    {
        return m_store;
    }

  private:
    act::tests::RecordingLogger m_logger;
    RecordingPropertyStore m_store;
};

} // namespace act::property::test
