# Validation scope

On one Acer Swift SF314-512 with Intel Bluetooth, WH-1000XM5 negotiated LDAC
stereo at 96 kHz with 24-bit encoder input, MTU 895 and AVRCP absolute volume.
A user confirmed quiet-tone playback, idle/resume and live quality switching.

Before the idle fix, media kept sending during silent/open Windows streams.
After format-aware detection, packet counters stayed flat in settled silence
while the endpoint remained open/running and resumed for quiet tones. The
16-bit mixer supplied +/- one LSB during silence. This proves reduced idle
media submission, not RF airtime, Wi-Fi improvement or receiver decoding.

Exact-zero detection failed first; valid-bit tolerance replaced it. The detector
leaves PCM unchanged, but signals entirely within one integer LSB may be treated
as silent. The old warm-up/backlog discard remains: resume is not gapless, and
short notification/game onsets can be omitted. Kernel PCM-overflow counters
increased around START in probes; zero media-send failures is not zero PCM loss.

`build.cmd` runs protocol, service and XM5 CTest suites. Tests cover resampling,
settings, codec/ABR, idle timing/dither and RTP continuity across repeated quality
switches at 48/96 kHz. XM5 tests encode real libldac packets through simulated
congestion/recovery. Installer fixtures exercise address extraction and profile
preservation/isolation without installation. Driver checks compile at W4/WX
(WDK alignment warning 4324 excluded) and run InfVerif/Inf2Cat.

Unvalidated: second-PC installation, a broad adapter/firmware matrix, sustained
990 kbps under interference, hearing-level calibration, comprehensive onset
behavior, HVCI/Memory Integrity compatibility, sleep/reconnect/microphone and all
AVRCP functions, long-term kernel reliability. No independent security audit,
adaptation-wide Driver Verifier campaign or HLK qualification exists. Inherited
JBL results do not qualify this Sony adaptation. See [SAFETY.md](../SAFETY.md).
