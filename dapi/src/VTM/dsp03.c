/* DTC-03 speech DSP as the vocal tract (built with -DDTC03DSP). TMS32010 core: semantics follow MAME (BSD-3), with the filter-section headroom and peak limiter from the DECtalk DTC-03 app. */
#if defined(DTC03DSP) || defined(DTPCDSP)
/* TMS32010 DSP interpreter. Instruction semantics ported from MAME's
 * tms320c1x core (license: BSD-3-Clause, copyright Tony La Porta). */
#include "dsp03_tms.h"
#include <string.h>

#define OV_FLAG   0x8000
#define OVM_FLAG  0x4000
#define INTM_FLAG 0x2000
#define ARP_REG   0x0100
#define DP_REG    0x0001
#define ARP   ((d->str & ARP_REG) >> 8)
#define DPg   ((d->str & DP_REG) << 7)
#define OVM   (d->str & OVM_FLAG)
#define ADDR_MASK 0x0FFF

static inline void CLR(tms32010 *d, uint16_t f) { d->str &= ~f; d->str |= 0x1efe; }
static inline void SETF(tms32010 *d, uint16_t f) { d->str |= f; d->str |= 0x1efe; }

static inline uint16_t RDRAM(tms32010 *d, unsigned a) { return d->ram[a & 0xFF]; }
static inline void WRRAM(tms32010 *d, unsigned a, uint16_t v) { d->ram[a & 0xFF] = v; d->wvalid[a & 0xFF] = 0; }

static void push_stack(tms32010 *d, uint16_t v) { d->stack[0] = d->stack[1]; d->stack[1] = d->stack[2]; d->stack[2] = d->stack[3]; d->stack[3] = v & ADDR_MASK; }
static uint16_t pop_stack(tms32010 *d) { uint16_t v = d->stack[3]; d->stack[3] = d->stack[2]; d->stack[2] = d->stack[1]; d->stack[1] = d->stack[0]; return v & ADDR_MASK; }

static void update_ar(tms32010 *d, uint8_t lo) {
    if (lo & 0x30) {
        uint16_t t = d->ar[ARP];
        if (lo & 0x20) t++;
        if (lo & 0x10) t--;
        d->ar[ARP] = (d->ar[ARP] & 0xfe00) | (t & 0x01ff);
    }
}
static void update_arp(tms32010 *d, uint8_t lo) {
    if (~lo & 0x08) { if (lo & 1) SETF(d, ARP_REG); else CLR(d, ARP_REG); }
}

static uint32_t getdata(tms32010 *d, uint8_t lo, int shift, int signext) {
    d->memaccess = (lo & 0x80) ? (d->ar[ARP] & 0xff) : (DPg | (lo & 0x7f));
    uint32_t alu = RDRAM(d, d->memaccess);
    if (signext) alu = (uint32_t)(int32_t)(int16_t)alu;
    alu <<= shift;
    if (lo & 0x80) { update_ar(d, lo); update_arp(d, lo); }
    return alu;
}
static void putdata(tms32010 *d, uint8_t lo, uint16_t v) {
    d->memaccess = (lo & 0x80) ? (d->ar[ARP] & 0xff) : (DPg | (lo & 0x7f));
    if (lo & 0x80) { update_ar(d, lo); update_arp(d, lo); }
    WRRAM(d, d->memaccess, v);
}

static inline void add_ovf(tms32010 *d, uint32_t old, uint32_t addval) {
    if ((int32_t)(~(old ^ addval) & (old ^ d->acc)) < 0) {
        SETF(d, OV_FLAG);
        if (OVM) d->acc = ((int32_t)old < 0) ? 0x80000000u : 0x7fffffffu;
    }
}
static inline void sub_ovf(tms32010 *d, uint32_t old, uint32_t subval) {
    if ((int32_t)((old ^ subval) & (old ^ d->acc)) < 0) {
        SETF(d, OV_FLAG);
        if (OVM) d->acc = ((int32_t)old < 0) ? 0x80000000u : 0x7fffffffu;
    }
}


