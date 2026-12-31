/*
 * Host unit tests for debug_uart.c and harness_uart.c, run against the fake
 * USART in tests/stubs/main.h. `make test` builds this once per combination
 * of DEBUG_UART_ENABLE and HARNESS_UART_ENABLE.
 */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "debug_uart.h"
#include "harness_uart.h"
#include "main.h"

static int failures;

#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
            failures++;                                                 \
        }                                                               \
    } while (0)

#define RX_ERRORS (USART_ISR_ORE | USART_ISR_FE | USART_ISR_NE | USART_ISR_PE)

int irq_off_depth;

static USART_TypeDef usart_debug;
static USART_TypeDef usart_harness;
UART_HandleTypeDef huart_debug = {&usart_debug};
UART_HandleTypeDef huart_harness = {&usart_harness};

static void debug_irq(void) { debug_uart_irq_handler(); }
static void harness_irq(void) { harness_uart_irq_handler(); }

/* Run the port's IRQ until it disarms itself or max_bytes have gone out.
 * Returns the number of bytes sent; out is NUL-terminated. */
static size_t drain(USART_TypeDef *u, void (*irq)(void), char *out, size_t max_bytes)
{
    size_t n = 0;

    while (n < max_bytes && (u->CR1 & USART_CR1_TXEIE_TXFNFIE) != 0u) {
        u->ISR |= USART_ISR_TXE_TXFNF;
        irq();
        if ((u->CR1 & USART_CR1_TXEIE_TXFNFIE) != 0u) {
            out[n++] = (char)u->TDR;
        }
    }
    out[n] = '\0';
    return n;
}

static char dbg[4096];
static char har[4096];

static void drain_all(void)
{
    drain(&usart_debug, debug_irq, dbg, sizeof(dbg) - 1u);
    drain(&usart_harness, harness_irq, har, sizeof(har) - 1u);
}

static void check_ports(const char *expected)
{
    drain_all();
    CHECK(strcmp(dbg, DEBUG_UART_ENABLE ? expected : "") == 0);
    CHECK(strcmp(har, HARNESS_UART_ENABLE ? expected : "") == 0);
    CHECK(irq_off_depth == 0);
}

static void test_lines_mirrored(void)
{
    debug_printf("\r\nPDU start\r\n");
    debug_printf("t=%lu ctrl=0x%02X%s\r\n", 500ul, 0x05u, "(timeout)");
    debug_printf("  I_total=%lumA pgood=%u\r\n", 1233ul, 1u);
    check_ports("\r\nPDU start\r\n"
                "t=500 ctrl=0x05(timeout)\r\n"
                "  I_total=1233mA pgood=1\r\n");

    debug_printf("%s", "");
    check_ports("");
}

static void test_long_line_truncated_alike(void)
{
    char longline[200];
    char expected[128];

    memset(longline, 'x', sizeof(longline) - 1u);
    longline[sizeof(longline) - 1u] = '\0';
    memset(expected, 'x', sizeof(expected) - 1u);
    expected[sizeof(expected) - 1u] = '\0';

    debug_printf("%s", longline);
    check_ports(expected);
}

/* Many times round the buffer, always the same bytes in the same order. */
static void test_ring_wraps(void)
{
    char expected[64];

    for (unsigned i = 0; i < 500u; i++) {
        snprintf(expected, sizeof(expected), "line %u of the wrap test\r\n", i);
        debug_printf("line %u of the wrap test\r\n", i);
        check_ports(expected);
    }
}

#if HARNESS_UART_ENABLE
/* The transmitter never raises TXE: every write still returns, whole lines
 * are kept until the buffer is full, and the rest are dropped. */
static void test_harness_drops_when_full(void)
{
    const char line[] = "0123456789abcdef0123456789abcd\r\n";   /* 32 bytes */
    const size_t len = sizeof(line) - 1u;
    const size_t fits = HARNESS_UART_BUFFER_SIZE / len;

    CHECK(len == 32u && HARNESS_UART_BUFFER_SIZE % len == 0u);
    for (unsigned i = 0; i < 10000u; i++) {
        harness_uart_write(line, (int)len);
    }
    CHECK(irq_off_depth == 0);

    /* Full: not even one byte is taken. */
    harness_uart_write("!", 1);

    CHECK(drain(&usart_harness, harness_irq, har, sizeof(har) - 1u) == HARNESS_UART_BUFFER_SIZE);
    for (size_t i = 0; i < fits; i++) {
        CHECK(memcmp(&har[i * len], line, len) == 0);
    }

    /* Room again: output resumes with the next line. */
    harness_uart_write("back\r\n", 6);
    drain(&usart_harness, harness_irq, har, sizeof(har) - 1u);
    CHECK(strcmp(har, "back\r\n") == 0);
}

