# Changelog

## 0.4.0 (unreleased)

This release is in preparation. No release date, availability of binaries, or
runtime compatibility beyond the completed validation is implied.

### Added and changed

- Default to NVENC API 11.0, with an opt-in build for API 11.1. Select and
  validate the matching pinned headers for both the plugin and its tester.
- Support co-located plugin and tester installation on Windows, with selectable
  legacy (OBS 31/32) and modern (OBS 33+) layouts. Keep localization resources
  and optional debug symbols in the appropriate directories.
- Add Visual Studio 2026 support alongside Visual Studio 2022, automatic
  Windows SDK selection, and isolated OBS dependency source/build/install
  directories. Correct the boolean property accessor in pinned OBS 31.1.1
  without suppressing compiler warnings or changing the downloaded archive.
- Assemble Linux portable CI artifacts from the installed staging tree in both
  archive-only and Debian-package workflows, including the executable tester
  alongside the plugin and its locale resources. Download and extract the inner
  portable tar.xz archive to preserve Linux executable permissions.
- Add regression coverage for capability detection, SDK selection, installation
  layouts, encoder options, resource lifetime, synchronization, timestamp
  handling, optional OBS symbols, and sequence headers.

### Fixed

- Validate release tags against the build specification, require both Windows
  layouts and Ubuntu source, Debian and portable assets, and attach a
  SHA-256 manifest. Prevent a draft from being created with missing assets.
- Produce separate Windows legacy and modern ZIPs from one verified x64
  RelWithDebInfo build, including identical plugin, tester and PDB.
  Include the license in Windows ZIPs, Linux portable and Debian packages.

- Separate the Windows prebuilt dependency release tag from its internal
  OBS dependency version. Reuse the pinned extraction only with a matching
  cache marker and internal version, and validate the archive before repair.

- Use plugin-owned encoder identifiers and internal fallback routes. Register
  deprecated legacy IDs only after module loading and only where unclaimed,
  allowing the built-in OBS NVENC module to retain its own encoders. Existing
  profiles using IDs owned by the built-in module must explicitly select the
  Kepler encoder when that is desired.

- Make the HEVC build option effective independently of libobs, register only
  detected and enabled codecs (including compatibility IDs), and verify that
  the selected encoder session supports the requested codec. HEVC recording
  still requires validation on capable hardware.

- Detect NVENC support reliably and handle missing, failed or invalid capability
  tester responses; keep the tester beside the plugin.
- Respect capability-query failures and selected look-ahead and adaptive
  quantization settings.
- Balance CUDA context and resource lifetimes and release registered resources
  before destroying the encoder session.
- Handle failed Direct3D 11 keyed mutex acquisition and release.
- Preserve CQVBR rate-control settings on reconfiguration and queue timestamps
  only after NVENC accepts a frame.
- Resolve optional OBS texture API symbols dynamically and validate sequence
  header retrieval and payload sizes.

### Windows compatibility and packaging

- Windows x64 only. OBS Studio stopped supporting 32-bit builds in version 28;
  this plugin targets OBS Studio 31 and later. Windows ARM64 is not targeted.
- NVENC API 11.0 is the default (Windows driver requirement: 456.71); the
  optional API 11.1 build requires driver 471.41. These are API requirements,
  not guarantees of support for every GPU or driver combination.
- Keep the plugin DLL, capability tester and data directory together in the
  correct layout. Use a clean staging directory when changing layouts or SDK.
- Release artifacts and checksums will be generated after validation; do not
  mix binaries from different API builds.

### Validation status

- Windows x64, Visual Studio 2026, GTX 660 Ti and OBS 33.0.3: H.264 detection
  and recording tested with the API 11.0 build on drivers 456.71 and 475.14
  (driver NVENC API 11.0 and 11.1 respectively). Both the legacy alias and
  the new Kepler encoder ID recorded successfully on this hardware.
- Linux-hosted mock/regression suites passed with API 11.0 and API 11.1
  headers. Linux CI builds passed; real Linux GPU recording is not homologated.
- HEVC recording, a build targeting API 11.1 on real hardware, and
  simultaneous coexistence with the official NVENC module on a compatible
  GPU still require physical validation. macOS and Windows x86/ARM64 are
  not release targets.
- Final clean build, packaging and review of the release draft remain pending.

### Credits

- Original plugin: RanAwaySuccessfully; based on the OBS Project's obs-nvenc
  implementation and OBS plugin template.
- Fork maintenance, review, Windows compilation and validation: Fabiano Silva
  (fabianosrc).
- Implementation assistance, regression tests and technical review: ChatGPT
  (OpenAI).
