# NVENC detection regression tests (Linux)

The tests exercise the plugin's actual detection function using the OBS 31.1.1 POSIX pipe, configuration parser, strings and allocator. The module path, profiling and NVENC library presence are supplied by a minimal test shim. Child processes are real executables created inside a temporary directory.

The C++ harness uses the actual tester implementation and mocked CUDA/NVENC entry points. No GPU, driver or running OBS is required for these tests.

Prerequisites: GCC or Clang, Bash, GNU coreutils, and source trees with these versions:

- OBS Studio 31.1.1
- FFmpeg nv-codec-headers n11.0.10.3 (SDK 11.0) and/or n11.1.5.3 (SDK 11.1)
- SIMDe v0.8.2
- uthash v2.3.0

Run from the root of this repository:

```sh
bash tests/nvenc-detection/run-linux.sh /path/to/obs-studio \
  /path/to/nv-codec-headers/include /path/to/simde /path/to/uthash/src
```

Run once with each SDK header version. The driver API tests cover 11.0, 11.1, a version below the minimum, and a failed version query. The mocked encoder session also validates the API and structure versions. The runner exits nonzero on the first failure. These tests do not replace an OBS integration test on Windows/Linux with a real Kepler GPU and compatible driver.

The SDK selection tests exercise the actual CMake finder (CMake 3.28+, C
compiler, no OBS or GPU required). They verify that switching between SDKs
rebuilds with the chosen headers despite conflicting dependency includes and
stale cache values, and that invalid selections are rejected.

```sh
bash tests/nvenc-detection/run-sdk-selection.sh \
  /path/to/nv-codec-headers-11.0/include /path/to/nv-codec-headers-11.1/include
```

The same runner also tests the encoder's capability queries and preset-derived
options with a mocked NVENC API. It checks that failed queries never enable an
unknown capability, that standard Lookahead/AQ settings override preset flags,
and that supported, enabled Lookahead preserves its buffering calculation.
These tests do not measure GPU throughput or audio/video synchronization.

The HEVC regression runner compiles the actual encoder, compatibility,
properties and registration translation units with HEVC enabled and disabled
(including a conflicting libobs `ENABLE_HEVC` definition). It exercises the
actual registration and module-probe code using mock OBS registration and
synthetic capability results, with and without optional FFmpeg aliases. It
also tests actual session GUID validation with mocked NVENC entry points,
including a different GPU that cannot encode the requested codec.

```sh
bash tests/nvenc-detection/run-hevc.sh /path/to/obs-studio \
  /path/to/nv-codec-headers/include /path/to/simde /path/to/uthash/src
```

Run with both SDKs. These are source-level and mocked API tests; they do not
replace CMake builds or H.264/HEVC recording on actual hardware.


The registration tests link the actual plugin module load/post-load callbacks
and registration code with a mock OBS registry. They cover both module load
orders, existing native IDs, partial native codec support, aliases with and
without the optional FFmpeg IDs, repeated post-load calls, and failed module
loads. The rerouting tests exercise the real compatibility settings migration
and shared fallback route to Kepler-owned IDs, independently of native IDs.
Actual OBS coexistence on a GPU capable of loading both encoders still requires
hardware validation.
