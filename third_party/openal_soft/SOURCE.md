# OpenAL Soft interface and runtime

Upstream: https://github.com/kcat/openal-soft, version 1.25.2.
Headers copied unchanged from the official binary distribution; see header
copyright/license terms and COPYING (LGPL 2 or later). LICENSE-pffft retained.

Official archive:
https://github.com/kcat/openal-soft/releases/download/1.25.2/openal-soft-1.25.2-bin.zip
SHA-256: `67A0C4B800BD860C93C04F38CAF8CBE4875F9C84700AC430EFC451F70E265434`.

The renderer dynamically loads the independently replaceable x64 `soft_oal.dll`
only from its own executable directory; it does not install or replace system
OpenAL. No OpenAL implementation is statically linked. The DLL embeds its default
HRTF data. A missing HRTF or extension is a hard initialization failure, not a
silent fallback to simple stereo panning.

The source corresponding to a distributed DLL must accompany our release under
`openal-soft-source/` or a separate release source archive; keep its license and
allow replacement/debugging of the library. Do not publish a binary package
without the corresponding source and all notices. Restore script downloads the
exact upstream source archive as well as the official binary archive.

Source tag commit: `b2c48f7718ef3fcf67921a8b6534c4914e328970`.
Source archive: https://github.com/kcat/openal-soft/archive/refs/tags/1.25.2.zip
SHA-256: `47E22C066DFFA2F65A1747272978344DB845DCEF9C7EE118449EC560A44ADC8F`.
