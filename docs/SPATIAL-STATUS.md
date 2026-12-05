# Spatial implementation and verification status

Fixed and head-tracked rendering are implemented with explicit modes, bounded
output, stale fallback and repeatable build/package instructions. A prepared
source-PC listener has now confirmed a front sound stayed in the room during
head turns. This is a bounded perceptual check, not a calibrated spatial-audio
qualification. The remaining limits below are part of the handoff.

| Requirement | Current evidence | Remaining work |
|---|---|---|
| Actual binaural renderer | OpenAL Soft HRTF is explicitly enabled; panning-only fallback is refused. Fixed, turned/stale, surround, bypass, gain/invalid-input tests pass. | Longer program-material evaluation; generic front/back ambiguity persists for the source listener. |
| Continuous audio | Identical impulse output for 1/128/480/1024/4096-frame blocks, no callback starvation. Real 7.1-loopback → XM5 route ran with no queue discards/underruns in bounded tests. | Longer clock-drift and interference tests; one startup capture discontinuity is reported. |
| Fixed listening | User heard the quiet FL/center/FR/rear-L/rear-R probe. | User said rear sounded like front; no claim of reliable rear externalization. |
| Real pose → audio | After coordinate correction and explicit manual recovery, a 24-second front-source route received 554 fresh reports, zero rejects/discards/underruns and one startup capture discontinuity. Listener followed forward/left/right/forward instructions and confirmed the sound stayed in the room. Earlier 534-report run separately exercised stale fallback. | No instrumented physical-axis calibration, stationary-drift measurement or latency qualification. |
| Mode controls | Settings window opens stopped with distinct CABLE Input and XM5 destination. Start, live bypass and Stop exercised through UI; head mode and pipe recenter exercised with the prepared listener. User then requested an active head-tracked music session, started through the UI. | Music evaluation is listener feedback, not an automated perceptual metric. |
| Source safety/defaults | No default-output mutation or audio service/kernel replacement. Gain −18 dB, available OpenAL limiter, finite checks/clamps, bounded queues and clear stale status. | Full safety is not proved; no hearing calibration, security audit or broad hardware validation. |
| Recovery | Separate exact-target inspect/apply/restore tool; never invoked automatically. Source sensor initially recovered to raw HID, later returned to the failing sensor INF, and manual reapplication succeeded without reboot. | Cause and persistence unverified. Explicit restore command remains untested; recurrence does not prove physical sensor failure. |
| Automated validation | All eight local CTest suites pass; WPF publish and portable fixtures pass. Clean Windows CI passed native/tests/installer, WPF, kernel/INF jobs for implementation commit 3118b419fa3c176b16f1ab62268f85778994c461 (run 47495383385). | No HLK or broad hardware qualification. |
| Distribution | Portable archive integrity verified, including pinned OpenAL runtime/source and notices. UI helper checked against corrected native build before music session. | Installation on another PC remains untested. Earlier archives remain unchanged. |

Raw source-machine counters and sensor identity backup are kept under ignored
`build/spatial-evidence/`, not committed or shipped. No audio was recorded.
The earlier tracking-only release/package does not contain this renderer.

## Coordinate-boundary correction

The 0.5.1 development code supersedes the 0.5.0 package for head mode. An audit
against Android's HID protocol found the borrowed OpenTrack remap was being used
in the full-quaternion audio path. The corrected boundary keeps Android's
right-handed head basis, inverts reference-to-head input before recentering,
and distinguishes nodding about X from tilting about Y. Telemetry becomes
`xm5.pose.v2` with an explicit orientation-convention label.

106 pose checks now include arbitrary initial tilts and non-commuting recenter
sequences. All eight local suites pass. Invalid external renderer poses now
fall back and recover on later valid input. The subsequent prepared listening
test used this corrected convention, not the old 0.5.0 code.

## Listening result and current session

On 2026-12-05 the listener answered "Heard it; stayed in the room" after the
bounded front-source head-turn check. No audio was recorded. The full result is
limited to that listener, source PC and test; front/rear ambiguity from the fixed
probe is unresolved. Long-term drift, pitch/roll accuracy and Bluetooth motion
latency are not established by this response.

The user then requested that future listening checks enable the effect and use
their songs, rather than generated tones. Head mode was enabled in the spatial
UI and Windows playback explicitly switched to CABLE Input for this requested
session. The renderer itself still never changes the default, and fresh installs
do not enable routing automatically. To return to direct playback, select
Headphones (WH-1000XM5) in Windows and stop the route. Closing the spatial window
stops its helper but does not restore Windows' playback-device selection.

In the later song comparison, the listener reported less detail and weaker bass
with spatial filtering, and confirmed both returned in matched-gain bypass. The
session was therefore left in bypass. Tonal transparency in spatial mode is not
established; the bounded room-anchoring result above does not imply music fidelity.
The main app was translated to English, visually checked and republished.

## Music, volume and response follow-up (0.5.4)

The source PC's virtual input was muted at 0% while the XM5 output remained
unmuted; the earlier route ignored pre-volume loopback master state. Applying
endpoint dB gain/mute after the FIFO fixed this: the listener confirmed both
Windows volume controls and XM5 gestures work again. Read failures fail closed.

Offline measurements found the original HRTF attenuated centered 40–80 Hz signals
by about 7–9 dB versus bypass. The optional bass-preserving crossover retains the
tested 40–80 Hz signals within 0.25 dB across 32/48/96 kHz, including opposite-phase
stereo. Tests also check variable-block timing and bounded output. The listener
confirmed "Bass is close to bypass now" with the new option enabled.

The previous report-dependent pose filter was stacked with renderer smoothing.
Removing it, using 10 ms fresh-pose slew and lowering queue targets to 10+10 ms
improved the listener's center response: "Noticeably less delayed." There is no
instrumented motion-latency result or claim that Bluetooth delay was eliminated.
Latest live UI showed fresh head tracking, bass preservation enabled and zero
discarded frames/underruns. The improved head mode remains active by request.
