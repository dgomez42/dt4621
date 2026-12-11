"""mkport4621L.py LANG(us|uk|sp|la|gr) PREPROCESSED_ph_setar.c OUT.c
Translates the 4.62.1 (multi-language) target/transition code of one language onto the DECtalk 4.60 phoneme
numbering and ROM table layout, so the 4.60 engine runs that version's own phsettar() for that language.
PREPROCESSED = 4.62.1 PH/ph_setar.c run through the C preprocessor with that language's build defines."""
import re,sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from fsplit import split
L,SRC,OUT=sys.argv[1:4]
PFX={'us':0x1E,'uk':0x1D,'gr':0x1C,'sp':0x1B,'la':0x1A,'fr':0x19}
W={'us':59,'uk':57,'gr':61,'sp':39,'la':39}[L]          # row width in 4.62.1's tables
N={'us':57,'uk':57,'gr':56,'sp':39,'la':39}[L]          # phonemes per row in the 4.60 layout
NAME={'us':'US English','uk':'UK English','gr':'German','sp':'Castilian Spanish','la':'Latin American Spanish'}[L]
P=PFX[L]; OTHER=[k for k in PFX if k!=L]
F=split(SRC)
want=[L+'_gettar',L+'_special_coartic',L+'_spec_coart',L+'_forw_smooth_rules',L+'_back_smooth_rules',L+'_special_rules',
      'setloc','vv_coartic_across_c','shrdur','phsettar','getbegtar','getendtar','make_dip','init_variables']
want=[w for w in want if w in F]
# helper functions of this language that the code calls (e.g. span_spec_coart)
while True:
    body='\n'.join(F[w] for w in want)
    extra=[f for f in F if f not in want and re.search(r'\b%s\s*\('%f,body) and not re.match(r'(%s)_'%'|'.join(OTHER),f)
           and f not in ('phsettar','place','begtyp','endtyp','ptram','burdr','plocu')]
    if not extra: break
    print('helpers',extra); want+=extra
s='\n\n'.join(F[w] for w in want)
def block_end(s,j):
    d=0;k=j
    while True:
        if s[k]=='{': d+=1
        elif s[k]=='}':
            d-=1
            if d==0: return k
        k+=1
# language branch chains: if(tmp == 0xNN<<8){..} else if(tmp == 0xMM<<8){..} ... -> keep only this language's block
cond=re.compile(r'if\s*\(\s*tmp\s*==\s*\(?\s*0x(1[9A-E])\s*<<\s*8\s*\)?\s*\)\s*')
out='';i=0;nch=0
while True:
    m=cond.search(s,i)
    if not m: out+=s[i:]; break
    out+=s[i:m.start()]; blocks={}; j=m.end(); lang=int(m.group(1),16)
    while True:
        assert s[j]=='{',s[j-80:j+20]
        k=block_end(s,j); blocks[lang]=s[j:k+1]; j=k+1
        m2=re.compile(r'\s*else\s+'+cond.pattern).match(s,j)
        if not m2:
            m3=re.compile(r'\s*else\s*\{').match(s,j)
            if m3:
                j2=m3.end()-1; k=block_end(s,j2); blocks['else']=s[j2:k+1]; j=k+1
            break
        lang=int(m2.group(1),16); j=m2.end()
    out+='if(tmp == 0)\n'+blocks.get(P,blocks.get('else','{ }')); i=j; nch+=1
s=out
# phone codes: drop this language's prefix (other languages no longer occur)
s=re.sub(r'\(\(\s*0x%X<<8\)\s*\|\s*(\d+)\s*\)'%P,r'\1',s)
s=s.replace('0x01E00','0')
# another language's phone code can never occur in this language's allophone stream (4.62.1 compared with it anyway)
s=re.sub(r'\(\(\s*0x(1[9A-E])<<8\)\s*\|\s*(\d+)\s*\)',lambda m:'(-1 /* phone 0x%s00|%s: another language\'s phone, never matched */)'%(m.group(1),m.group(2)),s)
s=re.sub(r'all_featb\[\((.+?)\)>>8\]\[\(.+?\)&0x00ff\]',r'featb[(\1)&0xff]',s)
s=re.sub(r'\b%s_(place|begtyp|endtyp|burdr|ptram|plocu)\b'%L,r'\1',s)
s=re.sub(r'\b(begtyp|endtyp|place|burdr|ptram|plocu)\s*\(',r'TAB_\1(',s)
s=re.sub(r'\b(begtyp|endtyp|place|burdr|ptram|plocu)\s*\[',r'TAB_\1(',s) if False else s
s=s.replace('inh_timing(phTTS, pDphsettar->phcur)','inhdr[pDphsettar->phcur]')
if W!=N:
    s=re.sub(r'(pphotr\s*=\s*\(npar(?:\s*-\s*1)?\)\s*\*\s*)%d\s*;'%W,r'\g<1>%d;'%N,s)
    s=re.sub(r'(TAB_plocu\(\s*\(fonobst\s*\+\s*\(\(?)%d(\)?\s*\*)'%W,r'\g<1>%d\2'%N,s)
