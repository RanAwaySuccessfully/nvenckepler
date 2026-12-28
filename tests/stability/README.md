# Encoder stability regression tests

Run on Linux with GCC (or a compatible C compiler/linker), the OBS Studio
31.1.1 source tree, the pinned NVENC 11.0 or 11.1 nv-codec-headers, SIMDe
and uthash. No installed OBS application, GPU or driver is required.

    bash tests/stability/run-linux.sh /path/obs-studio /path/nv-codec-headers/include /path/simde /path/uthash/src

The CUDA and encoder tests compile the actual C translation units, replacing
driver/OBS calls with deterministic test doubles. The D3D11 test compiles the
actual last function of nvenc-d3d11.c using minimal mock COM types; it is
not a build against Windows SDK or an integration test of shared textures.

Tests cover registration/copy failures at every plane, cleanup ordering,
EOS failures, D3D11 status handling, accepted/rejected encode submissions,
rate-control reconfiguration, header validation, and per-encoder format query.
A successful test does not prove the behavior of the real driver or runtime.
The infinite D3D11 wait is intentionally unchanged; an abandoned shared
surface cannot be recreated by this plugin alone. Error handling stops the
encoder rather than pretending to have transferred ownership.

Also run tests/nvenc-detection/run-linux.sh with the same four paths.

The texture API resolver tests use separate executables with the modern
symbol, only legacy symbols, or no optional symbols. OBS 31.0.0 does not
export the modern query, so do not introduce a hard import of it.