/* ---------------------------------------------------------------- filter-section headroom
 * The DECtalk DSP programs keep the cascade resonator states and the output in 16-bit words. With
 * small or large head sizes (and some voices) the resonators' peaks exceed 16 bits, the stores wrap
 * round, and the wrapped values feed back through the filters: the "head size squawk".
 * Inside the filter section (wide_lo..wide_hi) this interpreter runs the same instructions with a
 * 64-bit accumulator/product, a 32-bit T register and 32-bit shadow copies of the words written there.
 * While every value fits in 16 bits the results are exactly the original ones; when one does not, it is
 * kept instead of wrapping. At limit_pc the output word goes through a peak limiter (gain drops at once
 * above full scale, recovers 2/4096 per sample), the same fix as in the restored DECtalk DLLs. */
void tms32010_set_headroom(tms32010 *d, uint16_t lo, uint16_t hi, uint16_t limit_pc, uint16_t limit_addr) {
    d->wide_lo = lo; d->wide_hi = hi; d->limit_pc = limit_pc; d->limit_addr = limit_addr;
    d->lim_gain = 4096; memset(d->wvalid, 0, sizeof d->wvalid);
}
static inline int16_t sat16(int64_t v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : (int16_t)v; }
static inline int32_t sat32(int64_t v) { return v > 0x7fffffffLL ? 0x7fffffff : v < -0x80000000LL ? (int32_t)0x80000000 : (int32_t)v; }
static unsigned waddr(tms32010 *d, uint8_t lo) {
    unsigned a = (lo & 0x80) ? (d->ar[ARP] & 0xff) : (DPg | (lo & 0x7f));
    d->memaccess = a;
    if (lo & 0x80) { update_ar(d, lo); update_arp(d, lo); }
    return a & 0xff;
}
static inline int32_t wrd(tms32010 *d, unsigned a) { return d->wvalid[a] ? d->wram[a] : (int16_t)d->ram[a]; }
static inline void wwr(tms32010 *d, unsigned a, int64_t v) { d->wram[a] = sat32(v); d->wvalid[a] = 1; d->ram[a] = (uint16_t)sat16(v); }
static inline void wprod(tms32010 *d, int32_t x) {
    int64_t p = (int64_t)d->wtreg * x;
    if (d->wtreg == -32768 && x == -32768) p = -0x40000000LL;     /* the TMS32010's 0x40000000 -> 0xC0000000 quirk */
    d->wpreg = p;
}
static void wsync(tms32010 *d) { d->acc = (uint32_t)sat32(d->wacc); d->preg = (uint32_t)sat32(d->wpreg); d->treg = (uint16_t)sat16(d->wtreg); }
#define BRW(cond) do { if (cond) { d->pc = d->rom[d->pc & ADDR_MASK]; return 2; } d->pc++; return 2; } while (0)
static int step_wide(tms32010 *d, uint16_t op) {
    uint8_t hi = op >> 8, lo = op & 0xFF; unsigned a;
    if (hi < 0x10) { a = waddr(d, lo); d->wacc += (int64_t)wrd(d, a) << hi; wsync(d); return 1; }
    if (hi < 0x20) { a = waddr(d, lo); d->wacc -= (int64_t)wrd(d, a) << (hi & 15); wsync(d); return 1; }
    if (hi < 0x30) { a = waddr(d, lo); d->wacc = (int64_t)wrd(d, a) << (hi & 15); wsync(d); return 1; }
    if (hi == 0x50) { a = waddr(d, lo); wwr(d, a, d->wacc); return 1; }
    if (hi >= 0x58 && hi < 0x60) { a = waddr(d, lo); wwr(d, a, (d->wacc * (1LL << (hi & 7))) >> 16); return 1; }
    switch (hi) {
    case 0x6a: a = waddr(d, lo); d->wtreg = wrd(d, a); wsync(d); return 1;                                    /* lt */
    case 0x6b: a = waddr(d, lo); d->wtreg = wrd(d, a); if (d->wvalid[a]) { d->wram[(a + 1) & 0xff] = d->wram[a]; d->wvalid[(a + 1) & 0xff] = 1; d->ram[(a + 1) & 0xff] = d->ram[a]; } else WRRAM(d, a + 1, d->ram[a]);
               d->wacc += d->wpreg; wsync(d); return 1;                                                       /* ltd */
    case 0x6c: a = waddr(d, lo); d->wtreg = wrd(d, a); d->wacc += d->wpreg; wsync(d); return 1;                  /* lta */
    case 0x6d: a = waddr(d, lo); wprod(d, wrd(d, a)); wsync(d); return 1;                                       /* mpy */
    case 0x7f:
        switch (lo & 0x1f) {
        case 0x08: if (d->wacc < 0) d->wacc = -d->wacc; wsync(d); return 1;                                     /* abs */
        case 0x09: d->wacc = 0; wsync(d); return 1;                                                          /* zac */
        case 0x0e: d->wacc = d->wpreg; wsync(d); return 1;                                                   /* pac */
        case 0x0f: d->wacc += d->wpreg; wsync(d); return 1;                                                  /* apac */
        case 0x10: d->wacc -= d->wpreg; wsync(d); return 1;                                                  /* spac */
        }
        break;
    case 0xfa: BRW(d->wacc < 0);
    case 0xfb: BRW(d->wacc <= 0);
    case 0xfc: BRW(d->wacc > 0);
    case 0xfd: BRW(d->wacc >= 0);
    case 0xfe: BRW(d->wacc != 0);
    case 0xff: BRW(d->wacc == 0);
    }
    if (hi >= 0x80 && hi <= 0x9f) { wprod(d, (int16_t)(op << 3) >> 3); wsync(d); return 1; }               /* mpyk */
    return -1;   /* not handled here: run it normally */
}
static void limit(tms32010 *d) {
    unsigned a = d->limit_addr & 0xff;
    int64_t x = wrd(d, a);
    int64_t ax = x < 0 ? -x : x;
    if (ax * d->lim_gain > 32767LL * 4096) d->lim_gain = (int32_t)(32767LL * 4096 / ax);
    d->ram[a] = (uint16_t)sat16(x * d->lim_gain / 4096); d->wvalid[a] = 0;
    if (d->lim_gain < 4096) { d->lim_gain += 2; if (d->lim_gain > 4096) d->lim_gain = 4096; }
}