s=re.sub(r'\s*pDph_t->param\[1[78]\]\.tspesh\s*=\s*[\w]+\s*;','',s)
s=re.sub(r'if\s*\(pDph_t->malfem == 1\)\s*\{\s*pDph_t->p_locus = \(short \*\)%s_maleloc;\s*\}\s*else\s*\{\s*pDph_t->p_locus = \(short \*\)%s_femloc;\s*\}'%(L,L),'',s)
# 4.62.1 masked the allophone INDEX (not the phone) to find the language before special_coartic, so no language matched
s=re.sub(r'tmp\s*=\s*(nfone|pDph_t->nphone)\s*&\s*0x1F00;','tmp = 1; /* 4.62.1 tested the index, not the phone, here: no language matched */',s)
# the per-language ROM table switch in X_gettar (the engine has selected this language's tables already)
for pat in [r'if\s*\(\s*0x%X\s*!=\s*pDph_t->last_lang\s*\)'%P, r'if\s*\(\s*tmp\s*!=\s*pDph_t->last_lang\s*\)']:
    m=re.search(pat,s)
    if m: k=block_end(s,s.index('{',m.end())); s=s[:m.start()]+'/* (4.62.1 selected the %s tables here; the engine has selected them already) */'%NAME+s[k+1:]
# all_gettar[phone>>8](phTTS, phone) -> X_gettar(phTTS, phone)
while '((all_gettar[' in s:
    i=s.find('((all_gettar['); d=0; k=i
    while True:
        if s[k]=='(': d+=1
        elif s[k]==')':
            d-=1
            if d==0: break
        k+=1
    m=re.search(r'\]\)\(\(phTTS\),\((.*)\)\)\)$',s[i:k+1]); s=s[:i]+'%s_gettar(phTTS,('%L+m.group(1)+'))'+s[k+1:]
s=re.sub(r'^(short|int|void) (%s_\w+|getbegtar|getendtar|gettar)\b'%L,r'static \1 \2',s,flags=re.M)
for o in OTHER: assert not re.search(r'\b%s_\w+\s*\('%o,s), (o,re.search(r'\b%s_\w+\s*\('%o,s).group(0))
for t in ["all_","last_lang","<<8"]:
    if t in s: i=s.find(t); print("LEFT",repr(s[i-300:i+100])); sys.exit(1)
protos=[]
for w in want:
    if w=='phsettar': continue
    h=F[w].split('{')[0].strip(); h=re.sub(r'^(?:static\s+)?','static ',h); protos.append(' '.join(h.split())+';')
# file-scope scalars of 4.62.1's ph_setar.c that this language's code uses
src=open(SRC).read()
for m in re.finditer(r'^(?:static\s+)?(short|int|char)\s+(\w+)\s*;\s*$',src,flags=re.M):
    if re.search(r'\b%s\b'%m.group(2),s) and not re.search(r'\b(short|int|char)\s+%s\b'%m.group(2),s):
        protos.insert(0,'static %s %s;\t/* file-scope variable in 4.62.1 ph_setar.c */'%(m.group(1),m.group(2)))
hdr='''/* DECtalk 4.62.1 %s target/transition code (PH/ph_setar.c, ph_sttr2.c, p_%s_st1.c of this tree), translated onto
 * the DECtalk 4.60 phoneme numbering and ROM table layout (%d phonemes per parameter row) and linked into the 4.60
 * engine in place of its own phsettar(). Generated by tools/dt460/mkport4621L.py - edit the generator, not this file. */
#include "ph_def.h"
extern short featb[], place[], begtyp[], endtyp[], inhdr[], burdr[], ptram[], plocu[], parini[], divtab[];
extern char partyp[];
#define TAB_begtyp(p) (begtyp[(p)&0xff])
#define TAB_endtyp(p) (endtyp[(p)&0xff])
#define TAB_place(p)  (place[(p)&0xff])
#define TAB_burdr(p)  (burdr[(p)&0xff])
#define TAB_ptram(p)  (ptram[(p)&0xff])
#define TAB_plocu(i)  (plocu[(i)])
#define phone_feature(d,p) (featb[(p)&0xff])
'''%(NAME,L,N)+'\n'.join(protos)+'\n\n'
open(OUT,'w').write(hdr+s+'\n')
print(L,'functions',want,'branch chains',nch)
