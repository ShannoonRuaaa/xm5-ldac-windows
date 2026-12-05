# Safety and recovery guide — read before installation

**Experimental kernel software. Test machines only. Not Microsoft production
signed, Sony certified, WHQL/HLK validated, or independently security audited.**
Audible playback on one PC is not evidence that this driver is safe on another.
Do not install it on a machine whose downtime, lost work, or recovery you cannot
afford. A conventional signed Bluetooth driver is the safer default.

## 1. What you are authorizing

The installer runs with administrator privileges. It can:

* Add the package's public signing certificate to **LocalMachine Root** and
  **TrustedPublisher**, affecting trust for the entire computer.
* Stage an experimental kernel driver and bind supported Sony A2DP/AVRCP
  devices to it, replacing their usual Windows profile-driver path.
* Install an automatically started **LocalSystem** encoder service (`LdacSvc`).
* Copy files to Program Files, create a Start menu entry, and register an
  uninstaller. Create or merge settings under ProgramData.

It does not merely install a music player or change a codec preference. Kernel
code executes with privileges beyond an ordinary application. Bugs could crash
Windows, cause hangs, corrupt memory, or introduce security vulnerabilities.
Treat these as possible consequences, not problems excluded by successful tests.

The supplied installer does **not** change Secure Boot, enable test signing,
disable Memory Integrity, decrypt drives, or reboot automatically. Review the
scripts before granting UAC. A rebuild can differ from the published artifact;
check the corresponding source version and release notes.

## 2. Secure Boot and test signing

This local test certificate is not a Microsoft production signature. The
development installation path generally requires Secure Boot off and an active
Windows test-signing configuration after reboot. Enabling test mode is a system
policy change, not a per-headphone exception. It broadens the set of drivers
Windows can load; it does not make test-signed software trustworthy.

Importing the certificate alone does not bypass normal kernel signing policy.
Do not use tools that patch Windows, replace boot loaders, disable code-integrity
checks, or bypass organizational controls. Do not repeatedly change firmware
settings to work around an unexplained loading error.

Re-enabling Secure Boot after installation is not a way to keep this locally
test-signed driver usable under normal production policy. The driver is checked
again when loaded. Plan to uninstall before returning the PC to its normal
security configuration. Some games, anti-cheat systems, VPN/security products,
and enterprise policies may reject test mode or altered boot security.