void tms32010_reset(tms32010 *d) {
    d->pc = 0; d->acc = 0; d->intf = 0;
    d->str = 0;
    CLR(d, OV_FLAG | ARP_REG | DP_REG);
    SETF(d, OVM_FLAG | INTM_FLAG);
}

void tms32010_irq(tms32010 *d) { d->intf = 1; }

#define BR(cond) do { if (cond) { d->pc = d->rom[d->pc & ADDR_MASK]; return 2; } d->pc++; return 2; } while (0)

int tms32010_step(tms32010 *d) {
    if (d->intf) {
        uint16_t lo = d->last_op;
        if ((lo >> 8) != 0x6d && ((lo >> 8) & 0xe0) != 0x80 && lo != 0x7f82) {
            if (!(d->str & INTM_FLAG)) {
                d->intf = 0; SETF(d, INTM_FLAG); push_stack(d, d->pc); d->pc = 2;
            }
        }
    }
    if (d->limit_pc && (d->pc & ADDR_MASK) == d->limit_pc) limit(d);
    uint16_t op = d->rom[d->pc & ADDR_MASK];
    d->last_op = op;
    if (d->wide_hi && (d->pc & ADDR_MASK) >= d->wide_lo && (d->pc & ADDR_MASK) <= d->wide_hi) {
        unsigned pc0 = d->pc;
        /* pick up anything the normal interpreter (or an interrupt) changed since the last wide step */
        if (d->acc != (uint32_t)sat32(d->wacc)) d->wacc = (int32_t)d->acc;
        if (d->preg != (uint32_t)sat32(d->wpreg)) d->wpreg = (int32_t)d->preg;
        if (d->treg != (uint16_t)sat16(d->wtreg)) d->wtreg = (int16_t)d->treg;
        d->pc++;
        int c = step_wide(d, op);
        if (c >= 0) return c;
        d->pc = pc0;                                   /* fall through to the normal interpreter */
    }
    d->pc++;
    uint8_t hi = op >> 8, lo = op & 0xFF;
    uint32_t old, a;

    switch (hi) {
    case 0x00: case 0x01: case 0x02: case 0x03: case 0x04: case 0x05: case 0x06: case 0x07:
    case 0x08: case 0x09: case 0x0a: case 0x0b: case 0x0c: case 0x0d: case 0x0e: case 0x0f:
        old = d->acc; a = getdata(d, lo, hi & 0xf, 1); d->acc += a; add_ovf(d, old, a); return 1;
    case 0x10: case 0x11: case 0x12: case 0x13: case 0x14: case 0x15: case 0x16: case 0x17:
    case 0x18: case 0x19: case 0x1a: case 0x1b: case 0x1c: case 0x1d: case 0x1e: case 0x1f:
        old = d->acc; a = getdata(d, lo, hi & 0xf, 1); d->acc -= a; sub_ovf(d, old, a); return 1;
    case 0x20: case 0x21: case 0x22: case 0x23: case 0x24: case 0x25: case 0x26: case 0x27:
    case 0x28: case 0x29: case 0x2a: case 0x2b: case 0x2c: case 0x2d: case 0x2e: case 0x2f:
        d->acc = getdata(d, lo, hi & 0xf, 1); return 1;
    case 0x30: case 0x31: {
        uint16_t v = d->ar[hi & 1];
        d->memaccess = (lo & 0x80) ? (d->ar[ARP] & 0xff) : (DPg | (lo & 0x7f));
        if (lo & 0x80) { update_ar(d, lo); update_arp(d, lo); }
        WRRAM(d, d->memaccess, v); return 1; }
    case 0x38: case 0x39: d->ar[hi & 1] = (uint16_t)getdata(d, lo, 0, 0); return 1;
    case 0x40: case 0x41: case 0x42: case 0x43: case 0x44: case 0x45: case 0x46: case 0x47:
        putdata(d, lo, d->in(d->ctx, hi & 7)); return 2;
    case 0x48: case 0x49: case 0x4a: case 0x4b: case 0x4c: case 0x4d: case 0x4e: case 0x4f:
        a = getdata(d, lo, 0, 0); d->out(d->ctx, hi & 7, (uint16_t)a); return 2;
    case 0x50: putdata(d, lo, (uint16_t)d->acc); return 1;
    case 0x58: case 0x59: case 0x5a: case 0x5b: case 0x5c: case 0x5d: case 0x5e: case 0x5f:
        a = d->acc << (hi & 7); putdata(d, lo, (uint16_t)(a >> 16)); return 1;
    case 0x60: { /* addh */
        old = d->acc; a = getdata(d, lo, 0, 0);
        uint16_t oh = old >> 16, nh = (uint16_t)(oh + (uint16_t)a);
        d->acc = (d->acc & 0xFFFF) | ((uint32_t)nh << 16);
        /* overflow when the operand and the old high word share a sign and the result's sign differs
           (MAME compares against the operand's (always zero) upper half instead, which breaks
           the ISR's ACC restore for negative values) */
        if ((int16_t)(~(oh ^ (uint16_t)a) & (oh ^ nh)) < 0) {
            SETF(d, OV_FLAG);
            if (OVM) d->acc = (d->acc & 0xFFFF) | ((uint32_t)(((int16_t)oh < 0) ? 0x8000 : 0x7fff) << 16);
        }
        return 1; }
    case 0x61: old = d->acc; a = getdata(d, lo, 0, 0); d->acc += a; add_ovf(d, old, a); return 1;
    case 0x62: old = d->acc; a = getdata(d, lo, 16, 0); d->acc -= a; sub_ovf(d, old, a); return 1;
    case 0x63: old = d->acc; a = getdata(d, lo, 0, 0); d->acc -= a; sub_ovf(d, old, a); return 1;
    case 0x64: { /* subc */
        old = d->acc; a = getdata(d, lo, 15, 0);
        uint32_t alu = (uint32_t)((int32_t)d->acc - (int32_t)a);
        if ((int32_t)((old ^ alu) & (old ^ d->acc)) < 0) SETF(d, OV_FLAG);
        if ((int32_t)alu >= 0) d->acc = (alu << 1) + 1; else d->acc = d->acc << 1;
        return 1; }
    case 0x65: a = getdata(d, lo, 0, 0); d->acc = (a & 0xFFFF) << 16; return 1;
    case 0x66: a = getdata(d, lo, 0, 0); d->acc = a & 0xFFFF; return 1;
    case 0x67: putdata(d, lo, d->rom[d->acc & ADDR_MASK]); d->stack[0] = d->stack[1]; return 3;
    case 0x68: if (lo & 0x80) { update_ar(d, lo); update_arp(d, lo); } return 1;
    case 0x69: a = getdata(d, lo, 0, 0); WRRAM(d, d->memaccess + 1, (uint16_t)a); return 1;
    case 0x6a: d->treg = (uint16_t)getdata(d, lo, 0, 0); return 1;
    case 0x6b: old = d->acc; a = getdata(d, lo, 0, 0); d->treg = (uint16_t)a; WRRAM(d, d->memaccess + 1, (uint16_t)a);
        d->acc += d->preg; add_ovf(d, old, d->preg); return 1;
    case 0x6c: old = d->acc; d->treg = (uint16_t)getdata(d, lo, 0, 0); d->acc += d->preg; add_ovf(d, old, d->preg); return 1;
    case 0x6d: a = getdata(d, lo, 0, 0); d->preg = (uint32_t)((int32_t)(int16_t)a * (int16_t)d->treg);
        if (d->preg == 0x40000000) { d->preg = 0xc0000000; } return 1;
    case 0x6e: if (lo & 1) SETF(d, DP_REG); else CLR(d, DP_REG); return 1;
    case 0x6f: a = getdata(d, lo, 0, 0); if (a & 1) SETF(d, DP_REG); else CLR(d, DP_REG); return 1;
    case 0x70: d->ar[0] = lo; return 1;
    case 0x71: d->ar[1] = lo; return 1;
    case 0x78: a = getdata(d, lo, 0, 0); d->acc = (d->acc & 0xFFFF0000) | ((d->acc ^ a) & 0xFFFF); return 1;
    case 0x79: a = getdata(d, lo, 0, 0); d->acc &= a; return 1;
    case 0x7a: a = getdata(d, lo, 0, 0); d->acc = (d->acc & 0xFFFF0000) | ((d->acc | a) & 0xFFFF); return 1;
    case 0x7b: { uint8_t l2 = lo; if (l2 & 0x80) l2 |= 0x08; a = getdata(d, l2, 0, 0);
        a &= ~INTM_FLAG; d->str &= INTM_FLAG; d->str |= (uint16_t)a; d->str |= 0x1efe; return 1; }
    case 0x7c: { /* sst: page 1 only for direct */
        d->memaccess = (lo & 0x80) ? (d->ar[ARP] & 0xff) : (0x80 | lo);
        if (lo & 0x80) update_ar(d, lo);
        WRRAM(d, d->memaccess, d->str); return 1; }
    case 0x7d: a = getdata(d, lo, 0, 0); /* tblw: ROM is read-only here */ d->stack[0] = d->stack[1]; return 3;
    case 0x7e: d->acc = lo; return 1;
    case 0x7f:
        switch (lo & 0x1f) {
        case 0x00: return 1;
        case 0x01: SETF(d, INTM_FLAG); return 1;
        case 0x02: CLR(d, INTM_FLAG); return 1;
        case 0x08: if ((int32_t)d->acc < 0) { d->acc = -d->acc; if (OVM && d->acc == 0x80000000u) d->acc--; } return 1;
        case 0x09: d->acc = 0; return 1;
        case 0x0a: CLR(d, OVM_FLAG); return 1;
        case 0x0b: SETF(d, OVM_FLAG); return 1;
        case 0x0c: push_stack(d, d->pc); d->pc = d->acc & ADDR_MASK; return 2;
        case 0x0d: d->pc = pop_stack(d); return 2;
        case 0x0e: d->acc = d->preg; return 1;
        case 0x0f: old = d->acc; d->acc += d->preg; add_ovf(d, old, d->preg); return 1;
        case 0x10: old = d->acc; d->acc -= d->preg; sub_ovf(d, old, d->preg); return 1;
        case 0x1c: push_stack(d, (uint16_t)d->acc); return 2;
        case 0x1d: d->acc = pop_stack(d); return 2;
        }
        return 1;
    case 0xf4: { /* banz */
        int t = (d->ar[ARP] & 0x01ff) != 0;
        if (t) d->pc = d->rom[d->pc & ADDR_MASK]; else d->pc++;
        uint16_t v = d->ar[ARP] - 1; d->ar[ARP] = (d->ar[ARP] & 0xfe00) | (v & 0x01ff);
        return 2; }
    case 0xf5: if (d->str & OV_FLAG) { CLR(d, OV_FLAG); d->pc = d->rom[d->pc & ADDR_MASK]; return 2; } d->pc++; return 2;
    case 0xf6: BR(d->bio(d->ctx));
    case 0xf8: d->pc++; push_stack(d, d->pc); d->pc = d->rom[(d->pc - 1) & ADDR_MASK]; return 2;
    case 0xf9: d->pc = d->rom[d->pc & ADDR_MASK]; return 2;
    case 0xfa: BR((int32_t)d->acc < 0);
    case 0xfb: BR((int32_t)d->acc <= 0);
    case 0xfc: BR((int32_t)d->acc > 0);
    case 0xfd: BR((int32_t)d->acc >= 0);
    case 0xfe: BR(d->acc != 0);
    case 0xff: BR(d->acc == 0);
    default:
        if (hi >= 0x80 && hi <= 0x9f) { d->preg = (uint32_t)((int32_t)(int16_t)d->treg * ((int16_t)(op << 3) >> 3)); return 1; }
        return 1; /* illegal */
    }
}

