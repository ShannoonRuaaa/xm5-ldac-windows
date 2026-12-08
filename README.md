# XM5 LDAC for Windows

Open-source **development driver** for Sony **WH-1000XM5** Bluetooth audio on
Intel/AMD x64 Windows 11 22H2+. Includes a KMDF/ACX endpoint driver, user-mode
LDAC/SBC encoder service, settings application and transferable installer.

> **Read [SAFETY.md](SAFETY.md) before downloading or installing.**
> Experimental kernel software, locally test-signed rather than Microsoft
> production-signed. The test path requires compatible Secure Boot/test-mode
> settings and machine-wide certificate trust. Bugs can crash Windows or affect
> security. Have backups and your BitLocker recovery key available. Do not use
> a machine whose downtime or recovery you cannot afford.

## Download and install

Get the ZIP and SHA-256 checksum from [Releases](https://github.com/ShannoonRuaaa/xm5-ldac-windows/releases).
Extract locally, read **SAFETY.md** and **README.txt**, pair your WH-1000XM5,
and run `check.cmd`. After accepting the risks and preparing the destination PC,
run `install.cmd`. The installer never changes boot settings automatically.
No compiler or .NET installation is required on the destination PC. This needs
installation and administrator rights; it is not a no-install USB application.

Only **WH-1000XM5** VID `054C` / PID `0DF0` is bound by this adaptation. WF-1000XM5
earbuds, ARM64 and Windows 10 are not supported. Settings UI is currently Russian.
One headset is served at a time. The destination headset address is detected;
new profiles use adaptive HQ while existing user settings are retained.

## Changes in this adaptation

* WH-1000XM5 A2DP/AVRCP bindings and a portable pinned-WDK build.
* Idle suspension despite open Windows streams, with integer-dither tolerance.
* In-place 330/660/990 quality changes preserving RTP numbering and timestamps.
* Destination-aware packaging, hash verification, explicit certificate acceptance,
  compatibility reporting, uninstall support and regression tests.

LDAC is **lossy**. HQ/990 kbps is a ceiling, not a guaranteed sustainable rate.
Adaptive bitrate responds to transmit queues. Upsampling does not recover source
information. Idle suspension reduces idle media traffic, not active-playback
bitrate; Wi-Fi improvement is unproven. Resume retains a 0.3–2 s warm-up and can
miss short sound onsets. See the detailed [safety guide](SAFETY.md).

## Validation and limitations

Audible LDAC playback, idle/resume tones and live quality switching were confirmed
on one Acer Swift/Intel Bluetooth system. Protocol/service/XM5 tests and installer
fixtures pass locally. Builds do not prove safe kernel behavior or audible
playback on another machine. **Second-PC installation is untested.**
No Sony certification, Microsoft approval, HLK qualification, independent security
audit or comprehensive sleep/microphone/reconnect compatibility claim is made.
Upstream JBL test reports are separate evidence, not Sony qualification.
See [validation](docs/VALIDATION.md), [changelog](CHANGELOG.md),
[safety/recovery](SAFETY.md), and [security reporting](SECURITY.md).

## Optional spatial audio and head tracking (development)

OpenAL Soft now supplies actual HRTF rendering for optional fixed virtual
speakers and head-tracked modes, with explicit endpoint routing and bypass.
The settings app exposes Start/Stop/Recenter and mode controls. Tracking starts
only on request. See [spatial audio setup and limitations](docs/SPATIAL-AUDIO.md)
and [sensor details](docs/HEAD-TRACKING.md). Direct LDAC remains the default.
Use spatial helper 0.5.4 or later for virtual-input volume/mute handling; earlier
helpers ignored that master control on the source PC's VB-CABLE loopback. The
current UI also offers bass preservation and reduced software tracking delay.
This does not reproduce Sony 360 Reality Audio decoding or personalization.
The source-PC user heard the fixed probe but rear sounded like front. In a later
bounded head-turn test, the user confirmed the front sound stayed in the room.
See [validation scope](docs/SPATIAL-STATUS.md); this does not establish calibrated
axes, long-term stability or personalized rear placement. Version 0.3.1 lacks
these newer tools.

## Build and contribute

See [build/package instructions](xm5/README.md) and [CONTRIBUTING.md](CONTRIBUTING.md).
On Windows with Visual Studio C++ tools and .NET 10:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File spatial\restore-openal.ps1
.\build.cmd
powershell -NoProfile -ExecutionPolicy Bypass -File xm5\test-portable.ps1
dotnet build ui/LdacConfig -c Release
```

Driver build: official Microsoft WDK/SDK NuGet packages, KMDF 1.31 and ACX 1.1.
CI compiles/tests software and validates an unsigned driver. It does not install
anything, alter boot policy, run listening tests, or publish signing keys.
Unsigned CI build artifacts are not installable releases.

## Uninstall

Run `uninstall.cmd` or remove **LDAC A2DP** from Installed apps, then reconnect
or restart if needed. Settings are retained. Restore boot security and encryption
protection separately if you changed them. Follow [uninstall and recovery](SAFETY.md#9-normal-uninstall-and-security-restoration).

## Attribution and licensing

Adapted from [yariktop133/ldac-a2dp-windows](https://github.com/yariktop133/ldac-a2dp-windows),
base `b616e01a514af840e99d454051175b4a50518f54`. Upstream history, copyright
notices and [original README](docs/UPSTREAM-README.md) are preserved. This is an
adaptation, not an independently authored protocol/driver stack.

[Apache-2.0](LICENSE); see [NOTICE](NOTICE) and third-party licenses. Sony/AOSP
libldac and AOSP SBC retain their notices. Sony's libldac notice requires
certification for use in products; this project claims no certification or
patent license. Not affiliated with Sony or Microsoft.
