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

**This is a head-tracking input and spatial-pose foundation, not a binaural
renderer or a reconstruction of Sony 360 Reality Audio.** No HRTF processing,
MPEG-H decoding, ear personalization or new spatial sound is enabled. The saved
spatial experiment stays archived. The working LDAC service/kernel are unchanged.

## Use

In a package that includes `xm5-headtrack.exe`, open **LDAC A2DP → Head tracking**.
Face forward and press Start. The monitor shows live angles and report age.
Recenter establishes a new forward reference on the next report. Stop returns
to idle. A missing/unavailable sensor produces an error; the app does not repair
or rebind a driver automatically.

Developer CLI (from a build directory):

```powershell
.\xm5-headtrack.exe --list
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

Schema `xm5.pose.v1` contains `source` (`hid`, `sensor`, `simulated`), `fresh`,
`ageMs`, accepted/rejected counts, `front` (world-forward transformed into listener
space), and nested upstream `pose` schema-v2 fields such as quaternion/angles/gyro.
No raw device path, Bluetooth address or captured audio is included. Device name
is null rather than asserting an unverified identity. Upstream backend debug
messages can contain identifiers in Windows debug output; review before sharing.

The in-process `xm5_pose` library exposes `PoseTracker::Push`, `Snapshot`,
`Recenter`, and `WorldToListener`. A future renderer must rotate source directions
before HRTF processing, preserve audio timing, handle scene/channel metadata,
and avoid blocking its real-time callback. This adapter uses a mutex; consumers
should snapshot outside their hard real-time callback rather than block on it.

Stale telemetry falls back to an identity orientation and `fresh=false`; that
fallback itself is not perceptually smoothed. A renderer must choose an appropriate
fade/freeze/recenter policy. Gyro prediction cannot reliably cancel the full LDAC
playback delay (the source PC reported ~200 ms sink delay). No end-to-end
head-motion latency or positional correctness on live hardware is claimed.

## Hardware status and safety

On the source PC, Windows currently exposes an XM5 `HID Custom Sensor` with
Code 10 while its Bluetooth HID parent starts normally. Our read-only discovery
finds no usable tracker. **Code 10 is a Windows device-start failure, not proof
of a broken physical sensor.** Live pose, coordinate mapping and sensor/LDAC
coexistence remain unverified. No automatic repair or broad driver changes were
attempted. Firmware or platform differences can affect availability.

Tracking is user-mode and does not itself require our test-signed LDAC driver or
new certificate trust. Running LDAC still has its separate development-driver
requirements. Explicit live sensor connection requests standard feature reports
for power/reporting/interval; it is not passive-only capture. This can increase
headphone battery use and Bluetooth radio traffic. Stopping closes the readers;
Windows/headset power management determines subsequent sensor behavior. No claim
is made that tracking reduces interference or improves audio quality.

No repair/rebind, audio-wake, firmware modification or security-disable code from
the upstream application is compiled. Do not force unrelated devices onto this
driver. Read [SAFETY.md](../SAFETY.md) before driver installation or diagnostics.

## Validation

Seven CTest suites pass: the existing protocol/service/XM5 suites, selected upstream
math/orientation/descriptor/protocol tests, our pose integration tests, and a
hardware-free simulation and pipe/loopback control tests. Pose tests cover known inverse rotations,
fresh/stale boundaries, invalid/reordered reports, recenter, device reset, long
gaps and prediction limits. The WPF settings application builds successfully.
These software checks do not substitute for a live movement/listening test.
