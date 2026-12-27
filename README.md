# NVENC Kepler Plugin

## Introduction

This is pretty much a copy-paste of the existing [obs-nvenc plugin](https://github.com/obsproject/obs-studio/tree/master/plugins/obs-nvenc) that comes bundled with OBS Studio adapted to still be compatible with Kepler cards. This required a downgrade to remove features introduced after NVIDIA Video Codec SDK v11.1 such as AV1 support and split encoding removed (although they have been removed quite hastily and as such, some non-functional leftovers may still be found here and there).

If you want to use NVENC on OBS Studio 31 and above on an older Nvidia graphics card, this plugin is for you.

This plugin has been adapted to use the [official plugin template](https://github.com/obsproject/obs-plugintemplate), but it is very much a non-official plugin.

The plugin runs a separate NVENC capability tester during initialization. Keep the tester executable and the plugin library in the same directory. If the tester cannot run or does not detect a supported encoder, the plugin will not load.

## How to install

Download the most recent published release appropriate for your platform from
[the original project](https://github.com/RanAwaySuccessfully/nvenckepler/releases)
or, for this fork, [its releases](https://github.com/fabianosrc/nvenckepler/releases).
The 0.4.0 release is in preparation; see the changelog for validation status.

**Windows:** this project targets OBS Studio 31+ on x64 Windows. The OBS
project discontinued 32-bit builds with OBS Studio 28; a 32-bit plugin
cannot load into 64-bit OBS. See the [OBS Studio 28 release notes](https://obsproject.com/blog/obs-studio-28-release-notes).
The x86 helper projects built by OBS are not 32-bit OBS plugin builds.
Windows ARM64 is not a supported target of this plugin.

See [CHANGELOG.md](CHANGELOG.md) for changes and release status.

For builds from this source tree, the minimum NVIDIA driver depends on the NVENC API used to compile the plugin:

| Build API | Minimum Windows driver | Minimum Linux driver (nv-codec-headers) |
| --- | --- | --- |
| 11.0 (default) | 456.71 | 455.28 |
| 11.1 | 471.41 | 470.57.02 |

These are API requirements, not a guarantee that a particular GPU/driver
combination can encode video. The capability tester still requires an actual
supported encoder. Use the most recent driver supported by your graphics card
and operating system whenever possible.

HEVC encoders are enabled at build time by default (`ENABLE_HEVC=ON`) and
registered only when the capability tester detects HEVC hardware. Kepler and
first-generation Maxwell NVENC hardware cannot encode HEVC; second-generation
Maxwell and later supported GPUs may expose it, depending on the device and
driver. The selected GPU is checked again when an encoder session is created.
Use `-DENABLE_HEVC=OFF` to build an H.264-only plugin. The tester always reports
the hardware capabilities, independently of that option. HEVC recording in
OBS still requires validation on supported hardware; the GTX 660 Ti can only
validate the H.264 path.

### Coexistence with the built-in OBS NVENC plugin

The Kepler plugin uses its own encoder IDs (`nvenckepler_h264_tex` and
`nvenckepler_hevc_tex`, with internal `_soft` fallbacks). The built-in
OBS encoder can load independently, regardless of which of these two modules
loads first. In Advanced Output, select **NVIDIA NVENC H.264 (Kepler Plugin)**
or the corresponding HEVC entry when supported. Kepler fallback routes stay
inside this plugin rather than invoking the built-in encoder.

Before upgrading, export or duplicate your OBS profile. Previously saved
profiles can contain shared IDs such as `obs_nvenc_h264_tex`. After all
modules load, this plugin supplies those old IDs only if they are not
already registered and the codec is supported. These aliases are deprecated
so the new namespaced entries are preferred for new profiles. No profile
files are edited by this plugin.

If the official encoder owns an old ID, OBS cannot tell which plugin
originally saved that ID. Existing profiles using it will use the official
encoder unless you explicitly select the Kepler entry in Advanced Output
and recheck your settings. Do not disable or remove the built-in plugin
just to use the Kepler entry. Simple Output may select OBS's own hardware
encoder IDs; use Advanced Output to select the Kepler implementation
explicitly. The optional FFmpeg compatibility IDs retain their existing
build-option behavior and are also registered only when unclaimed.

### Windows prebuilt dependency version

The Windows prebuilt package is distributed under release tag `v0.2.0`,
while its internal OBS dependency version is `2025.07.11`. These are separate
fields in the build specification. The exact pinned extraction is reused
when its cache marker and internal version match. If the extraction needs
repair, the cached archive is checked against the pinned SHA-256 before
re-extracting it. A mismatched archive must be removed before retrying.
Other platforms keep their existing dependency selection logic.

### How to build manually

On Linux, make sure you have an appropriate version of `obs-studio` and
`libobs` installed. Run the following commands:

```
cmake --preset ubuntu-x86_64
cmake --build --preset ubuntu-x86_64
```

#### Windows build presets

Install the Desktop development with C++ workload, a Windows SDK, Git and
CMake. The project builds the pinned OBS dependency during configuration.

| Configure/build preset | Visual Studio | CMake minimum | Build directory |
| --- | --- | --- | --- |
| `windows-x64` | 2022 (17) | 3.28 | `build_x64` |
| `windows-vs2026-x64` | 2026 (18) | 4.2 | `build_x64_vs18` |

Both presets select an installed Windows SDK automatically. The existing
`windows-ci-x64` preset still inherits the Visual Studio 2022 configuration
and uses the same CI build directory.

```powershell
cmake --preset windows-vs2026-x64
cmake --build --preset windows-vs2026-x64
cmake --install build_x64_vs18 --config RelWithDebInfo --prefix staging
```

For Visual Studio 2022, substitute `windows-x64` and `build_x64`.
Use a fresh build directory when migrating an old cache or changing toolchains.
The OBS source archive and main prebuilt dependency downloads remain in
`.deps`, but OBS sources, nested builds (including OBS's x86 helper
configuration), and development packages are isolated in each preset's
build directory. OBS may download its own dependencies separately on the
first configuration of each preset. Allow additional time and disk space.

For the pinned OBS 31.1.1 source, configuration corrects the boolean
property accessor to read the boolean union member rather than the double
member. This prevents the MSVC C4244/C2220 error without suppressing
compiler warnings. The downloaded archive is not modified.

Keep personal presets in the ignored `CMakeUserPresets.json` file. To test
the shared presets, dependency version handling and OBS compatibility fix without building OBS, run:

```powershell
cmake -P tests/obs-deps-version/run.cmake
cmake -P tests/windows-presets/run.cmake
```

The default build uses NVENC API 11.0 (nv-codec-headers n11.0.10.3).
CMake fetches the pinned matching headers, using Git, separately from obs-deps.
To opt into API 11.1 (n11.1.5.3), add
`-DNVENCKEPLER_NVENC_API=11.1` to the configure command and rebuild both
the plugin and the tester. API 11.1 enables the custom chroma QP offset
options `cbQPIndexOffset` and `crQPIndexOffset`, which do not exist in 11.0.

To avoid downloading headers during configuration, provide the matching nv-codec-headers checkout's
`include` directory with
`-DNVENCKEPLER_NV_CODEC_HEADERS_INCLUDE_DIR=/path/to/nv-codec-headers/include`.
CMake rejects a header/API version mismatch. The selected headers also apply
to the tester; do not mix files from builds targeting different APIs.

Once the commands finish, install the build into a staging directory using the commands below for your platform. Keep the generated directory structure intact when installing the plugin in OBS.

```sh
# Linux
cmake --install build_x86_64 --prefix staging
```

```powershell
# Windows (Visual Studio 2022; use build_x64_vs18 for 2026)
cmake --install build_x64 --config RelWithDebInfo --prefix staging
```

On Linux, `nvenckepler-test` is installed beside `nvenckepler.so` under the OBS plugins library directory.

#### Windows plugin layouts

The Windows default install prefix is `%ProgramData%\obs-studio\plugins`.
Choose the layout for your target OBS version when configuring CMake:

| CMake option value | Plugin and tester directory | Intended OBS versions |
| --- | --- | --- |
| `legacy` (default) | `nvenckepler/bin/64bit` | 31/32 |
| `modern` | `nvenckepler` | 33 and later |

Both layouts install the DLL and tester together, retain debug symbols when
available, and use `nvenckepler/data` for resources. The legacy default
preserves the layout of existing releases and older OBS versions.

For OBS 33 and later, build and stage the modern layout:

```powershell
cmake --preset windows-x64 "-DNVENCKEPLER_WINDOWS_PLUGIN_LAYOUT:STRING=modern"
cmake --build --preset windows-x64
cmake --install build_x64 --config RelWithDebInfo --prefix staging-modern
```

For Visual Studio 2026, substitute the preset and build directory as above.
Use a fresh staging directory when changing layouts; CMake does not remove
files installed by a previous layout. Close OBS and replace the previous
nvenckepler installation (back it up outside the plugin search paths) rather
than mixing old and new layout files. Do not move or remove OBS core plugins.

See OBS's [plugin developer guidance](https://obsproject.com/kb/legacy-plugin-developer-info)
for the modern format and deprecation of the legacy Windows locations.
The layout selects installation paths only; it does not change the OBS API
or NVENC API used by the build.

The layout tests do not require OBS or a GPU. Run them with CMake 3.28+:

```sh
cmake -P tests/windows-plugin-layout/run.cmake
```

On Windows, verify a real staged package against the source tree without
loading OBS or accessing the GPU:

```powershell
./tests/windows-plugin-layout/check-staged.ps1 -StagingRoot staging-modern -Layout modern
```

Use `-Layout legacy` for a legacy staging directory. The check verifies x64
PE headers, the plugin DLL version, co-located binaries, and every localization
file against the source. The Windows CI job runs the preset and layout
regressions and verifies the actual legacy staging directory before packaging.
The checks do not certify real GPU encoding.

### Release packaging (Windows x64 and Ubuntu 24.04 x86_64)

The Windows CI packages a single verified RelWithDebInfo staging tree into
two ZIP files: `*-windows-x64-legacy.zip` for OBS 31/32 and
`*-windows-x64-modern.zip` for OBS 33+. Both contain the same DLL, tester
and PDB, resources and license. Extract the `nvenckepler` directory from
only one ZIP into the plugin location described above. Keep the layouts
separate and do not install both.

Ubuntu artifacts include the Debian package, portable tar.xz and source
tar.xz (debug symbols when produced). The draft also includes the original
license and `SHA256SUMS.txt`. On Linux verify the downloaded files with
`sha256sum -c SHA256SUMS.txt`; on Windows use `Get-FileHash -Algorithm SHA256`
and compare with the corresponding manifest entry.

The release workflow requires the tag's version to match `buildspec.json`,
checks the expected assets and does not publish automatically (draft only).
The offline packaging tests require Python 3.11+:

```sh
python -B -m unittest discover -s tests/release-assets -v
# On Debian/Ubuntu only (requires dpkg-deb):
bash tests/release-assets/run-deb.sh
bash tests/release-assets/run-integration.sh
```

To package an existing clean legacy RelWithDebInfo staging tree locally,
use a new output directory:

```powershell
python .github/scripts/release_assets.py package-windows staging-legacy packages
```

Use the staged-package PowerShell check before packaging. The ZIPs are
derived without rebuilding or modifying the staged binaries.


If using a non-Ubuntu based Linux, you can try the same preset as Ubuntu and see if it works. If it doesn't, you'll likely have to tinker around with the CMake settings until it works.

## Why

Mostly because I had a spare Kepler card I kept as a secondary/tertiary graphics card and while using it is more of a novelty than anything else, I still want NVENC to be available with it in the future. Providing support for these cards is unlikely to get any easier with time, and I don't plan on doing anything other than the extreme basics with this plugin (pull requests are more than welcome though).

Do note that using this plugin is only a solution if you are OK and able to keep an older NVIDIA driver installed, which may become more difficult with newer operating system updates and releases.

If Nouveau had video encoding support via VA-API I wouldn't even have bothered with this plugin, but they only have decoding support, and only up until Kepler. NVENC is listed on a TODO list with a "Hard" difficulty attached to it, so I imagine this is not going to be ready anytime soon.
