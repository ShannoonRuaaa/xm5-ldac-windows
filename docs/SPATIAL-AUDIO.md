# Fixed and head-tracked binaural audio

The optional `xm5-spatial` user-mode route captures **playback-endpoint loopback**,
renders mono virtual speakers through OpenAL Soft's HRTF engine, and sends stereo
PCM to an explicitly selected headphone endpoint (including the LDAC endpoint).
It does not capture a microphone, replace the kernel/service, or change Windows'
default device. No route starts automatically. This is our generic binaural
renderer, not Sony 360 Reality Audio decoding or Sony ear personalization.

## Modes and setup

Open **LDAC A2DP → Spatial audio**. Select a distinct virtual playback input
(such as VB-CABLE's CABLE Input) and the XM5 headphones destination. Choose:

* **Fixed virtual speakers:** virtual front/surround channels stay fixed relative
  to the headphone listener. Head rotation does not change them.
* **Head tracked:** world-fixed speaker directions are inversely rotated by fresh
  XM5 head orientation before HRTF processing. Missing/stale reports transition
  smoothly toward fixed orientation over ~50 ms. The UI explicitly reports this
  fallback; selecting head mode does not prove live tracking is working.
* **Bypass/downmix:** stops spatial filtering in the result but keeps the same
  safety gain. Stereo is passed to the corresponding ear; surround is downmixed.
  For normal full-level direct playback, stop the route and select the headphones
  directly in Windows or the source application.

Press Start; then configure the source application to play to the selected
virtual input. Selecting the XM5 directly bypasses this route entirely. The
application does not set the Windows default for you. Stop the route and return
applications to direct headphones when finished. Closing the spatial window stops
its helper. Stop the separate tracking monitor before enabling tracking here;
only one of our helpers can own the live sensor at a time.

For games/movies, configure the virtual playback device as 5.1/7.1 and have the
source output discrete surround. Windows mix-format channel masks are respected:
front L/R ±30°, center front, rear ±150°, side ±90°. LFE is low-pass filtered at
120 Hz and added at reduced level. Unsupported layouts fail explicitly. Stereo
music is represented as two front virtual speakers; no invented object metadata
or instrument separation is claimed. Do not enable another surround/headphone
virtualizer on the same path. Any pre-existing APO/listen route must be accounted
for to avoid double processing or duplicate audio.

### Dolby Atmos sources

This route receives channel-based PCM, not Atmos objects, height metadata or an
encoded Dolby bitstream. It can render a player's ordinary stereo/5.1/7.1 mix,
but that does not preserve the original Atmos scene. Height-channel layouts are
unsupported; the renderer rejects unknown speaker masks rather than inventing
positions. It is not a Dolby decoder or a Windows Spatial Sound object provider.

If another component has already rendered Atmos into binaural headphone stereo,
use this route's bypass to avoid applying a second HRTF. For our virtual-speaker
head tracking, use the player's conventional PCM output and disable its headphone
virtualizer. The route cannot infer Atmos objects from that rendered PCM or
verify Atmos playback from an album badge. Apple documents Windows Atmos hardware
and possible Dolby Access requirements separately:
https://support.apple.com/en-us/109354 . Object-based Windows rendering uses a
separate API: https://learn.microsoft.com/windows/win32/coreaudio/spatial-sound .

Input supports 1–8 interleaved PCM16/24/32 or float32 channels at 32–96 kHz with
an unambiguous supported speaker mask. Output is shared-mode stereo with Windows
format conversion where needed. Source and destination must be different render
endpoints, preventing the obvious self-loop. Do not create an indirect loop via
other listen/relay applications.

## Controls and CLI

```powershell
.\xm5-spatial.exe --list
.\xm5-spatial.exe --capture-endpoint '<virtual playback ID>' --render-endpoint '<headphones ID>' --mode fixed --seconds 30
.\xm5-spatial.exe --capture-endpoint '<virtual playback ID>' --render-endpoint '<headphones ID>' --mode head --seconds 0
```

The CLI defaults to 30 seconds; 0 means until stopped. B selects bypass, F fixed,
H head tracking, R recenter, Q quits. Redirected stdin accepts those same letters
for the UI. A single route instance is allowed. Only explicit device IDs are
used; endpoint IDs can change after re-pairing or driver installation, so refresh
the list rather than copying another PC's IDs.

The UI enables **Preserve music bass** by default. Stop the route to change this
checkbox. CLI users opt in with `--preserve-bass`. A fourth-order 200 Hz crossover
keeps the low band in the original stereo/downmix positions; only the high band
uses HRTF/head rotation. Bass is intentionally head-relative, with fixed callback
pre-roll plus nominal 1.5 ms alignment. This is a music tradeoff, not a fully
world-anchored low-frequency scene or personalized equalization.

The route honors the selected virtual input's master volume and mute, including
Windows volume keys, by reading its endpoint dB level every 20 ms and applying
gain after the FIFO. Mute, zero volume and failed reads produce silence; other
gain changes ramp over 10 ms. No endpoint volume or mute is changed by the route.
This corrects the source PC's pre-volume VB-CABLE loopback, where virtual master
mute/volume was absent from captured samples. Other drivers' loopback taps may
already include master attenuation and need separate validation. The destination
headphone volume still applies independently; do not turn it up to compensate
for a muted virtual input. UI diagnostics report the input volume/mute state.

Status JSON reports mode, tracking freshness/report count/age/angles, queue depth,
capture gaps, discarded frames and output underruns. It contains no captured
audio. Stream/device errors stop the route rather than silently choosing an
unrelated output. No sensor reporting is enabled in fixed/bypass mode.

The sensor boundary follows Android's reference-to-head convention and converts
to a recentered head-to-world quaternion; the renderer applies its inverse to
source directions. It does not use the borrowed OpenTrack axis/display remap.
See HEAD-TRACKING.md for schema-v2 telemetry and non-identity recenter tests.

## Gain, timing and perceptual limits

Default gain is 0.125 (−18.06 dB) to allow channel summation headroom. OpenAL's
available output limiter is enabled, non-finite samples are discarded and final
output is clamped to ±0.95. This prevents unbounded digital output; it is not a
hearing-safety calibration. Start at low headphone volume. Mode bypass fades over
~30 ms. Fresh head pose slews over 10 ms; mode/stale fallback uses 50 ms. The
tracker avoids a second report-rate-dependent smoothing stage.

OpenAL callback lookahead is covered by a fixed 128-frame input pre-roll (~2.67 ms
at 48 kHz). Tests compare identical impulses with 1/128/480/1024/4096-frame caller
blocks. The Windows route targets ~10 ms of input queue plus ~10 ms output padding,
with a bounded queue and small clock correction; capture/driver/Bluetooth delays
add to these figures. The source XM5 link reported ~200 ms sink delay. No claim
of imperceptible head-motion latency or full prediction compensation is made.
The route requests a 1 ms timer period only while running and releases it on
exit; power use may increase.

Generic HRTFs differ from individual ear acoustics. The source-PC user heard the
quiet five-channel probe but said rear sounded like front. Therefore audible
HRTF processing is established, **reliable front/rear externalization is not**.
This implementation does not promise a personalized room or perceptual result.
Live motion/listening and long-duration clock/RF stability require separate tests.

In the source listener's subsequent song comparison, full spatial mode sounded
muffled and bass was weaker. The listener confirmed both improved in Bypass /
downmix, which retains the same safety gain. This isolates a tonal tradeoff in
the spatial path on that setup; it does not establish transparent music playback.
No corrective EQ is applied. Bypass retains stereo music without HRTF processing;
switch back to fixed/head mode when deliberately comparing the spatial effect.
The later bass-preserving option retains tested 40–80 Hz energy within 0.25 dB
of bypass across 32/48/96 kHz one-sided, mono and opposite-phase inputs. The
listener confirmed bass close to bypass and noticeably less head-tracking lag
after this and the smoothing/queue changes. These are bounded song-based results;
full tonal transparency, individualized treble and measured motion latency remain
unverified. The original full-band HRTF path is available with bass preservation off.

## Sensor recovery (separate, manual tool)

The source PC's Sony sensor initially failed to start with Code 10 and
STATUS_INVALID_PARAMETER under `sensorshidclassdriver.inf`. A deliberately invoked
administrator recovery bound its uniquely matched Sony tracker collection to
Windows' inbox `input.inf`. Raw HID discovery then succeeded and real reports
were received. This supports a Windows binding issue; it is not a diagnosis of
broken headphone hardware. An earlier active-audio test received 534 accepted
reports and exercised stale fallback after playback ended; the listener missed
that test. After the Android coordinate correction, a prepared listener followed
forward/left/right/forward instructions with a quiet front source and confirmed:
"Heard it; stayed in the room." The 24-second route received 554 fresh reports,
zero rejections, queue discards or output underruns, and one startup capture
discontinuity. This establishes one source-PC perceptual check, not measured axis
calibration, stationary drift, motion latency or broad headset compatibility.

Before this later test, Windows had returned the collection to its sensor INF
and Code 10. Reapplying the exact-target recovery succeeded without a reboot.
The reason for rebinding and persistence across reconnects/reboots are unverified.
If tracking disappears, inspect the current binding rather than assuming the
earlier recovery persisted. Recovery is deliberately not automatic.

The optional tool is **never invoked by the installer, UI or renderer**:

```powershell
.\xm5-sensor-recovery.exe --inspect
# Only after reviewing the exact target and recovery plan, as administrator:
.\xm5-sensor-recovery.exe --apply
# Restore the Sony sensor collection to Windows' sensor INF:
.\xm5-sensor-recovery.exe --restore
```

It refuses changes unless exactly one matching Sony VID/PID Android head-tracker
collection and exactly one matching hardware ID are present. Apply requires
Code 10. It changes that collection's driver binding and may require reconnect
or reboot; restore can also require administrator rights and a restart. It is
not guaranteed on another PC. Do not run it for other devices, healthy sensors,
or without a recovery route. No firmware, identity, security policy or new trust
certificate is changed by this recovery. See SAFETY.md before any driver change.

## OpenAL dependency and build

Run `powershell -NoProfile -ExecutionPolicy Bypass -File spatial\restore-openal.ps1`
before `build.cmd`. It verifies pinned official OpenAL Soft 1.25.2 binary/source
archive hashes and stages the x64 `soft_oal.dll` beside the tools. No system
OpenAL installation is touched. The renderer refuses to initialize if a real
HRTF cannot be enabled; it does not substitute simple stereo panning.

The DLL is independently replaceable and dynamically loaded from the executable
directory. Binary packages must include its licenses and exact corresponding
source archive, which the package builder checks. See
`third_party/openal_soft/SOURCE.md`. The built-in HRTF is generic; distributing
additional datasets requires retaining their particular licenses and notices.
