# Spatial implementation and verification status

The goal is **not complete**. Implementation is progressing toward both fixed
and real head-tracked listening, including user-facing modes, safe fallback and
repeatable build/package instructions. Do not equate generic HRTF output or
passing tests with successful world-anchored listening.

| Requirement | Current evidence | Remaining work |
|---|---|---|
| Actual binaural renderer | OpenAL Soft HRTF is explicitly enabled; panning-only fallback is refused. Fixed, turned/stale, surround, bypass, gain/invalid-input tests pass. | Longer program-material evaluation; generic front/back ambiguity persists for the source listener. |
| Continuous audio | Identical impulse output for 1/128/480/1024/4096-frame blocks, no callback starvation. Real 7.1-loopback → XM5 route ran with no queue discards/underruns in bounded tests. | Longer clock-drift and interference tests; one startup capture discontinuity is reported. |
| Fixed listening | User heard the quiet FL/center/FR/rear-L/rear-R probe. | User said rear sounded like front; no claim of reliable rear externalization. |
| Real pose → audio | After manual target-specific inbox-driver recovery, 534 accepted real reports during active quiet audio; fresh pose used by the HRTF route, then stale/fixed fallback after playback ended. | Known physical movement/reference test; user missed the latest head-listening test. Inspect calibration/drift before claiming correct axes/room anchoring. |
| Mode controls | Settings window visibly opens stopped with CABLE Input and XM5 destination. Start, live bypass and Stop were exercised through UI; queue counters stayed healthy. | Exercise head/recenter controls with a prepared listener and live source. |
| Source safety/defaults | No default-output mutation or audio service/kernel replacement. Gain −18 dB, available OpenAL limiter, finite checks/clamps, bounded queues and clear stale status. | Full safety is not proved; no hearing calibration, security audit or broad hardware validation. |
| Recovery | Separate exact-target inspect/apply/restore tool. Normal UI/installer never invokes it. Source sensor moved from Code 10 sensor INF to healthy raw HID collection. | A real restore/reapply cycle remains untested; document recovery risks. |
| Automated validation | All eight CTest suites pass locally; WPF build/publish and portable fixtures pass. | Remote CI after publishing this renderer commit. |
| Distribution | Source and dependency notices/build scripts updated; corresponding OpenAL source retained. | Verify the new spatial-enabled archive and its runtime UI path. Do not replace earlier releases silently. |

Raw source-machine counters and sensor identity backup are kept under ignored
`build/spatial-evidence/`, not committed or shipped. No audio was recorded.
The earlier tracking-only release/package does not contain this renderer.

Next experiment: with an attentive listener facing forward, recenter, verify
raw yaw/pitch/roll sign against deliberate movements, compare fixed vs head mode
on a steady virtual-front source, and record whether the apparent sound remains
in the room. Keep processing off/direct after testing unless explicitly requested.
