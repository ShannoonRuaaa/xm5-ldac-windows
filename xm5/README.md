# Build and package

Use an Intel/AMD x64 Windows 11 development PC with Visual Studio C++ build
tools (including CMake/Ninja) and the .NET 10 SDK. Internet is needed for the
initial Microsoft WDK NuGet restore and .NET publish. Destination PCs do not
need these tools. Read [SAFETY.md](../SAFETY.md) before any installation.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File spatial\restore-openal.ps1
.\build.cmd
powershell -NoProfile -ExecutionPolicy Bypass -File xm5\test-portable.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File xm5\restore-wdk.ps1
.\xm5\build-driver.cmd
dotnet build ui/LdacConfig -c Release
```

The portable driver build uses pinned official Microsoft WDK/SDK NuGet
10.0.28000.3231, KMDF 1.31 and ACX 1.1. It compiles with W4/WX (WDK alignment
warning 4324 excluded), then runs InfVerif and Inf2Cat. No build step installs
the driver or changes boot settings.

Create a developer test-signed archive:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File xm5\make-package.ps1 -TestSign
```

This builds the components, creates/reuses your own CurrentUser code-signing
certificate, signs SYS and then its regenerated catalog, and exports only the
public certificate. It does not add Root/TrustedPublisher trust. Keep the private
key private. Omitting `-TestSign` produces a build archive that the installer
will refuse if unsigned; unsigned CI artifacts are not installable releases.

Output: `build/package/XM5-LDAC-0.5.1-Windows-x64.zip`, adjacent hash and validation
receipt. The package contains a self-contained settings application, service,
driver, generic destination profile, complete safety guide, license notices,
checksums, compatibility check and uninstall script. Existing output is never
silently overwritten. Installer entry point: `install.cmd` after extraction.

Advanced release assembly can use `-SkipBuild -DriverDirectory <signed-folder>
-UtilityPath <self-contained-exe>` after separately validating those artifacts.
Reused kernel files must retain their catalog and matching public certificate;
do not edit an INF after signing. `package-info.json` records source commit and
service hash. Service packaging revision and INF driver version are separate.

`settings.json` uses a synthetic address solely as a fixture/template. The
installer detects the actual destination headset and preserves existing profiles.
The manual `xm5_idle_probe.exe` requires an explicit Windows render endpoint ID
and plays quiet tones; it is intentionally excluded from unattended CTest.

Historical `tools/stand` scripts and JBL documentation are inherited upstream
development tools, not the supported setup path. Do not run them indiscriminately.
