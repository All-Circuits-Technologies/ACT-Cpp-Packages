// SPDX-FileCopyrightText: 2026 Benoit Rolandeau <benoit.rolandeau@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_simple_led_trigger_config.cpp
 * @brief Unit tests of SimpleLedTriggerConfig.
 *
 * The LEDs sysfs folder cannot be relocated, so the configuration drives an LED whose folder does
 * not exist: firing is a no-op which always succeeds, while selecting the trigger fails.
 */

#include "act_linux_io/led/linux_led.hpp"
#include "act_linux_io/led/trigger/simple_led_trigger_config.hpp"
#include "act_test_common/recording_logger.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <string>

namespace act::linux_io
{
namespace
{

    /** @brief Name of an LED which no machine is expected to have */
    const std::string MISSING_LED_NAME{"act-linux-io-test-missing-led"};

    class SimpleLedTriggerConfigTest : public ::testing::Test
    {
      protected:
        [[nodiscard]] const act::logger::Logger &getLogger() const
        {
            return m_logger.logger();
        }

      private:
        act::tests::RecordingLogger m_logger;
    };

    TEST_F(SimpleLedTriggerConfigTest, FiringIsANoOpWhichSucceeds)
    {
        const SimpleLedTriggerConfig config("heartbeat");
        LinuxLed led(MISSING_LED_NAME, getLogger());

        EXPECT_TRUE(config.fireOnLed(led));
    }

    TEST_F(SimpleLedTriggerConfigTest, ApplyingFailsWhenTheLedIsMissing)
    {
        const SimpleLedTriggerConfig config(SimpleLedTriggerConfig::PANIC_TRIGGER_NAME);
        LinuxLed led(MISSING_LED_NAME, getLogger());

        EXPECT_FALSE(config.isLedAlreadyConfigured(led));
        EXPECT_FALSE(config.applyToLed(led));
        EXPECT_EQ(led.getTrigger(), std::nullopt);
    }

    TEST_F(SimpleLedTriggerConfigTest, PanicTriggerNameMatchesTheLinuxOne)
    {
        EXPECT_EQ(SimpleLedTriggerConfig::PANIC_TRIGGER_NAME, "panic");
    }

} // namespace
} // namespace act::linux_io
