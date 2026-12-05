XM5 LDAC 0.5.4 - transferable development-driver package (Windows x64)

Extract this ZIP to a local folder before running anything. This is an
installable package, not a no-install USB app: Windows needs a kernel driver
and the LdacSvc encoder service. No compiler, SDK, .NET installation or network
download is required on the destination PC. LdacConfig includes its .NET runtime.

READ SAFETY.md FIRST: detailed kernel, signing, BitLocker and recovery warnings.

REQUIREMENTS
* Intel/AMD x64 Windows 11 22H2 (build 22621) or newer, administrator access,
  a working Windows Bluetooth adapter, and Sony WH-1000XM5 headphones.
* This INF supports WH-1000XM5 VID 054C / PID 0DF0 only. It does not support
  WF-1000XM5 earbuds, other Sony models, ARM64 or Windows 10.
* This is locally test-signed, NOT Microsoft production-signed. The destination
  PC must permit test-signed drivers. It normally requires Secure Boot OFF and
  active Windows TESTSIGNING mode. Those settings must remain compatible during
  use; enabling Secure Boot again prevents this test driver from loading.
* It was tested on one Acer/Intel Bluetooth PC. Other adapters, HVCI/Memory
  Integrity compatibility, sleep/resume and anti-cheat interactions are untested.
  The installer does not disable any Windows security feature automatically.

ON THE DESTINATION PC
1. Pair the WH-1000XM5 in Windows Bluetooth settings. Turn it on and disconnect
   it from other audio sources during setup.
2. Run check.cmd for a read-only package/compatibility report. For the complete
   boot-policy report, right-click check.cmd and Run as administrator.
3. If choosing development-driver mode, first ensure your BitLocker recovery key
   is available. Firmware/boot changes can trigger recovery. Full drive decryption
   is not required. Follow your PC vendor's steps to disable Secure Boot in UEFI.
   Then in an administrator Command Prompt run:
       bcdedit /set testsigning on
   Restart Windows. Do not change security settings on a managed PC without its
   administrator. None of these changes is performed by this package.
4. Run install.cmd and approve UAC. Type INSTALL when asked to accept the test
   certificate and experimental driver on that PC. It imports only the public
   certificate into LocalMachine Root and TrustedPublisher. The private signing
   key is NOT included. Certificate expiry is shown in package-info.json.
5. Restart Windows if requested or if the headphone endpoint does not appear.
   Reconnect the XM5s. Choose Headphones (WH-1000XM5) in Windows Sound output.
6. Open LDAC A2DP from Start for codec/quality controls (upstream UI is Russian).
   HQ/990 is a ceiling, not guaranteed stable. ABR lowers it under congestion.
   If no headphone was present during installation, connect/pair it and rerun
   install.cmd. Existing device settings are retained. One headset at a time:
   if several are present the service uses the first it finds.

The package detects the target headset address; no originating-PC address is
required. New headset profiles use LDAC stereo, 24-bit encoder input and adaptive
HQ. Negotiation chooses the highest allowed rate, normally 96 kHz. Upsampling
does not recover information, and LDAC remains lossy. 5/6 GHz Wi-Fi avoids direct
2.4 GHz overlap; idle optimization does not lower active playback's bitrate.

INCLUDED FIXES
* Stops media transmission after 3 seconds of silent source PCM even while an
  application keeps its stream open; allows one integer LSB of mixer dither.
  Resume has the existing 0.3-2 second warm-up and can omit short sound onsets.
* Changes 330/660/990 quality in place, preserving RTP numbering/timestamps.
  Verified audibly on the originating PC. PCM bit-depth and negotiated sample
  rate changes follow separate reinitialization/reconnection paths.
* SHA256SUMS.txt verifies every package file before installation. This detects
  accidental corruption; a manifest shipped in the same ZIP is not independent
  proof of publisher authenticity. Compare the ZIP hash from your source.

CHECK / TROUBLESHOOT
  powershell -NoProfile -ExecutionPolicy Bypass -File .\verify-package.ps1
  "C:\Program Files\LdacA2dp\ldacsvc.exe" status
Runtime status/log/settings: C:\ProgramData\LdacA2dp
Try reconnecting and restarting Windows if the audio endpoint is absent. Do not
force unrelated Bluetooth devices onto this driver. Keep your original audio
driver/another output available. No spatial processor or virtual cable is needed.

UNINSTALL
Run uninstall.cmd, or remove LDAC A2DP from Windows Installed apps. It removes
this driver's service/package and certificate, lets Windows select its normal
headphone drivers, and keeps settings/backups by default. Reconnect/restart if
necessary. Boot-policy changes are separate: after uninstalling, run
  bcdedit /set testsigning off
as administrator, restart, and restore Secure Boot using your vendor's guidance.
Have the recovery key available for those changes as well.

LICENSE / PROVENANCE
Adapted from https://github.com/yariktop133/ldac-a2dp-windows
upstream b616e01a514af840e99d454051175b4a50518f54 (Apache-2.0).
See LICENSE, NOTICE and third-party-licenses. Sony's libldac notice requires
certification for use in products; this build claims no Sony certification or
Microsoft approval. Kernel INF/SYS remains version 0.3.0.0; package/service
revision is 0.5.4. No private keys, logs, captured audio or personal settings
are included. Unmodified signed kernel files are reused from the tested package.

Microsoft signing documentation:
https://learn.microsoft.com/en-us/windows-hardware/drivers/install/the-testsigning-boot-configuration-option
https://learn.microsoft.com/en-us/windows-hardware/drivers/dashboard/driver-signing-offerings
BitLocker recovery documentation:
https://support.microsoft.com/en-us/windows/find-your-bitlocker-recovery-key-6b71ad27-0b89-ea08-f143-056f5ab347d6

OPTIONAL SPATIAL AUDIO AND HEAD TRACKING
See SPATIAL-AUDIO.md and HEAD-TRACKING.md. The settings app offers fixed,
head-tracked and bypass/downmix modes with explicit input/output selection.
No effect or tracker starts automatically; direct LDAC remains the default.
OpenAL Soft is dynamically loaded from local soft_oal.dll; its notices and exact
corresponding source are included. Generic HRTF placement varies by listener;
front/rear externalization and live head anchoring are not guaranteed.
Sensor recovery is a separate manually invoked administrator tool with restore
mode; the installer never invokes it. Read its risks in SPATIAL-AUDIO.md.
