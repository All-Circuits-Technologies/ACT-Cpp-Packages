# SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
#
# SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

# =============================================================================
# Test app of act_os_espidf, for the dual-core ESP32
# =============================================================================
# An ESP-IDF project, which idf.py builds. It runs act_os, act_ao, act_stream and act_timer on both
# cores, prints one line per check, then makes the mistakes that must assert, one per boot.
#
#   idf.py set-target esp32 && idf.py build
#   ./run_in_qemu.sh       # Or flash it: idf.py flash monitor
# =============================================================================

cmake_minimum_required(VERSION 3.22)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# Only the components that the app needs, and theirs
idf_build_set_property(MINIMAL_BUILD ON)

project(act_os_espidf_tests)
