#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
#
# SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

# Run the built test app in the QEMU of Espressif, both cores, until its summary line, and fail
# unless every check and every mistake passed. The app reboots after each mistake, which QEMU
# follows.
#
#   ./run_in_qemu.sh [timeout in seconds, 900 by default]

set -eu

cd "$(dirname "$0")"

if ! command -v idf.py >/dev/null; then
    echo "run_in_qemu.sh: no idf.py, source the export.sh of ESP-IDF first" >&2
    exit 1
fi

timeout_s=${1:-900}
log=build/qemu.log
summary='^act_os_espidf_tests: [0-9]+ passed, [0-9]+ failed'

# The checks and the mistakes of the app: a count below means that some did not run
expected_passed=40

# QEMU runs until it is stopped: in a session of its own, to stop it with idf.py
setsid idf.py qemu </dev/null >"$log" 2>&1 &
qemu_session=$!
trap 'kill -- "-$qemu_session" 2>/dev/null || true' EXIT

end=$((SECONDS + timeout_s))
until grep -aqE "$summary" "$log"; do
    if ((SECONDS >= end)) || ! kill -0 "$qemu_session" 2>/dev/null; then
        cat "$log"
        echo "run_in_qemu.sh: no summary line after ${timeout_s} s" >&2
        exit 1
    fi
    sleep 2
done

if ! grep -aqE "^act_os_espidf_tests: ${expected_passed} passed, 0 failed" "$log"; then
    cat "$log"
    echo "run_in_qemu.sh: ${expected_passed} passed and 0 failed expected" >&2
    exit 1
fi
grep -aE "^(PASS|FAIL) |$summary" "$log"
