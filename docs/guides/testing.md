# Testing, Fuzzing, and Verification Strategy

`modlet` is verified through unit tests (Unity), runtime sanitizers (ASan/UBSan), static analysis, libFuzzer harnesses, `pymodbus` interoperability testing, code coverage, and ARM Cortex-M0+ cross-compilation.

---

## 1. Quick Commands

```bash
# Standard Debug build + full CTest suite
make test

# Equivalent CMake commands
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
ctest --test-dir build --output-on-failure

# AddressSanitizer + UndefinedBehaviorSanitizer build
cmake -S . -B build/san -DCMAKE_BUILD_TYPE=Debug -DMODLET_SANITIZE=ON
cmake --build build/san --parallel
ctest --test-dir build/san --output-on-failure
```

## 2. Reproducible Benchmarks (`benchmarks/`)

The standalone benchmark executable measures read-register request/response round-trips and, when enabled, RTU CRC/ADU and TCP ADU round-trips. It reports process CPU time, operations per second, and a checksum as CSV; the fixed inputs and workload make runs comparable. Timings include benchmark-loop and checksum overhead and should only be compared on the same machine and toolchain. There is no performance pass/fail threshold.

Run the CI workload from a clean checkout:

```bash
cmake -S . -B build/bench \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=gcc \
  -DBUILD_TESTING=OFF \
  -DMODLET_BUILD_BENCHMARKS=ON
cmake --build build/bench --target modlet_bench --parallel
./build/bench/modlet_bench 100000 5
```

The two optional arguments are iterations per repetition and the repetition count; defaults are `100000` and `5`. The CI job runs on `ubuntu-24.04` and uploads its CSV output with the exact configure/build/run commands, commit SHA, OS details, CPU information, CMake version, GCC version, and kernel information. Record the same metadata when collecting local results. This records the environment and workload but does not make different CPUs or compiler versions directly comparable.

The [recorded benchmark snapshot](../benchmarks/README.md) lists one local run, its environment, medians,
and repetition ranges. Treat these numbers as an example measurement, not a performance
guarantee.

---

## 3. Unit Test Suites (`tests/`)

The CMake test suite uses **Unity v2.7.0** (fetched via `FetchContent`) and builds 19 Unity test
executables with `-Wall -Wextra -Wpedantic -Werror`. CTest also runs a feature-configuration
probe and the reduced-feature build matrix, for 21 registered checks in the default configuration.

