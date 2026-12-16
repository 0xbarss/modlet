# Changelog

## [Unreleased]

### Added

- Client transaction cancellation with an explicit `CANCELLED` state and documented timeout,
  retry, and late-response semantics.
- FC `0x16` Mask Write Register codecs and server support using the holding-register read and
  single-register write callbacks.
