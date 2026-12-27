import sys,os,struct
sys.path.insert(0,'herramientas'); from pc_coches import *
def tr(b,e):
    p=32; r=[]
    def nodo(p,niv):
        t=b[p:p+4]; t=t[::-1] if e=='<' else t
        v,s,d,_,h=struct.unpack_from(e+'5I',b,p+4) if p+24<=len(b) else (0,)*5
        return t,v,s,d,h
    n=struct.unpack_from(e+'I',b,28)[0]
    for _ in range(n):
        if p+20>len(b): break
        t=b[p:p+4]; t=t[::-1] if e=='<' else t
        v,s,d,z=struct.unpack_from(e+'4I',b,p+4); r.append((t.decode('latin1'),v,s,d,z,p)); p+=s
    return r,p
if __name__=='__main__':
    for n in sys.argv[1:]:
        a,b=depc(n),dex(n); print('##',n[18:],len(a),len(b))
        A,pa=tr(a,'<'); B,pb=tr(b,'>'); print('  fin',pa,len(a),pb,len(b))
        for k in range(max(len(A),len(B))): print('   pc  %-40s | 360 %s'%(A[k] if k<len(A) else '',B[k] if k<len(B) else ''))
