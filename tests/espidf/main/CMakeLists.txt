# SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
#
# SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

# The checks, which get the libraries from the component act
idf_component_register(
    SRCS harness.cpp main.cpp mistakes.cpp test_libs.cpp test_os.cpp
    REQUIRES act esp_system esp_timer freertos
)

# The mistakes record their assertion before the reboot that it causes
target_link_options(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=__assert_func")
