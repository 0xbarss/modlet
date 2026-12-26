#include "modlet/modlet.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define DEFAULT_ITERATIONS 100000ul
#define DEFAULT_REPETITIONS 5ul
#define WARMUP_ITERATIONS 1000ul

typedef uint32_t (*benchmark_fn)(void);

typedef struct benchmark_case {
    const char *name;
    benchmark_fn run;
} benchmark_case_t;

static uint16_t register_values[MODLET_MAX_READ_REGISTERS];
static uint8_t input_bytes[256];

static void check_status(const char *operation, modlet_err_t status) {
    if (status != MODLET_OK) {
        fprintf(stderr, "%s failed: %d\n", operation, (int)status);
        exit(EXIT_FAILURE);
    }
}

static uint32_t benchmark_read_registers_request(void) {
    const modlet_read_registers_request_t request = {MODLET_FC_READ_HOLDING_REGISTERS, 0x1234u,
                                                     MODLET_MAX_READ_REGISTERS};
    modlet_read_registers_request_t decoded;
    uint8_t buffer[5];
    size_t len;

    check_status("read-registers request encode",
                 modlet_read_registers_request_encode(&request, buffer, sizeof(buffer), &len));
    if (len != sizeof(buffer)) {
        fprintf(stderr, "read-registers request encoded an unexpected length\n");
        exit(EXIT_FAILURE);
    }
    check_status("read-registers request decode",
                 modlet_read_registers_request_decode(buffer, len, &decoded));
    if (decoded.function != request.function || decoded.start != request.start ||
        decoded.quantity != request.quantity) {
        fprintf(stderr, "read-registers request round-trip mismatch\n");
        exit(EXIT_FAILURE);
    }
    return (uint32_t)decoded.start + decoded.quantity;
}

static uint32_t benchmark_read_registers_response(void) {
    const modlet_read_registers_response_t response = {MODLET_FC_READ_HOLDING_REGISTERS,
                                                       MODLET_MAX_READ_REGISTERS, register_values};
    modlet_read_registers_response_t decoded;
    uint16_t decoded_values[MODLET_MAX_READ_REGISTERS];
    uint8_t buffer[MODLET_MAX_PDU];
    size_t len;

    check_status("read-registers response encode",
                 modlet_read_registers_response_encode(&response, buffer, sizeof(buffer), &len));
    check_status("read-registers response decode",
                 modlet_read_registers_response_decode(buffer, len, &decoded, decoded_values,
                                                       MODLET_MAX_READ_REGISTERS));
    if (decoded.function != response.function || decoded.quantity != response.quantity ||
        decoded_values[0] != register_values[0] ||
        decoded_values[MODLET_MAX_READ_REGISTERS - 1u] !=
            register_values[MODLET_MAX_READ_REGISTERS - 1u]) {
        fprintf(stderr, "read-registers response round-trip mismatch\n");
        exit(EXIT_FAILURE);
    }
    return (uint32_t)decoded_values[0] + decoded_values[MODLET_MAX_READ_REGISTERS - 1u];
}

#if MODLET_ENABLE_RTU
static uint32_t benchmark_rtu_adu(void) {
    const uint8_t pdu_bytes[] = {MODLET_FC_READ_HOLDING_REGISTERS, 0x12u, 0x34u, 0x00u, 0x7Du};
    const modlet_pdu_t pdu = {pdu_bytes, sizeof(pdu_bytes)};
    modlet_rtu_adu_t decoded;
    uint8_t buffer[MODLET_MAX_RTU_ADU];
    size_t len;

    check_status("RTU ADU encode", modlet_rtu_adu_encode(1u, &pdu, buffer, sizeof(buffer), &len));
    check_status("RTU ADU decode", modlet_rtu_adu_decode(buffer, len, &decoded));
    if (decoded.unit != 1u || decoded.pdu.len != pdu.len || decoded.pdu.data[0] != pdu_bytes[0] ||
        decoded.pdu.data[pdu.len - 1u] != pdu_bytes[4]) {
        fprintf(stderr, "RTU ADU round-trip mismatch\n");
        exit(EXIT_FAILURE);
    }
    return (uint32_t)decoded.unit + modlet_crc16(buffer, len);
}
#endif

#if MODLET_ENABLE_TCP
static uint32_t benchmark_tcp_adu(void) {
    const uint8_t pdu_bytes[] = {MODLET_FC_READ_HOLDING_REGISTERS, 0x12u, 0x34u, 0x00u, 0x7Du};
    const modlet_pdu_t pdu = {pdu_bytes, sizeof(pdu_bytes)};
    modlet_tcp_adu_t decoded;
    uint8_t buffer[MODLET_MAX_TCP_ADU];
    size_t len;

    check_status("TCP ADU encode",
                 modlet_tcp_adu_encode(0x1234u, 1u, &pdu, buffer, sizeof(buffer), &len));
    check_status("TCP ADU decode", modlet_tcp_adu_decode(buffer, len, &decoded));
    if (decoded.transaction_id != 0x1234u || decoded.unit != 1u || decoded.pdu.len != pdu.len ||
        decoded.pdu.data[0] != pdu_bytes[0] || decoded.pdu.data[pdu.len - 1u] != pdu_bytes[4]) {
        fprintf(stderr, "TCP ADU round-trip mismatch\n");
        exit(EXIT_FAILURE);
    }
    return (uint32_t)decoded.transaction_id + decoded.unit;
}
#endif

