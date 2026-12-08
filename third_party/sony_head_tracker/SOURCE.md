# Sony Head Tracker subset

Source: https://github.com/NicholasSlattery/sony-head-tracker
Commit: `602bde785541b80d6e4bbafa48b01adab95ca967` (MIT; see LICENSE).
Copyright Nicholas Slattery and Sony Head Tracker contributors, 2026.

Vendored core math, orientation filtering, protocol serialization, HID descriptor
decoding, Windows HID/Sensor API readers, logger, supporting headers and relevant
upstream tests. `src/bluetooth_names.cpp` selects only address parsing, paired
device enumeration and PnP name resolution from upstream `bluetooth.cpp`.
Other copied files are unchanged. No repair/rebind, GUI, firmware modification,
audio-wake, Bluetooth identity spoofing or automatic admin code is compiled.
Header declarations for omitted upstream functions do not provide implementations.

Our integration and scene-pose adapter live separately under `tracking/`.
The HID backend requests standard reporting/power/interval feature reports when
explicitly connected; it is not a passive-only raw sniffer. Listing enumerates
descriptors but does not connect or enable reporting. Sensor API requests a
10 ms report interval during explicit connection. Tracking uses radio airtime.
