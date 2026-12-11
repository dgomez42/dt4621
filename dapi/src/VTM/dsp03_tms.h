/* TMS32010 DSP interpreter (semantics follow MAME's tms320c1x core, BSD-3). */
#ifndef DSP03_TMS_H
#define DSP03_TMS_H
#include <stdint.h>

typedef struct {
    uint16_t pc, str, treg, ar[2], stack[4];
    uint32_t acc, preg;
    uint16_t ram[256];
    const uint16_t *rom;      /* 4K words */
    int intf;                 /* pending interrupt */
    uint16_t last_op;
    unsigned memaccess;
    uint16_t (*in)(void *ctx, int port);
    void (*out)(void *ctx, int port, uint16_t v);
    int (*bio)(void *ctx);    /* nonzero = asserted (bioz branches) */
    void *ctx;
    /* Headroom for the synthesizer's filter section (see tms32010.c). wide_lo..wide_hi is the program
       range run with wide registers; at limit_pc the word at limit_addr goes through a peak limiter. */
    uint16_t wide_lo, wide_hi, limit_pc, limit_addr;
    int64_t wacc, wpreg;
    int32_t wtreg;
    int32_t wram[256];
    uint8_t wvalid[256];
    int32_t lim_gain;         /* Q12, 4096 = unity */
} tms32010;

void tms32010_reset(tms32010 *d);
int  tms32010_step(tms32010 *d);   /* returns machine cycles */
/* Enable the filter-section headroom for a program range (0,0 = off). */
void tms32010_set_headroom(tms32010 *d, uint16_t lo, uint16_t hi, uint16_t limit_pc, uint16_t limit_addr);
void tms32010_irq(tms32010 *d);    /* latch an interrupt request */
#endif