#if MODLET_ENABLE_RTU
static uint32_t benchmark_crc16(void) {
    return modlet_crc16(input_bytes, sizeof(input_bytes));
}

static uint32_t benchmark_crc16_bitwise(void) {
    return modlet_crc16_bitwise(input_bytes, sizeof(input_bytes));
}

static uint32_t benchmark_crc16_nibble(void) {
    return modlet_crc16_nibble(input_bytes, sizeof(input_bytes));
}

static uint32_t benchmark_crc16_table(void) {
    return modlet_crc16_table(input_bytes, sizeof(input_bytes));
}
#endif

static unsigned long parse_count(const char *value, const char *name) {
    char *end;
    unsigned long count;

    if (value[0] == '-') {
        fprintf(stderr, "invalid %s: %s\n", name, value);
        exit(EXIT_FAILURE);
    }
    errno = 0;
    count = strtoul(value, &end, 10);
    if (errno == ERANGE || end == value || *end != '\0' || count == 0ul || count > UINT_MAX) {
        fprintf(stderr, "invalid %s: %s\n", name, value);
        exit(EXIT_FAILURE);
    }
    return count;
}

static void run_benchmark(const benchmark_case_t *benchmark, unsigned long iterations,
                          unsigned long repetitions) {
    unsigned long repeat;
    unsigned long i;

    for (i = 0ul; i < WARMUP_ITERATIONS; i++) {
        (void)benchmark->run();
    }

    for (repeat = 1ul; repeat <= repetitions; repeat++) {
        clock_t start = clock();
        clock_t end;
        double elapsed;
        double operations_per_second;
        uint64_t checksum = 0u;

        if (start == (clock_t)-1) {
            fprintf(stderr, "clock() failed\n");
            exit(EXIT_FAILURE);
        }
        for (i = 0ul; i < iterations; i++) {
            checksum += benchmark->run();
        }
        end = clock();
        if (end == (clock_t)-1 || end <= start) {
            fprintf(stderr, "benchmark timer resolution was insufficient\n");
            exit(EXIT_FAILURE);
        }

        elapsed = (double)(end - start) / (double)CLOCKS_PER_SEC;
        operations_per_second = (double)iterations / elapsed;
        printf("%s,%lu,%lu,%.9f,%.2f,%llu\n", benchmark->name, repeat, iterations, elapsed,
               operations_per_second, (unsigned long long)checksum);
    }
}

int main(int argc, char **argv) {
    const benchmark_case_t benchmarks[] = {
        {"read_registers_request_roundtrip", benchmark_read_registers_request},
        {"read_registers_response_roundtrip", benchmark_read_registers_response},
#if MODLET_ENABLE_RTU
        {"crc16_256_bytes", benchmark_crc16},
        {"crc16_bitwise_256_bytes", benchmark_crc16_bitwise},
        {"crc16_nibble_256_bytes", benchmark_crc16_nibble},
        {"crc16_table_256_bytes", benchmark_crc16_table},
        {"rtu_adu_roundtrip", benchmark_rtu_adu},
#endif
#if MODLET_ENABLE_TCP
        {"tcp_adu_roundtrip", benchmark_tcp_adu},
#endif
    };
    const unsigned long iterations =
        argc > 1 ? parse_count(argv[1], "iteration count") : DEFAULT_ITERATIONS;
    const unsigned long repetitions =
        argc > 2 ? parse_count(argv[2], "repetition count") : DEFAULT_REPETITIONS;
    size_t i;

    if (argc > 3) {
        fprintf(stderr, "usage: %s [iterations [repetitions]]\n", argv[0]);
        return EXIT_FAILURE;
    }
    for (i = 0u; i < sizeof(register_values) / sizeof(register_values[0]); i++) {
        register_values[i] = (uint16_t)(i * 257u + 17u);
    }
    for (i = 0u; i < sizeof(input_bytes); i++) {
        input_bytes[i] = (uint8_t)(i * 37u + 11u);
    }

    puts("benchmark,repeat,iterations,cpu_seconds,operations_per_second,checksum");
    for (i = 0u; i < sizeof(benchmarks) / sizeof(benchmarks[0]); i++) {
        run_benchmark(&benchmarks[i], iterations, repetitions);
    }
    return EXIT_SUCCESS;
}
