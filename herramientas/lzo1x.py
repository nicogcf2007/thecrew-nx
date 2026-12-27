"""Compresor LZO1X sencillo (el esquema 1 de los .fat de Dunia). comprime(b) -> bytes"""
def _largo(o,n):
    while n>255: o.append(0); n-=255
    o.append(n)
def comprime(b):
    n=len(b); o=bytearray(); t={}; i=ini=0; ult=-1; get=t.get   # ult: sitio del byte que guarda cuantos literales sueltos (0-3) siguen
    def literales(a,z):
        nonlocal ult
        k=z-a
        if not k: return
        if ult>=0 and k<=3: o[ult]|=k
        elif not o and k<=238: o.append(17+k)
        elif k<=18: o.append(k-3)
        else: o.append(0); _largo(o,k-18)
        o.extend(b[a:z])
    while i<n-4:
        q=b[i:i+4]; p=get(q,-1); t[q]=i
        if p<0 or i-p>0xBFFF or (not o and i-ini in(1,2,3) and False): i+=1; continue
        d=i-p; m=4
        while m<264 and b[i+m:i+m+8]==b[p+m:p+m+8] and i+m+8<=n: m+=8
        if m>=264:
            paso=256
            while i+m+paso<=n and b[i+m:i+m+paso]==b[p+m:p+m+paso]: m+=paso
        while i+m<n and b[i+m]==b[p+m]: m+=1
        literales(ini,i)
        if m<=8 and d<=0x800: o.append((m-1)<<5|((d-1)&7)<<2); ult=len(o)-1; o.append((d-1)>>3)
        else:
            if d<=0x4000:
                e=d-1
                if m<=33: o.append(32|m-2)
                else: o.append(32); _largo(o,m-33)
            else:
                e=d-0x4000; c=16|(e&0x4000)>>11
                if m<=9: o.append(c|m-2)
                else: o.append(c); _largo(o,m-9)
            ult=len(o); o+=bytes(((e<<2)&0xFF,(e>>6)&0xFF))
        for k in range(i+1,min(i+m,i+17,n-4)): t[b[k:k+4]]=k
        i+=m; ini=i
    literales(ini,n); o+=b'\x11\0\0'
    return bytes(o)