/* ---- the DSP as a synthesizer ---- */
#include <stdlib.h>
#include <string.h>
#ifdef DTPCDSP
/* DECtalk PC card DSP (TMS320C15, 4K words): same frame protocol as the DTC-03, other addresses */
extern const unsigned short dsppc_rom[0x1000];
#define DSP_ROM dsppc_rom
#define DSP_ROMLEN 0x1000
#define DSP03_F4 0x15A
#define DSP03_B4 0x161
#define DSP03_F5 0x16E
#define DSP03_B5 0x175
#define DSP_HR_LO 0x4BF
#define DSP_HR_HI 0x56A
#define DSP_HR_LIM 0x56B
#define DSP_NM_PC 0x38F
#define DSP_CYC 4000
#else
extern const unsigned short dsp03_rom[0x800];
#define DSP_ROM dsp03_rom
#define DSP_ROMLEN 0x800
#define DSP03_F4 0x152
#define DSP03_B4 0x159
#define DSP03_F5 0x166
#define DSP03_B5 0x16D
#define DSP_HR_LO 0x3E7
#define DSP_HR_HI 0x492
#define DSP_HR_LIM 0x493
#define DSP_NM_PC 0x2B7
#define DSP_CYC 500
#endif
#define QN 256
typedef struct { tms32010 d; uint16_t rom[4096]; uint16_t q[QN]; int qh, qn; uint16_t latch; int bio;
  int zap4, zap5, f4; int16_t *out; int nout, maxout; int cyc; int primed; } dsp03_t;