/* A line that does not fit is dropped whole, a shorter one still fits. */
static void test_harness_drops_whole_lines(void)
{
    char fill[HARNESS_UART_BUFFER_SIZE - 4u];
    char oversize[HARNESS_UART_BUFFER_SIZE + 1u];

    memset(fill, 'f', sizeof(fill));
    memset(oversize, 'o', sizeof(oversize));

    harness_uart_write(fill, (int)sizeof(fill));
    harness_uart_write("12345", 5);
    harness_uart_write("1234", 4);
    CHECK(drain(&usart_harness, harness_irq, har, sizeof(har) - 1u) == HARNESS_UART_BUFFER_SIZE);
    CHECK(strcmp(&har[sizeof(fill)], "1234") == 0);

    harness_uart_write(oversize, (int)sizeof(oversize));
    harness_uart_write("x", 0);
    harness_uart_write("x", -1);
    CHECK((usart_harness.CR1 & USART_CR1_TXEIE_TXFNFIE) == 0u);
    CHECK(drain(&usart_harness, harness_irq, har, sizeof(har) - 1u) == 0u);
}

/* Bytes and line errors on RX change nothing: flags are cleared, no other
 * interrupt or the receiver gets enabled, and the output is unaffected. */
static void test_harness_ignores_rx(void)
{
    const uint32_t clear_all = USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NECF | USART_ICR_PECF;

    /* Idle port. */
    for (unsigned b = 0; b < 256u; b++) {
        usart_harness.RDR = b;
        usart_harness.ISR = USART_ISR_TXE_TXFNF | USART_ISR_RXNE_RXFNE | RX_ERRORS;
        usart_harness.ICR = 0u;
        usart_harness.TDR = 0xFFFFu;
        harness_irq();
        CHECK(usart_harness.ICR == clear_all);
        CHECK(usart_harness.CR1 == 0u);
        CHECK(usart_harness.TDR == 0xFFFFu);        /* no echo */
    }

    /* While sending. */
    harness_uart_write("abc\r\n", 5);
    CHECK(usart_harness.CR1 == USART_CR1_TXEIE_TXFNFIE);
    usart_harness.ISR = 0u;
    usart_harness.ISR |= USART_ISR_RXNE_RXFNE | RX_ERRORS;
    usart_harness.TDR = 0xFFFFu;
    harness_irq();                                  /* TXE clear: nothing sent */
    CHECK(usart_harness.TDR == 0xFFFFu);
    drain(&usart_harness, harness_irq, har, sizeof(har) - 1u);
    CHECK(strcmp(har, "abc\r\n") == 0);
    CHECK(usart_harness.CR1 == 0u);
    usart_harness.ISR = 0u;
}
#endif

#if DEBUG_UART_ENABLE && HARNESS_UART_ENABLE
/* A stuck port loses only its own lines. */
static void test_ports_independent(void)
{
    char expected[64];

    for (unsigned i = 0; i < 200u; i++) {           /* harness never drained */
        snprintf(expected, sizeof(expected), "debug keeps going %u\r\n", i);
        debug_printf("debug keeps going %u\r\n", i);
        drain(&usart_debug, debug_irq, dbg, sizeof(dbg) - 1u);
        CHECK(strcmp(dbg, expected) == 0);
    }
    drain_all();
    CHECK(strncmp(har, "debug keeps going 0\r\n", 21) == 0);
    CHECK(strlen(har) <= HARNESS_UART_BUFFER_SIZE);
    CHECK(har[strlen(har) - 1u] == '\n');

    for (unsigned i = 0; i < 200u; i++) {           /* debug never drained */
        snprintf(expected, sizeof(expected), "harness keeps going %u\r\n", i);
        debug_printf("harness keeps going %u\r\n", i);
        drain(&usart_harness, harness_irq, har, sizeof(har) - 1u);
        CHECK(strcmp(har, expected) == 0);
    }
    drain_all();
    CHECK(strlen(dbg) <= DEBUG_UART_BUFFER_SIZE);
}
#endif

int main(void)
{
    test_lines_mirrored();
    test_long_line_truncated_alike();
    test_ring_wraps();
#if HARNESS_UART_ENABLE
    test_harness_drops_when_full();
    test_harness_drops_whole_lines();
    test_harness_ignores_rx();
#endif
#if DEBUG_UART_ENABLE && HARNESS_UART_ENABLE
    test_ports_independent();
#endif

    if (failures != 0) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("All UART console tests passed (debug=%d harness=%d)\n",
           DEBUG_UART_ENABLE, HARNESS_UART_ENABLE);
    return 0;
}
