# Changelog

## [Unreleased]

### Added

- Documented source/API and wire-compatibility guarantees, versioning, and deprecation rules.
- Default-on CMake and public compile-time switches for independent client, server, RTU, and TCP
  selection, with adapter exclusion and configuration-matrix tests.
- Client transaction cancellation with an explicit `CANCELLED` state and documented timeout,
  retry, and late-response semantics.
- FC `0x16` Mask Write Register codecs and server support using the holding-register read and
  single-register write callbacks.
- FC `0x14` Read File Record and FC `0x15` Write File Record codecs and server callbacks.

### Changed

- Install the tracked documentation set under `share/doc/modlet/docs` so packaged README links
  resolve, and refresh supported-function and verification details.
- Documented server unit-address filtering, broadcast handling, and malformed-frame behavior.
- Validate complete read-response capacity before invoking server read callbacks.
- Document context concurrency, callback reentrancy, and borrowed configuration lifetimes.
