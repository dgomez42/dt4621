import re,sys
def split(path):
    L=open(path).read().split('\n'); F={}; i=0
    while i<len(L):
        l=L[i]
        m=re.match(r'^(?:static\s+|__inline\s+)?(?:short|void|int|BOOL|char)\s*\(?\s*\*?\s*(\w+)\s*\(',l)
        if m and not l.rstrip().endswith(';'):
            # find body start
            j=i
            while j<len(L) and '{' not in L[j] and not L[j].rstrip().endswith(';'): j+=1
            if j<len(L) and '{' in L[j]:
                depth=0;k=j;body=[]
                while k<len(L):
                    depth+=L[k].count('{')-L[k].count('}'); body.append(L[k])
                    if depth==0: break
                    k+=1
                F[m.group(1)]='\n'.join(L[i:j]+body); i=k+1; continue
        i+=1
    return F
if False:
    a=split(sys.argv[1]); b=split(sys.argv[2])
    for k in a: print('460',k,len(a[k].split('\n')))
    for k in b: print('499',k,len(b[k].split('\n')))
