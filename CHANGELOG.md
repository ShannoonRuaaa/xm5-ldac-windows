# Changelog

## 0.5.4 — development package

* Honor virtual-input master volume/mute after the output queue. Fail closed on
  unreadable volume state; mute/zero takes effect without fading queued input.
  The listener confirmed Windows controls and XM5 gestures both work again.
* Add optional music bass preservation: a 200 Hz fourth-order crossover sends
  low frequencies through a delayed stereo/downmix path and higher frequencies
  through HRTF. Enabled in the UI; CLI opt-in is --preserve-bass. Tests at
  32/48/96 kHz retain 40–80 Hz energy within 0.25 dB of bypass for the tested
  one-sided, mono and opposite-phase signals. Listener confirmed bass close to bypass.
* Remove stacked report-dependent pose smoothing; use 10 ms fresh-pose slew,
  50 ms fallback slew and ~10 ms input/output queue targets. Listener confirmed
  noticeably less delayed center movement; Bluetooth delay still remains.

## 0.5.3 — development package

* Translate the main settings controls, tooltips, status messages, About and FAQ
  into English. Spatial and tracking windows already use English.
* Record the listener's music comparison: full spatial filtering sounded muffled
  with weaker bass; matched-gain bypass restored both. No DSP/EQ fix is claimed.

## 0.5.2 — development package

* Record the prepared source-PC head-turn test: listener confirmed the front sound
  stayed in the room; 554 fresh reports, zero rejected reports, queue discards or
  output underruns. Preserve the reported fixed front/rear ambiguity and limits.
* Document recurrence of the Windows sensor binding failure and successful manual
  reapplication; do not claim recovery persists across reconnects/reboots.
* Include the validation scope with the portable package. No runtime code changes.

## 0.5.1 — development package

* Correct the Android reference-to-head input conversion and audio coordinate
  basis; test arbitrary initial tilts and non-commuting recenter sequences.
  Telemetry is `xm5.pose.v2` to identify the changed convention.
* Reject invalid external quaternions at the renderer boundary without poisoning
  future valid audio. Add read-only descriptor range diagnostics.

## 0.5.0 — development package

* Add OpenAL Soft HRTF rendering, explicit WASAPI surround-loopback to headphones,
  fixed/head/bypass modes, safe gain, stale-pose fallback and a spatial control UI.
* Add variable-block impulse, speaker/ear-direction and output-safety regressions.
* Preserve source-vector length in world-to-listener transforms.
* Add a separate manual, exact-target inbox sensor recovery/restore tool. Source
  PC recovery enabled real raw reports and a bounded HRTF/LDAC coexistence run.
* Keep direct LDAC as default. Perceptual head anchoring/calibration remains
  unverified; generic HRTF rear/front ambiguity was reported in the fixed probe.

## 0.4.0 — unreleased

* Add selected MIT Sony Head Tracker readers, quaternion math and filtering with
  pinned source attribution and upstream tests.
* Add an optional user-mode monitor, start/stop/recenter control, loopback pose
  output, invalid/stale-pose handling and world-to-listener source transforms.
* Keep audio processing and the LDAC driver/service unchanged. This is not an
  HRTF renderer; live tracking is blocked on the source PC's Windows sensor node.

## 0.3.1 — 2026-12-04

* Adapt upstream driver binding to Sony WH-1000XM5 A2DP/AVRCP hardware IDs.
* Suspend idle media even when a Windows endpoint stays open; allow one integer
  LSB of mixer dither. Retain existing resume warm-up and its onset limitations.
* Apply LDAC quality/ABR changes in place to preserve RTP sequence and timestamp
  continuity. User confirmed live quality switching works on the source PC.
* Add actual libldac adaptive-profile and continuity regressions, destination
  profile detection, package verification and read-only compatibility reporting.
* Add portable WDK build, transferable installer, detailed safety/recovery guide
  and CI. Preserve upstream history, Apache-2.0 licensing and third-party notices.

Kernel INF remains 0.3.0.0. Release is test-signed development software, not a
Microsoft-qualified product. Second-PC installation remains untested.
