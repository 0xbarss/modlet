# Benchmark Results

This page records one local run of the opt-in codec benchmarks. It is an illustrative snapshot,
not a performance target or a promise about other hardware. The benchmark uses `clock()` process
CPU time, fixed inputs, warmup iterations, and a checksum to keep each measured operation
observable. Results include loop and checksum overhead; compare only runs made on the same
machine and toolchain.

## Local snapshot

- **Date:** 2026-12-16
- **Source revision:** `5b38729`
- **Workload:** 100,000 measured iterations per repetition, five repetitions, plus 1,000 warmups
  for each case
- **Build:** Release, GCC 16.2.1, CMake 4.5.0, all default RTU/TCP features enabled
- **System:** EndeavourOS x86_64, Linux `7.3.4-arch1-2`, Intel Core i7-1165G7 (4 cores, 8
  logical CPUs)

| Benchmark | Median operations/s | Repetition range | Checksum per repetition |
|---|---:|---:|---:|
| `read_registers_request_roundtrip` | 52.659 M | 46.577-54.259 M | 478500000 |
| `read_registers_response_roundtrip` | 4.219 M | 3.953-4.248 M | 3190200000 |
| `crc16_256_bytes` | 0.440 M | 0.438-0.442 M | 3007300000 |
| `rtu_adu_roundtrip` | 5.941 M | 5.923-5.963 M | 100000 |
| `tcp_adu_roundtrip` | 69.589 M | 69.300-70.028 M | 466100000 |

The PDU request and response entries each count one encode/decode round-trip; the RTU and TCP
entries each count one ADU encode/decode round-trip. `crc16_256_bytes` measures one CRC over a
256-byte input. The checksum is the benchmark's sum over all operations in one repetition.

## Reproduce

Run from the repository root with the same compiler and machine:

```sh
cmake -S . -B build/bench \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=gcc \
  -DBUILD_TESTING=OFF \
  -DMODLET_BUILD_BENCHMARKS=ON
cmake --build build/bench --target modlet_bench --parallel
./build/bench/modlet_bench 100000 5
```

The executable prints one CSV row per repetition, including elapsed CPU time, operations per
second, and checksum. Use the complete CSV and record compiler, CMake, OS, kernel, CPU, and commit
details when reporting a new run. CI uploads its own results and environment metadata on
`ubuntu-24.04`; those measurements are not directly comparable to this local snapshot.