static void d3_refill(dsp03_t *s){ if (s->qn) { s->latch = s->q[s->qh]; s->qh = (s->qh+1)%QN; s->qn--; s->bio = 0; } }
static uint16_t d3_in(void *ctx, int port){ dsp03_t *s=ctx; (void)port; uint16_t v=s->latch; s->bio=1;
  unsigned ipc=(s->d.pc-1)&0xFFF; int f=(int16_t)v;
  if (ipc==DSP03_F4){ s->f4=f; s->zap4=f>4700&&f!=2500; if(s->zap4) v=2500; }
  else if (ipc==DSP03_B4&&s->zap4) v=2048;
  else if (ipc==DSP03_F5){ s->zap5=f!=2500&&(f>4700||(f>4300&&!s->zap4&&s->f4!=2500&&f-s->f4<500)); if(s->zap5) v=2500; }
  else if (ipc==DSP03_B5&&s->zap5) v=2048;
  d3_refill(s); return v; }
static void d3_out(void *ctx,int port,uint16_t v){ dsp03_t *s=ctx; if(port==1 && s->nout<s->maxout) s->out[s->nout++]=(int16_t)(v&0xFFF0); }
static int d3_bio(void *ctx){ return ((dsp03_t*)ctx)->bio; }
void *dsp03_create(int noise_mod_0){ dsp03_t *s=calloc(1,sizeof *s); memcpy(s->rom,DSP_ROM,DSP_ROMLEN*2);
  if (noise_mod_0 && s->rom[DSP_NM_PC]==0xFB00) s->rom[DSP_NM_PC]=0xF900;   /* noise modulation 0: never halve the noise */
  s->d.rom=s->rom; s->d.in=d3_in; s->d.out=d3_out; s->d.bio=d3_bio; s->d.ctx=s; s->bio=1;
  tms32010_reset(&s->d); tms32010_set_headroom(&s->d,DSP_HR_LO,DSP_HR_HI,DSP_HR_LIM,0x0E); return s; }
int dsp03_frame(void *p,const uint16_t *w,int n,int16_t *out,int max){ dsp03_t *s=p;
  /* The 80186 keeps the DSP's input latch full; the DSP is paced by its 10 kHz sample interrupt.
     A parameter frame (type 0) is 64 samples: queue it and run exactly 64 sample periods. A speaker
     definition is only queued; the DSP reads it during the next frame's periods. */
  int i, t;
  for(i=0;i<n;i++){ s->q[(s->qh+s->qn)%QN]=w[i]; s->qn++; }
  if(s->bio) d3_refill(s);
  s->out=out; s->nout=0; s->maxout=max;
  if (n < 1 || w[0] != 0) return 0;
  /* keep one frame queued ahead, as the 80186's DMA does, so the DSP never runs dry at a frame boundary */
  if (!s->primed) { s->primed = 1; for (t = 0; t < 64 && t < max; t++) out[t] = 0; s->nout = t; return s->nout; }
  for(t=0;t<64;t++){
    while(s->cyc<DSP_CYC) s->cyc+=tms32010_step(&s->d);
    s->cyc-=DSP_CYC; tms32010_irq(&s->d);
  }
  return s->nout; }
#endif
