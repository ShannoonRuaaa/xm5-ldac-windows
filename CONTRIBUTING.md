# Contributing

Read [SAFETY.md](SAFETY.md) before hardware work. Submit a focused pull request
with the concrete problem, resulting behavior, relevant test evidence and known
limits. Never commit keys, device captures, personal settings or build artifacts.

Run `build.cmd` and `xm5/test-portable.ps1` for service/protocol/installer changes.
Driver changes also need `xm5/build-driver.cmd`, InfVerif/Inf2Cat and a recoverable
hardware test plan. UI changes need `dotnet build ui/LdacConfig -c Release`.
Unit tests and CI builds do not establish audible playback, RF stability or
kernel safety. Distinguish host packet submission from headphone decoding.

Keep third-party notices and identify upstream-derived changes. Describe any
required security-policy change explicitly; don't automate security disablement.
Do not broaden hardware IDs without corresponding hardware evidence.
