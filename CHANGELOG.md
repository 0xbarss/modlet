# Changelog

## [Unreleased]

## [0.2.0] - 2026-12-16

### Added

- FC `0x17` Read/Write Multiple Registers codecs and server dispatch, with client example,
  fuzzing, and interoperability coverage.
- FC `0x2B`/`0x0E` Read Device Identification using an application-provided object table.
- FC `0x16` Mask Write Register codecs and server support using existing register callbacks.
- FC `0x14` Read File Record and FC `0x15` Write File Record codecs and server callbacks.
- Default-on CMake and public compile-time switches for independent client, server, RTU, and TCP
  selection, with reduced-feature configuration tests.
- Client transaction cancellation and documented timeout, retry, and late-response semantics.
- CMake package exports and release archives with checksums.
- Reproducible codec benchmarks and expanded protocol conformance, fuzzing, and interoperability
  coverage.

### Changed

- Build examples for single-transport configurations.
- Update the example server's reported device revision to `0.2.0`.
- Validate response capacity before invoking server callbacks that may modify application state.
- Define server unit routing, RTU broadcast behavior, malformed-frame recovery, context ownership,
  concurrency, callback reentrancy, and compatibility policy.
- Install the tracked documentation set under `share/doc/modlet/docs` and refresh versioned
  protocol and verification information.

### Fixed

- Process supported FC `0x16` writes addressed to RTU broadcast unit `0` without replying.
