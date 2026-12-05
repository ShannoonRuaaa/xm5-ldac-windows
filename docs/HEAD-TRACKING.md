# Optional XM5 head tracking

This integrates selected MIT-licensed components from
[NicholasSlattery/sony-head-tracker](https://github.com/NicholasSlattery/sony-head-tracker),
pinned to `602bde785541b80d6e4bbafa48b01adab95ca967`. See the bundled license
and `third_party/sony_head_tracker/SOURCE.md` for exact selection and changes.

## What is implemented

* Descriptor-based Android Head Tracker discovery, Windows raw HID reading and
  explicit Sensor API fallback; no model/packet-size spoofing.
* Borrowed orientation filtering, quaternion math and recentering.
* Our thread-safe scene-pose adapter: rejects invalid/out-of-order samples,
  resets reference after device reset/long gaps, flags reports older than 250 ms,
  and uses inverse head rotation to transform world-fixed sources to listener
  space. Coordinates are X right, Y forward, Z up.
* Optional short gyro prediction (off by default, capped at 30 ms), 20 Hz JSON
  output, and opt-in loopback UDP for an external renderer/development client.
* A settings-app monitor with explicit Start, Stop and Recenter controls. Opening
  the application/window does not activate sensors. Closing the monitor stops
  its helper. No autorun service, driver replacement, audio capture or PCM effect.

This tracker is a sensor input. The separate optional [spatial route](SPATIAL-AUDIO.md)
now adds actual HRTF rendering, fixed/head/bypass modes and explicit playback
endpoint routing. Neither implements Sony 360 Reality Audio decoding or Sony
ear personalization. The old spatial experiment stays archived; the working
LDAC service/kernel are unchanged.

## Use

In a package that includes `xm5-headtrack.exe`, open **LDAC A2DP → Head tracking**.
Face forward and press Start. The monitor shows live angles and report age.
Recenter establishes a new forward reference on the next report. Stop returns
to idle. A missing/unavailable sensor produces an error; the app does not repair
or rebind a driver automatically.

Developer CLI (from a build directory):

```powershell
.\xm5-headtrack.exe --list
.\xm5-headtrack.exe --describe
.\xm5-headtrack.exe --seconds 30
.\xm5-headtrack.exe --backend sensor --list
.\xm5-headtrack.exe --backend sensor --index 0 --seconds 15
.\xm5-headtrack.exe --simulate --seconds 5
.\xm5-headtrack.exe --seconds 30 --udp-port 4243
```

Indexes refer only to the current discovery result; rerun `--list` before explicit
selection. Automatic selection requires exactly one HID device with the Sony
WH-1000XM5 VID/PID. Sensor API names may not identify the model, so that backend
requires explicit index selection. Do not run another tracker against the same
sensor simultaneously. Our helper prevents duplicate live instances of itself.
`--describe` only enumerates readable descriptor ranges/units for compatible
trackers, without connecting or enabling reports. It omits device paths and
addresses; use it to verify fixed-point scaling before diagnosing physical drift.

Default duration is 30 s; `--seconds 0` runs until stopped. R recenters, Q or
Ctrl+C stops. Redirected stdin accepts `r`/`q`, which the settings app uses. Exit
codes: 0 normal/list success, 2 invalid options, 3 no unambiguous candidate or
duplicate helper, 4 connection/no-fresh-data failure, 5 socket failure. Discovery
can report zero candidates successfully; that is not a test of physical health.

Simulation is explicitly labeled `simulated`, does not enumerate/connect devices,
and never starts audio. It can test consumers without pretending a headset works.

## Telemetry / renderer boundary

Stdout emits one JSON object per line. UDP, if explicitly selected, sends one
identical JSON object per datagram only to `127.0.0.1:<port>`. It does not listen
on a network port. No UDP socket is opened by default. There is no authentication;
another local program can read/spoof local datagrams, so external consumers must
validate input, bind loopback only, and apply their own stale-data protection.

Schema `xm5.pose.v2` contains `source` (`hid`, `sensor`, `simulated`), `fresh`,
`ageMs`, accepted/rejected counts, `front` (world-forward transformed into listener
space), and a nested `pose` object using the upstream field layout. The root
`orientationConvention` explicitly says `head-to-recentered-world;X-right,Y-forward,Z-up`.
This is a semantic change from our earlier v1 development telemetry; consumers
must not apply an OpenTrack axis remap or assume the older orientation convention.
Yaw is about Z, pitch/nodding about X, and roll/tilting about Y (degrees).
The nested layout version remains the upstream serialization version, not the
root coordinate convention version; inspect the root schema when consuming it.
No raw device path, Bluetooth address or captured audio is included. Device name
is null rather than asserting an unverified identity. Upstream backend debug
messages can contain identifiers in Windows debug output; review before sharing.

The in-process `xm5_pose` library exposes `PoseTracker::Push`, `Snapshot`,
`Recenter`, and `WorldToListener`. A future renderer must rotate source directions
before HRTF processing, preserve audio timing, handle scene/channel metadata,
and avoid blocking its real-time callback. This adapter uses a mutex; consumers
should snapshot outside their hard real-time callback rather than block on it.

### Coordinate convention

[Android's HID protocol](https://source.android.com/docs/core/interaction/sensors/head-tracker-hid-protocol)
defines rotation-vector input as a reference-to-head transform in radians. Our
default boundary inverts that transform before recentering/filtering, preserves
the right-handed X-right/Y-forward/Z-up basis, and emits head-to-recentered-world
orientation. World-to-listener transforms apply its inverse. OpenTrack's borrowed
axis/display defaults are not suitable for this full-quaternion audio path.

For a non-identity initial orientation H0 and current head-to-reference orientation
Ht, our output is H0^-1 × Ht; a world-fixed source uses Ht^-1 × H0. Tests include
arbitrary initial tilts, rotation about each head axis and non-commuting recenter
sequences. Uncalibrated gyro-bias integration is disabled; the wrapper does not
invent a stationary reference or compensate unexplained drift by pulling every
pose toward center. Physical axis signs and stationary behavior still require
an attentive known-movement test on the headset.

Stale telemetry falls back to an identity orientation and `fresh=false`; that
fallback itself is not perceptually smoothed. A renderer must choose an appropriate
fade/freeze/recenter policy. Gyro prediction cannot reliably cancel the full LDAC
playback delay (the source PC reported ~200 ms sink delay). No end-to-end
head-motion latency or calibrated positional accuracy on live hardware is claimed.

## Hardware status and safety

The source PC initially exposed an XM5 `HID Custom Sensor` with Code 10 while its
Bluetooth parent started normally. Explicit, narrowly targeted inbox-driver
recovery made raw HID reports available. **Code 10 is a Windows device-start
failure, not proof of a broken physical sensor.** An earlier bounded active-audio
test received 534 reports, then stale fallback after playback ended. After the
coordinate correction, a prepared left/right movement test received 554 fresh
reports and the listener confirmed the front source stayed in the room. Measured
axis calibration, stationary drift and latency remain unverified. Windows had
rebound the sensor INF before that test; targeted manual recovery worked again,
but persistence is unverified. See SPATIAL-AUDIO.md for the tool and limits.

Tracking is user-mode and does not itself require our test-signed LDAC driver or
new certificate trust. Running LDAC still has its separate development-driver
requirements. Explicit live sensor connection requests standard feature reports
for power/reporting/interval; it is not passive-only capture. This can increase
headphone battery use and Bluetooth radio traffic. Stopping closes the readers;
Windows/headset power management determines subsequent sensor behavior. No claim
is made that tracking reduces interference or improves audio quality.

The normal tracking and rendering tools contain no automatic repair, audio-wake,
firmware modification or security-disable path. A separate manually invoked
recovery executable changes only a uniquely matched failed Sony tracker binding
and provides a restore mode. It is never called by the installer/UI. Do not
force unrelated devices onto a driver. Read SAFETY.md before such changes.

## Validation

Eight CTest suites pass: the existing protocol/service/XM5 suites, selected upstream
math/orientation/descriptor/protocol tests, our pose integration tests, and a
hardware-free simulation/control and actual OpenAL HRTF tests. Pose tests cover known inverse rotations,
fresh/stale boundaries, invalid/reordered reports, recenter, device reset, long
gaps and prediction limits. The WPF settings application builds successfully.
These software checks do not substitute for a live movement/listening test.

For audio, `AudioPoseConfig` uses no upstream report-dependent smoothing: the
renderer supplies a 10 ms fresh-pose slew and 50 ms fallback slew instead. This
avoids stacked lag at low sensor report rates. The listener reported noticeably
less delayed center movement after this and smaller audio queue targets, but
Bluetooth delay remains and motion latency has not been measured end to end.
