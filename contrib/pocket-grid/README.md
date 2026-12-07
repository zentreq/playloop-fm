# Pocket Grid / Wireless Grid — PlayLoop 1.3.1-usb8

My experimental FM-1 firmware is based on upstream PlayLoop 1.3.1 commit `18b2dbe3faebbac81ca046ade7a5a805dde8ebc8`. I ported my USB7 integration from 1.2.1 while preserving upstream's new track mixer, song autosave, mute/solo semantics and storage changes. No change to the stock controller firmware, bootloader or partition layout. The official firmware remains upstream.

## Hardware evidence (2026-12-06)

I tested a stock Donner Starrypad Mini on my FM-1. With USB1, I connected the pad directly without a hub and confirmed that GRID and DRUM worked. With USB4, the FM-1 could not discover the pad. I could see STARRYPAD MINI in macOS MIDI Studio; USB5 selected it and entered MIDI discovery, then retried and rebooted. USB6 restored client initialization, but I still encountered a GATT discovery timeout. A retained SDK assertion showed a heap high-water mark of 6,936 bytes and zero failed allocations.

USB7 changed the SDK from zero master/one slave to one master/zero slave, and the GATT role to client-only. I successfully established wireless pad control with this build. My testing validates the combined USB7 integration, not each change in isolation. See my initial hardware report for the 1.3.1 port below.

## Features and use

- USB GRID/DRUM: bounded root enumeration recovery, 50 ms reset plus progressively longer recovery (100–1600 ms), at most five silent-root attempts. Original Felucca BSP backport attribution in firmware/bsp/NOTICE.
- BT GRID/DRUM: GLO twice -> Setup -> knob 2, select BT DRUM or BT GRID; SYNC OFF for initial test. Power on the pad, leave USB disconnected, disconnect other Bluetooth hosts. Automatic scan of known controller names, including exact STARRYPAD MINI even if the advertisement omits the service UUID. Require discovered MIDI characteristic before routing input. Notes 36–51 and pressure on channel 10. Four central drum pads; GRID punch-in effects require playing audio. Bottom corners toggle modes. USB stays in BOTH, not USB host. One central link: BT clock and pad control cannot be simultaneous.
- Discovery diagnostics r/n/m/p = reports/fresh devices/MIDI-tagged devices/pad candidates. Stop after failed initial GATT discovery; retained SDK fatal diagnostic on next BT entry. No retry loop after failure. Exit to BOTH to stop and deliberately reselect only once if troubleshooting.
- Managed Pocket Grid v2 only: capability announcement gates outgoing USB CC LED feedback, white steps, dark playhead, synchronized FX animations. This does not control LEDs on the stock pad. BLE sends no pad LED messages. Reactive LEDs remain physically unvalidated.
- No stock pad erase/write, private SysEx or flash operations.

## Build and validate

The Pocket Grid USB8 workflow builds the actual source on this branch, runs USB host tests, BLE discovery/packet policy tests with simulated radio callbacks, SDK configuration checks, application simulator and upstream mixer/song regressions, then builds an installable BLE FWSC using the upstream memory/linker checks. The workflow publishes a candidate artifact with SHA256SUMS and source archive. Do not treat build success as RF or audio validation. Verify package SHA, use a known compatible updater/recovery package and keep USB7 fallback. 1.3.1 package version differs from 1.2.1; do not bypass updater checks.

Acceptance on hardware: normal USB BOTH; wired DRUM/GRID; BT DRUM/GRID; pad disconnect releases FX; reconnection; track MIX pan/level/drive/reverb; library load/save and restart; mute tap/solo hold; simultaneous USB audio; extended playback without dropouts. Record precise results before claiming support upstream.

## References

- [PlayLoop](https://github.com/PerplexOn/playloop-fm), original project and GPL-3.0-only app.
- [Hortator GATT initialization](https://github.com/DeadActive/hortator/blob/44c9ad4aa57bebf63f412bd552e57143c30b4065/firmware/src/ble/ble_central.c), client initialization and host scheduling reference.
- [Felucca BSP recovery](https://github.com/hugelton/felucca-bsp/commit/503f5099fcae6de4220f931a5a9701c782622990), MPL-2.0, Kerem Kilic.
- [Open SMC-PAD](https://github.com/fedepaj/open-smc-pad) and [Pocket Pad](https://github.com/zentreq/pocket-pad), controller mapping, LED and BLE research.
- [midi-to-keys](https://github.com/djfrodo/midi-to-keys), [bt-obs-controller](https://github.com/marcusmcb/bt-obs-controller), stock controller mapping and OS-level BLE MIDI examples.
- [ECHOFIELD](https://github.com/Philip-Bos/echofield-fm1), [fm1-base](https://github.com/charlesvestal/fm1-base), bidirectional synchronization and connection architecture references, not code migration.

The separate fix/ble-central branch contains only the core SDK allocation and GATT initialization changes against upstream 1.3.1. The fix/usb-host branch contains only the USB recovery backport. The complete integration is feature/wireless-grid.

## USB8 RAM headroom correction

My initial port compiled, but the upstream safety check refused packaging: 3,968 B free, below the required 4,096 B (128 B short). I reduced the foreground flash programmer's static buffer from 256 B to 32 B because it writes at most 32 B per call, deriving the unchanged chunk boundary from `sizeof`. The target build confirmed a saving of 224 B and 4,192 B remaining headroom. The 4,096 B threshold, mixer, audio buffers, Bluetooth heap and flash layout remain unchanged. I added a host test of the actual foreground flash loop with a mocked NOR writer over every offset within a flash page, varied lengths, sector boundaries and errors. The test passed. Dedicated physical flash and extended wireless tests remain pending.

## USB8 initial hardware report

2026-12-06: the USB8 candidate built successfully (run [47699792553](https://github.com/zentreq/playloop-fm/actions/runs/47699792553)); target RAM used 49,056 B of 53,248 B, leaving 4,192 B, above the unchanged 4,096 B safety threshold. Artifact 16009280113 contains the 610,286-byte FWSC with identity FM-1_97010301. My limited testing of USB8 after installation showed no bugs. I have not yet completed per-feature acceptance tests or a long-duration stability assessment. USB7 remains my earlier hardware-confirmed wireless-control baseline. I have not separately hardware-tested the focused upstream BLE fix, which is a subset of the working integration.

## Dual-role validation candidate

Following PerplexOn's review of PR #1, I restored the upstream GATT server alongside the central client and configured one master plus one slave link. This test branch preserves my working USB8 branch as a fallback. The focused PR carries only the two BLE source changes. The test candidate includes the existing pad modes so I can check actual wireless pad control, then leave pad mode and test the original FM-1 peripheral role with a host. I have not yet performed either hardware test on the dual-role build. The original memory checks remain mandatory; no candidate is published if they fail. Sequential role tests do not imply simultaneous connections are supported.

## Dual6 validated sequential-role baseline

See [DUAL6-VALIDATION.md](DUAL6-VALIDATION.md) for the latest hardware acceptance results, limitations, and reproducible build.
