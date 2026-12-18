# SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
#
# SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

# Cortex-M4 with its FPU and no OS, with the arm-none-eabi GCC found on the PATH.

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR cortex-m4)

set(CMAKE_C_COMPILER arm-none-eabi-gcc)
set(CMAKE_CXX_COMPILER arm-none-eabi-g++)

# Without a startup file, the check of the compiler cannot link a program
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# nano.specs is also for the compiler: newlib-nano has its own newlib.h
set(_act_target_flags "-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard")
string(APPEND _act_target_flags " --specs=nano.specs -ffunction-sections -fdata-sections")

set(CMAKE_C_FLAGS_INIT "${_act_target_flags}")
# __cxa_atexit needs a symbol of the startup files, and the destructors of the globals never run
set(CMAKE_CXX_FLAGS_INIT "${_act_target_flags} -fno-exceptions -fno-rtti -fno-use-cxa-atexit")
