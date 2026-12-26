# modlet Documentation Index

Entry point to all `modlet` documentation. Choose the path that matches what you want to do:

## I want to install and connect

| Goal | Page |
|:---|:---|
| Build the library and run the test suite | [Quick Start](../README.md#quick-start) |
| Install for a consumer project (`find_package`) | [Public API](reference/api.md) |
| Run the TCP server and client examples | [Quick Start](../README.md#quick-start) |
| Build a bare-metal RTU server for Cortex-M | [Quick Start](getting-started/quickstart.md) |
| Cross-compile-check for ARM bare-metal | [Quick Start](getting-started/quickstart.md) |

## I want to understand the design

| Goal | Page |
|:---|:---|
| Layered core/edge architecture, client state machine, server invariants | [Architecture & Design](concepts/architecture.md) |
| RTU and TCP/MBAP framing, PDU formats, limits, exception/broadcast rules | [Modbus Wire Protocol](reference/protocol.md) |
| Rationale and trade-offs for zero-allocation codecs, transport injection, protocol handling | [Engineering & Architectural Decisions](decisions.md) |
| Source/API and wire-compatibility guarantees, versioning, removal notices | [Compatibility and Deprecation](reference/compatibility.md) |
| Release tag requirements, release packages, checksums | [Releases](releases.md) |

## I want to use the API

| Goal | Page |
|:---|:---|
| CMake package use, feature selection, ownership, errors, client flow, server callbacks | [Public API](reference/api.md) |
| Recorded local codec performance and measurement environment | [Benchmark Results](benchmarks/README.md) |
| Unity unit suites, sanitizers, libFuzzer targets, pymodbus interop, CI jobs | [Testing, Fuzzing, and Verification](guides/testing.md) |

## I want to verify quality

| Goal | Page |
|:---|:---|
| Unit tests, sanitizers, fuzzing, pymodbus interop, coverage, ARM cross-compile | [Testing, Fuzzing, and Verification](guides/testing.md) |
| Codec benchmark results and measurement environment | [Benchmark Results](benchmarks/README.md) |
| Release history and upgrade notes | [Changelog](../CHANGELOG.md) |

## Reference (task-oriented)

| Document | Contents |
|:---|:---|
| [Architecture & Design](concepts/architecture.md) | Layered core/edge architecture, memory ownership, client state machine, server invariants |
| [Modbus Wire Protocol](reference/protocol.md) | RTU and TCP/MBAP framing, PDU formats, limits, exception/broadcast rules |
| [Public API](reference/api.md) | CMake package use, feature selection, ownership, errors, client flow, server callbacks |
| [Engineering Decisions](decisions.md) | Rationale and trade-offs for zero-allocation codecs, transport injection, protocol handling |
| [Testing, Fuzzing, and Verification](guides/testing.md) | Unity suites, sanitizers, libFuzzer targets, pymodbus interop, CI jobs |
| [Compatibility and Deprecation](reference/compatibility.md) | Source/API and wire-compatibility guarantees, versioning, removal notices |
| [Benchmark Results](benchmarks/README.md) | Recorded local codec performance and measurement environment |
| [Releases](releases.md) | Tag requirements, release packages, and checksums |
| [Changelog](../CHANGELOG.md) | Unreleased changes and release history |

## I have a problem

| Symptom | Page |
|:---|:---|
| Build, serial, TCP, or link failures | [Troubleshooting & FAQ](troubleshooting.md) |

---

*Documentation for `modlet` — an allocation-free Modbus RTU/TCP library in C99.*
