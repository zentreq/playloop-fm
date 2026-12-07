# PlayLoop FM 1.3.1-dual6 — hardware-validated sequential BLE roles

7 December 2026 — I tested the extended dual6 candidate on my FM-1 with a stock Starrypad Mini and Logic Pro. The eleven changed source/test files in this branch match the Git blob hashes of the hardware-tested source archive exactly. The CI workflow and separate test/documentation files are added for public reproducibility.

## Configuration and scope

- One BLE master and one slave; GATT role 2 (both), retaining the server and adding the client and their handlers.
- USB BOTH / SYNC BT IN or BT OUT: peripheral role. BT GRID or BT DRUM: central role. These modes are mutually exclusive, not simultaneous.
- Sender timestamps for incoming BLE realtime; per-link clock state reset; serialized role teardown.
- Deferred GATT discovery/subscription, one bounded CCC retry on a silent link, receive diagnostics.
- USB realtime input isolated from BT IN and per-session F8/T counters.
- Starrypad-specific support remains on this fork; the upstream PR is separate.

## Physical hardware results — 27/27

| Group | Result |
| --- | --- |
| Initial Logic connection: cold boot, BLE link, playback at 120 BPM, F8/T, 100/140 BPM tracking and Play/Stop | 7/7 |
| Starrypad: switch without reboot, connection, note/velocity, GRID effects and DRUM sounds | 6/6 |
| Return to Logic: BOTH/BT IN, no reboot, reconnect, playback, F8/T, 100 BPM tracking and Play/Stop | 8/8 |
| Bluetooth reconnection: disconnect in BT IN, change to 90 BPM, reconnect, F8/T resume, 90 BPM and subsequent tempo changes | 6/6 |

The earlier reboot, discovery failure, silent pad connection and clock recovery issues did not recur in this test. Continuous playback without Logic cycle is stable; deliberate changes converge in approximately 1–3 s.

## Build evidence

Hardware-tested firmware: `playloop-bt-1.3.1-dual6.fwsc` (610286 bytes), identity FM-1_97010301. Image 308092 B; application RAM 49088 / 53248 B (4160 B free, requirement 4096 B); pool 380928 / 389120 B (8192 B free); RAM code 8708 / 32768 B. All prior simulator and new host tests passed in the original build.

Firmware SHA-256: `5520991e862225259e26d0026e6ae4937f3d973cf31981782f9df74e3b351c7a`.

The isolated upstream PR build had 4156 B free, but has not itself undergone the full physical test. The additional lifecycle changes were validated in the extended branch, not in isolation. Simultaneous roles, BT OUT physical testing, and extended endurance testing remain open. Audible loop transition irregularity also occurs over USB MIDI with Logic cycle enabled; I observed this behavior in the original firmware, and it remains a separate shared-clock/host-timing investigation, not a confirmed BLE regression.

## Reproduce

Run the branch's Pocket Grid dual6 workflow. It runs the actual extracted lifecycle/GATT/USB routing tests, BLE timestamp tests, controller tests and simulator regressions, then builds with pinned toolchain/SDK and upstream memory guards. Its artifact contains the firmware and source archive. Do not treat the public rebuild as physically tested until verified against the hardware-tested candidate.
