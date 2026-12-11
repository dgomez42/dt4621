#include "dumprom_defs.h"
#include <stdio.h>
#include HDR
#define D(a) { printf("%s %d", #a, (int)(sizeof(P(a))/2)); for(unsigned i=0;i<sizeof(P(a))/2;i++) printf(" %d",P(a)[i]); printf("\n"); }
#define P2(l,a) l##_##a
#define P1(l,a) P2(l,a)
#define P(a) P1(LP,a)
int main(){ D(inhdr) D(mindur) D(burdr) D(f0segtars) D(begtyp) D(endtyp) D(place) D(featb) D(maltar) D(femtar) D(maldip) D(femdip) D(ptram) D(malamp) D(femamp) D(plocu) D(maleloc) D(femloc) D(f0glstp) D(f0_phrase_position) return 0; }