| CTest Name | Source | Scope Covered |
| :--- | :--- | :--- |
| `bytes` | [tests/test_bytes.c](https://github.com/0xbarss/modlet/blob/main/tests/test_bytes.c) | Big-endian 16-bit load/store round-trips and boundary safety. |
| `crc16` | [tests/test_crc16.c](https://github.com/0xbarss/modlet/blob/main/tests/test_crc16.c) | CRC-16/MODBUS reference vectors and length boundaries. |
| `cursor` | [tests/test_cursor.c](https://github.com/0xbarss/modlet/blob/main/tests/test_cursor.c) | Reader/writer bounds, sticky error state, capacity checks. |
| `pdu_read_registers` | [tests/test_pdu_read_registers.c](https://github.com/0xbarss/modlet/blob/main/tests/test_pdu_read_registers.c) | FC `03`/`04` encode/decode, quantity limits, address wraparound. |
| `pdu_read_bits` | [tests/test_pdu_read_bits.c](https://github.com/0xbarss/modlet/blob/main/tests/test_pdu_read_bits.c) | FC `01`/`02` bit packing, padding-bit clearing, quantity limits. |
| `pdu_write_single` | [tests/test_pdu_write_single.c](https://github.com/0xbarss/modlet/blob/main/tests/test_pdu_write_single.c) | FC `05`/`06` coil value validation (`0x0000`/`0xFF00`) and echo responses. |
| `pdu_mask_write_register` | [tests/test_pdu_mask_write_register.c](https://github.com/0xbarss/modlet/blob/main/tests/test_pdu_mask_write_register.c) | FC `16` request/response encoding and decoding, exact seven-byte layout, every truncated prefix, overlong PDUs, and buffer/null handling. |
| `pdu_write_multiple` | [tests/test_pdu_write_multiple.c](https://github.com/0xbarss/modlet/blob/main/tests/test_pdu_write_multiple.c) | FC `0F`/`10` byte counts, padding bits, quantity/address bounds. |
| `pdu_read_write_registers` | [tests/test_pdu_read_write_registers.c](https://github.com/0xbarss/modlet/blob/main/tests/test_pdu_read_write_registers.c) | FC `17` request/response encode and decode, minimum/maximum quantities, final-address boundary, byte counts, and every truncated prefix. |
| `pdu_device_id` | [tests/test_pdu_device_id.c](https://github.com/0xbarss/modlet/blob/main/tests/test_pdu_device_id.c) | FC `2B`/`0E` read-code, conformity, and object-ID boundaries; 244-byte object and 253-byte PDU limits; continuation fields, object ordering, malformed lengths, and every truncated prefix. |
| `pdu_read_file_record` | [tests/test_pdu_read_file_record.c](https://github.com/0xbarss/modlet/blob/main/tests/test_pdu_read_file_record.c) | FC `14` request/response layouts, record ranges, reference type, malformed subresponses, and aggregate PDU limits. |
| `pdu_write_file_record` | [tests/test_pdu_write_file_record.c](https://github.com/0xbarss/modlet/blob/main/tests/test_pdu_write_file_record.c) | FC `15` request/response layouts, echoed register data, record limits, malformed payloads, and output-capacity checks. |
| `validation` | [tests/test_validation.c](https://github.com/0xbarss/modlet/blob/main/tests/test_validation.c) | Function-code quantity and 16-bit address-range helpers. |
| `server` | [tests/test_server.c](https://github.com/0xbarss/modlet/blob/main/tests/test_server.c) | Dispatch, exception mapping, malformed PDU handling, scratch isolation, pre-callback capacity checks, FC `14`/`15` callback behavior and aggregate limits, FC `16` read-mask-write semantics, and FC `2B`/`0E` table validation and continuation. |
| `server_broadcast` | [tests/test_server_broadcast.c](https://github.com/0xbarss/modlet/blob/main/tests/test_server_broadcast.c) | Example server unit routing and supported RTU broadcast processing without responses. |
| `rtu` | [tests/test_rtu.c](https://github.com/0xbarss/modlet/blob/main/tests/test_rtu.c) | RTU ADU length/CRC validation, encoder unit limits (`0..247`), and decoder unit pass-through. |
| `tcp` | [tests/test_tcp.c](https://github.com/0xbarss/modlet/blob/main/tests/test_tcp.c) | TCP ADU encode/decode, malformed MBAP rejection, fragmented/coalesced stream parsing, and recovery after parser reinitialization. |
| `client` | [tests/test_client.c](https://github.com/0xbarss/modlet/blob/main/tests/test_client.c) | Non-blocking TCP/RTU lifecycles, unit/function matching, RTU broadcast, total and disabled deadlines, cancellation, restart, and late-response correlation. |
| `port` | [tests/test_port.c](https://github.com/0xbarss/modlet/blob/main/tests/test_port.c) | POSIX monotonic clock, loopback TCP, PTY serial framing and overflow discard. |

---

## 4. Fuzz Testing (`fuzz/`)

Three Clang libFuzzer harnesses run with `-fsanitize=fuzzer,address,undefined`:

- `fuzz_pdu` ([fuzz/fuzz_pdu.c](https://github.com/0xbarss/modlet/blob/main/fuzz/fuzz_pdu.c)): Exercises PDU request/response decoders (including FC `14`, `15`, `16`, `17`, and `2B`/`0E`) and `modlet_server_process` against arbitrary byte payloads.
- `fuzz_rtu` ([fuzz/fuzz_rtu.c](https://github.com/0xbarss/modlet/blob/main/fuzz/fuzz_rtu.c)): Exercises `modlet_rtu_adu_decode` and round-trip encode invariants.
- `fuzz_tcp` ([fuzz/fuzz_tcp.c](https://github.com/0xbarss/modlet/blob/main/fuzz/fuzz_tcp.c)): Exercises `modlet_tcp_adu_decode` and chunked `modlet_tcp_parser_feed` / `modlet_tcp_parser_next`.

```bash
cmake -S . -B build/fuzz -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DBUILD_TESTING=OFF -DMODLET_FUZZ=ON
cmake --build build/fuzz --parallel
for target in pdu rtu tcp; do
  ./build/fuzz/fuzz_$target -runs=50000 -max_len=4096
done
```

---

## 5. Interoperability Testing (`interop/`)

[interop/run_interop.py](https://github.com/0xbarss/modlet/blob/main/interop/run_interop.py) pairs the `modlet_interop` C binary ([interop/modlet_interop.c](https://github.com/0xbarss/modlet/blob/main/interop/modlet_interop.c)) against `pymodbus[serial]==3.16.3` (pinned in [interop/requirements.txt](https://github.com/0xbarss/modlet/blob/main/interop/requirements.txt)) over both TCP sockets and POSIX PTY serial pairs, testing `modlet` as both client and server across supported function codes, including FC `14`/`15` file records, FC `16` mask writes, and FC `2B`/`0E` identification reads.

---

## 6. CI Pipeline (`.github/workflows/ci.yml`)

Every push to `main`, pull request, and manual workflow dispatch runs eight CI jobs:

1. **`test`**: Matrix of `gcc` and `clang` with `MODLET_SANITIZE` both `OFF` and `ON`.
2. **`feature-matrix`**: Configures, builds, and runs linked probes for reduced client, server, RTU, and TCP configurations. It also builds the client and server examples in single-transport configurations, including PDU-only builds and rejection of a client with no transport.
3. **`lint`**: `clang-format --dry-run --Werror` across all C/H sources and `clang-tidy` (`clang-analyzer-*` as errors).
4. **`gcc-analyzer`**: Builds the portable core library with GCC's `-fanalyzer`, complementing Clang static analysis while avoiding platform-adapter ownership diagnostics.
5. **`benchmarks`**: Builds the opt-in Release benchmark with GCC on `ubuntu-24.04`, runs a fixed `100,000` iterations over five repetitions, and uploads CSV results plus environment metadata. Results are informational and have no timing threshold.
6. **`fuzz-smoke`**: Builds Clang libFuzzer targets and runs `50,000` iterations per target from seed corpora.
7. **`coverage`**: Builds with `--coverage -O0` and generates `gcovr` HTML/text reports over `src/`.
8. **`arm`**: Cross-compiles `libmodlet.a` with `arm-none-eabi-gcc` (`-mcpu=cortex-m0plus -mthumb -Os`) to verify bare-metal portability and code/data footprint.

The separate [release workflow](https://github.com/0xbarss/modlet/blob/main/.github/workflows/release.yml) runs for `vMAJOR.MINOR.PATCH`
tags, verifies the tag against the CMake project version, builds and installs the Release package,
smoke-tests its exported CMake targets, and publishes the Linux archive with a SHA-256 checksum.
See the [release guide](../releases.md) for the package contents and tagging requirements.
