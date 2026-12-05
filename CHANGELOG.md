# Changelog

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
