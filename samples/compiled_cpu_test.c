/* Original freestanding ARM64 test; no Nintendo SDK or game code. */
typedef signed char s8;
__attribute__((noinline)) static int sum(const volatile s8 *p, unsigned n) {
    int total = 0;
    for (unsigned i = 0; i < n; ++i) total += p[i];
    return total;
}
void guest_main(void) {
    volatile s8 values[5];
    values[0] = -8; values[1] = 20; values[2] = -3;
    values[3] = 31; values[4] = 5;
    register long result __asm__("x0") = sum(values, 5);
    __asm__ volatile("svc #7" : : "r"(result) : "memory");
    __builtin_unreachable();
}
