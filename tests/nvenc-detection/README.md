# NVENC detection regression tests (Linux)

The tests exercise the plugin's actual detection function using the OBS 31.1.1 POSIX pipe, configuration parser, strings and allocator. The module path, profiling and NVENC library presence are supplied by a minimal test shim. Child processes are real executables created inside a temporary directory.

The C++ harness uses the actual tester implementation and mocked CUDA/NVENC entry points. No GPU, driver or running OBS is required for these tests.

Prerequisites: GCC or Clang, Bash, GNU coreutils, and source trees with these versions:

- OBS Studio 31.1.1
- FFmpeg nv-codec-headers n11.1.5.3 (SDK 11.1)
- SIMDe v0.8.2
- uthash v2.3.0

Run from the root of this repository:

```sh
bash tests/nvenc-detection/run-linux.sh /path/to/obs-studio \
  /path/to/nv-codec-headers/include /path/to/simde /path/to/uthash/src
```

The runner exits nonzero on the first failure. These tests do not replace an OBS integration test on Windows/Linux with a real Kepler GPU and compatible driver.