See Microsoft's [test-signing documentation](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/the-testsigning-boot-configuration-option)
and [driver-signing routes](https://learn.microsoft.com/en-us/windows-hardware/drivers/dashboard/driver-signing-offerings).
Production signing is a separate process; this project claims no approval.

## 3. Certificate trust and signing keys

Review the certificate fingerprint and expiry in `package-info.json`. The
installer prints the signer fingerprint and asks you to type `INSTALL` before
adding trust in an interactive installation. Do not accept a certificate merely
because its display name looks familiar. Independently confirm the release's
origin and the fingerprint when deciding whether to trust it.

Root trust is machine-wide. Compromise of the corresponding private key could
allow other files to be signed with that identity. The public certificate cannot
sign code; the private key is deliberately excluded from release archives.
Never upload a PFX/P12, signing-key export, recovery key, token, or certificate
store backup to an issue. Builders should keep private keys on controlled
development systems and use their own certificate rather than asking for ours.

The uninstaller removes the installed package certificate by fingerprint from
the two stores. Removing it may affect another test package that deliberately
uses the same certificate. Certificate expiry can prevent future installation
or loading; there is no promise of indefinite operation or automatic renewal.
Do not change the system clock to work around expiry.

## 4. BitLocker, device encryption, and firmware changes

Before changing UEFI or boot policy, locate and verify access to your recovery
key **from a different device or an offline copy**. Do not assume being signed
into Windows proves that the recovery key is available. Keep it private.
Firmware and boot-policy changes can lead to a BitLocker recovery prompt.

Full drive decryption is not a requirement of this package. Where appropriate,
follow Microsoft or your administrator's guidance for temporarily suspending
protection around planned firmware changes and restoring it afterward. Do not
leave protection suspended indefinitely. This package does not manage encryption
or guarantee what your particular firmware, TPM, or Windows policy will do.

If Secure Boot is greyed out, consult the PC vendor's documentation. Do not set
unknown firmware passwords, clear the TPM, delete platform keys, reset firmware
trust databases, or erase a drive just to install this audio driver. Those
actions can have consequences beyond Bluetooth and are not installation steps.

Sources: [finding a recovery key](https://support.microsoft.com/en-us/windows/security/encryption/find-your-bitlocker-recovery-key)
and [Microsoft's manual driver deployment guidance](https://learn.microsoft.com/en-us/windows-hardware/drivers/develop/test-a-driver-package-manual-deployment).

## 5. Stop conditions

Do not proceed if you cannot recover the PC, do not have administrative authority,
or cannot explain the requested security changes. Do not install on a work,
school, shared, medical, industrial, or other managed/critical computer without
its administrator's approval. Keep essential communications and accessibility
audio on a known-working path during evaluation.

Do not force-install the INF on unrelated hardware. The current build is for
**WH-1000XM5 over classic Bluetooth on Intel/AMD x64 Windows 11 22H2+**. It is not
for WF-1000XM5 earbuds, ARM64, Windows 10, USB/wired mode, or every LDAC headset.
Other Bluetooth adapter/firmware combinations remain unvalidated. Matching an
INF is necessary, not proof that all behavior is compatible.

HVCI/Memory Integrity, Windows updates, security baselines, or managed policies
may prevent loading. Compatibility with those configurations has not been
established. Do not disable a protection just because the driver failed: retain
the error and assess whether testing is appropriate. A machine not meeting the
requirements should keep its standard audio driver.

## 6. Back up and prepare a recovery route

Before installation:

1. Save work, close applications, and back up important data independently of
   this project. Record the current default audio output and security settings.
2. Have the recovery key and a working keyboard, screen, and another device for
   instructions. Retain another audio output and an offline copy of this guide.
3. Know how to enter your PC's UEFI and Windows Recovery Environment. Consider
   a restore point or recovery media; neither replaces a data backup or guarantees
   recovery from every driver problem.
4. Extract the ZIP to a local folder. Run `check.cmd`, verify hashes, inspect
   the certificate identity and read the release-specific known limitations.
5. Pair the intended headset first. Avoid simultaneous testing of several
   third-party A2DP replacement drivers. Keep the original installer/uninstaller
   available in case you need to return to a previous configuration.

Preparation is not a reason to assume installation will be reversible under all
failure modes. If recovery is uncertain, use a spare test PC instead.

## 7. Audio, hearing, latency, and wireless limitations

Start with the headset off your ears and low volume, then raise it cautiously.
Unexpected gain, clicks, distorted samples, volume synchronization errors, or
resume behavior are possible. Stop playback and remove the headphones if sound
becomes unexpectedly loud or unpleasant. Software counters do not establish a
safe sound pressure level; this project does not measure it.

LDAC remains lossy. 96 kHz or 24-bit input does not imply lossless transmission,
better source information, or guaranteed fidelity. HQ is a ceiling, not a
promise of sustained 990 kbps. ABR observes transmit queues, not the listener's
ears or Wi-Fi throughput. Submitted packets are not a measurement of RF airtime
or proof of successful headphone decoding.

Bluetooth can compete with Wi-Fi for radio resources. The idle fix stops media
packets after the hold period; control traffic and other Bluetooth devices may
remain active. It does not reduce active playback's selected bitrate or prove
that Wi-Fi interference is solved. There is no latency guarantee for games,
calls, alarms, or real-time monitoring.

After idle suspension, the existing silent warm-up can last about 0.3–2 seconds
and source backlog is discarded. Short notification/game sounds or the beginning
of resumed audio may be omitted. Integer input at or below one quantization step
is treated as silence after the hold period. Input bit-depth, Windows sample-rate,
and codec/channel-mode changes are separate paths from live LDAC quality changes.
Microphone/hands-free behavior, long-term reconnects, sleep/resume, and every
media-button function are not comprehensively validated.

## 8. Downloads, hashes, and privacy

Use this repository's own release page and inspect its version/commit. Do not
trust repackaged archives or an executable distributed without its notices.
`SHA256SUMS.txt` detects corruption relative to the manifest, but an attacker
can replace both a file and its hash. A test signature likewise is not an
independent audit, malware guarantee, or Microsoft endorsement.

The normal audio pipeline handles the PCM sent to the headset. The development
tools include optional PCM dumps and Bluetooth diagnostics. Use those only
deliberately and locally. Logs, device identifiers, addresses, crash dumps and
audio captures may reveal private material; redact them before sharing. Never
post recordings, keys, tokens or a full crash dump in a public issue without
understanding its contents. Release archives exclude personal runtime data.

## 9. Normal uninstall and security restoration

1. Save work, stop playback, and select a known-working output.
2. Run `uninstall.cmd` as administrator, or use Windows Installed apps. It
   removes LdacSvc, this driver package, and its package certificate; Windows
   can then select its normal profile driver. Settings/backups remain by default.
3. Restart and reconnect the headphones if necessary. Confirm basic sound works.
4. If you enabled test signing solely for this project, turn it off in an
   administrator terminal with `bcdedit /set testsigning off`, then restart.
   Coordinate first if other development drivers need test mode.
5. Restore Secure Boot using the PC vendor's procedure, with the recovery key
   available. Restore any separately suspended encryption protection and confirm
   the resulting security state. The uninstaller does not restore firmware or
   boot-policy changes for you.

Uninstall is not a guarantee that every Windows endpoint or cached setting will
immediately revert. Avoid deleting arbitrary DriverStore files or certificates.
If a standard headphone driver is still missing, use Windows Device Manager and
the PC/Bluetooth vendor's supported recovery process.

## 10. If Windows crashes or cannot start normally

Stop testing. Record the stop code and circumstances if practical. Disconnect
the headset to reduce opportunities for this device's driver path to activate;
this is a diagnostic step, not a guaranteed recovery method.

Use Windows Recovery Environment and, if available, Startup Settings / Safe Mode
to regain access. You may need the BitLocker recovery key. Audio services may
not run in Safe Mode. Prefer a previously prepared restore point, normal
uninstall when available, or help from an administrator familiar with Windows
driver recovery. See [Windows startup settings](https://support.microsoft.com/en-us/windows/experience/startup-boot/windows-startup-settings)
and [Windows Recovery Environment](https://support.microsoft.com/en-us/windows/experience/backup-recovery/windows-recovery-environment).

Do not guess an `oemNN.inf` name or delete all Bluetooth drivers. If a qualified
administrator removes a package, first identify **this** `LdacA2dp.inf` by its
provider and installed published name. Offline servicing uses different drive
letters and procedures; this guide deliberately does not give a blind delete
command. Never format the drive or reset Windows as an initial driver fix.

## 11. What testing does and does not establish

Protocol, codec, activity-detector, installer-fixture and RTP-continuity tests
check particular software properties. A user confirmed audible LDAC playback,
idle/resume tones and live bitrate switching on one Acer/Intel Bluetooth PC.
No multi-PC compatibility matrix, independent security review, comprehensive
Driver Verifier campaign for this adaptation, or HLK qualification exists.
Inherited upstream JBL test results do not qualify this Sony adaptation.

The Apache-2.0 license contains warranty and liability terms. Those terms do not
replace the technical warnings here. There is no promise of support, recovery,
fitness for a purpose, or absence of defects. Report reproducible problems with
minimal redacted details, and keep a known-working driver available.

## 12. Optional head tracking

Development builds may include a separate user-mode tracker and monitor. It is
off by default, and opening the settings app does not start it. Explicit sensor
connection requests reporting/power/interval features and can increase radio
traffic and battery use. It does not prove improved Wi-Fi or audio quality.
Stop tracking if it disrupts audio or causes discomfort; no spatial effect is
currently enabled by this module.

The integration does not include upstream automatic driver repair, firmware
changes or silent audio-wake playback. A sensor Code 10 means Windows failed to
start that device, not that physical damage has been diagnosed. Do not force a
driver rebind or clear security settings based on that error alone.

Optional telemetry stays on stdout or explicit loopback UDP, but localhost is
not an authentication boundary. Another local application can observe/spoof
datagrams. Raw hardware addresses are omitted from normal telemetry; backend
Windows debug output can contain identifiers. Review diagnostics before sharing.
Stale pose falls back to center and may jump; future renderers need a perceptual
transition policy. Short capped prediction is not full Bluetooth-latency
compensation. See HEAD-TRACKING.md in the package or docs/HEAD-TRACKING.md in source.

## 13. Optional binaural route and manual sensor recovery

The new spatial route processes playback-endpoint loopback, not microphone input.
It never changes default devices automatically. Choose distinct virtual-input and
headphone-output endpoints and avoid indirect feedback through other listen/relay
apps. Stop the route before changing drivers or endpoint formats. If it fails,
select the headphones directly; source apps left on the virtual input may otherwise
remain silent. No route starts at boot or just because the settings app opens.

The default −18 dB processing headroom, output limiter and digital clamps are
not hearing protection or loudness calibration. Keep headphone volume low for
tests. Generic HRTFs can confuse front/back or sound unnatural; stop if the sound
or head-motion response is uncomfortable. Bluetooth delay plus capture/queue/DSP
latency can make tracking feel delayed. Head pose may become stale when playback
stops; fallback and recentering can shift the apparent scene. This is not a
Sony-certified renderer, personalized HRTF or 360 Reality Audio decoder.

Spatial helpers from 0.5.0–0.5.3 did not apply virtual-input master volume/mute
to the relayed audio on the source PC's pre-volume VB-CABLE loopback. Do not rely
on those versions' virtual master mute; stop the route or select the headphones
directly. Version 0.5.4 applies input master gain/mute after its queue and silences
output on read failures. Normal output/Bluetooth buffering still delays audible
changes. Destination volume remains independent. Do not compensate for mute by
raising headphone volume. A different virtual driver's post-volume loopback may
cause additional attenuation and needs its own check.

The optional music crossover keeps bass head-relative below 200 Hz. Its nominal
delay alignment is not an individual HRTF calibration; it can change crossover
phase/placement. Improved bass/lag in one listener's songs does not establish
transparent reproduction or eliminate Bluetooth motion delay.

OpenAL Soft is an independently replaceable local DLL. Do not load untrusted DLL
replacements or copy it into Windows system directories. Release archives retain
its license notices and corresponding source. Restore scripts verify pinned
archive hashes; hashes alone are not a security audit or publisher approval.

`xm5-sensor-recovery` is a separate **manual administrator tool**, never invoked
by setup, the settings UI or audio helpers. It changes the Windows driver binding
for exactly one identified Sony head-tracker collection; it does not alter audio
profile drivers or firmware. Apply requires the observed Code 10 state and a
unique hardware-ID match. Review `--inspect`, preserve the current binding, and
have the documented `--restore` procedure and normal Windows recovery available.
Driver changes can require reconnect/reboot and can fail. Code 10 by itself is
not justification for broad force-installs or a diagnosis of physical failure.
