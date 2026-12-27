# NVENC Kepler Plugin

## Introduction

This is pretty much a copy-paste of the existing [obs-nvenc plugin](https://github.com/obsproject/obs-studio/tree/master/plugins/obs-nvenc) that comes bundled with OBS Studio adapted to still be compatible with Kepler cards. This required a downgrade to remove features introduced after NVIDIA Video Codec SDK v11.1 such as AV1 support and split encoding removed (although they have been removed quite hastily and as such, some non-functional leftovers may still be found here and there).

If you want to use NVENC on OBS Studio 31 and above on an older Nvidia graphics card, this plugin is for you.

This plugin has been adapted to use the [official plugin template](https://github.com/obsproject/obs-plugintemplate), but it is very much a non-official plugin.

The plugin runs a separate NVENC capability tester during initialization. Keep the tester executable and the plugin library in the same directory. If the tester cannot run or does not detect a supported encoder, the plugin will not load.

## How to install

Grab the **most recent release from the [Releases section](https://github.com/RanAwaySuccessfully/nvenckepler/releases)** and download the one appropriate for your platform.

For builds from this source tree, the minimum NVIDIA driver depends on the NVENC API used to compile the plugin:

| Build API | Minimum Windows driver | Minimum Linux driver (nv-codec-headers) |
| --- | --- | --- |
| 11.0 (default) | 456.71 | 455.28 |
| 11.1 | 471.41 | 470.57.02 |

These are API requirements, not a guarantee that a particular GPU/driver
combination can encode video. The capability tester still requires an actual
supported encoder. Use the most recent driver supported by your graphics card
and operating system whenever possible.

### How to build manually

Make sure you have an appropriate version of `obs-studio` and `libobs` installed.

Run the following commands. Change `ubuntu-x86_64` to `windows-x64` if making a windows build.

```
cmake --preset ubuntu-x86_64
cmake --build --preset ubuntu-x86_64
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
# Windows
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

If using a non-Ubuntu based Linux, you can try the same preset as Ubuntu and see if it works. If it doesn't, you'll likely have to tinker around with the CMake settings until it works.

## Why

Mostly because I had a spare Kepler card I kept as a secondary/tertiary graphics card and while using it is more of a novelty than anything else, I still want NVENC to be available with it in the future. Providing support for these cards is unlikely to get any easier with time, and I don't plan on doing anything other than the extreme basics with this plugin (pull requests are more than welcome though).

Do note that using this plugin is only a solution if you are OK and able to keep an older NVIDIA driver installed, which may become more difficult with newer operating system updates and releases.

If Nouveau had video encoding support via VA-API I wouldn't even have bothered with this plugin, but they only have decoding support, and only up until Kepler. NVENC is listed on a TODO list with a "Hard" difficulty attached to it, so I imagine this is not going to be ready anytime soon.
