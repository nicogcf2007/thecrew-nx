/* fat ARCHIVO.fat ARCHIVO.dat DESTINO|- : lista o extrae archivos Dunia FAT2 v5 (The Crew 360).
   Entrada de 24 bytes LE: tam<<2|esquema, 0, hash(8), offset[1:0]<<30|comprimido, offset>>2 */
#define _FILE_OFFSET_BITS 64
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
typedef uint8_t u8;typedef uint32_t u32;
/* LZO1X con todos los limites comprobados: devuelve bytes o -1 */
static long lzo(const u8*in,long n,u8*out,long cap){long i=0,o=0,t,m,st=0;
#define NI(k) if(i+(k)>n)return -1
#define LIT(k) do{long q=(k);NI(q);if(o+q>cap)return -1;memcpy(out+o,in+i,q);i+=q;o+=q;}while(0)
#define EXT(b) if(!t){t=b;while(1){NI(1);if(in[i])break;t+=255;i++;}t+=in[i++];}
 NI(1);if(in[0]>17){t=in[i++]-17;LIT(t);st=t<4?t:4;}
 for(;;){NI(1);t=in[i++];long len,nx;
  if(t<16){if(st==0){EXT(15)LIT(t+3);st=4;continue;}
   NI(1);if(st==4){m=0x801+(t>>2)+((long)in[i++]<<2);len=3;}else{m=1+(t>>2)+((long)in[i++]<<2);len=2;}nx=t&3;}
  else if(t>=64){NI(1);m=1+((t>>2)&7)+((long)in[i++]<<3);len=(t>>5)+1;nx=t&3;}
  else if(t>=32){t&=31;EXT(31)len=t+2;NI(2);m=1+((in[i]|in[i+1]<<8)>>2);nx=in[i]&3;i+=2;}
  else{long h=(t&8)<<11;t&=7;EXT(7)len=t+2;NI(2);m=h+((in[i]|in[i+1]<<8)>>2);nx=in[i]&3;i+=2;if(!m)return o;m+=0x4000;}
  if(m>o||o+len>cap)return -1;while(len--){out[o]=out[o-m];o++;}
  LIT(nx);st=nx;}}
int main(int c,char**v){FILE*f=fopen(v[1],"rb"),*d=fopen(v[2],"rb");u32 h[4];if(!f||!d||fread(h,4,4,f)!=4||memcmp(h,"2TAF",4)||h[1]!=5){puts("ERROR cabecera");return 1;}
 long ok=0,mal=0;fseeko(d,0,SEEK_END);long long fin=ftello(d);
 for(u32 k=0;k<h[3];k++){u32 e[6];if(fread(e,4,6,f)!=6){puts("ERROR indice cortado");return 1;}
  u32 us=e[0]>>2,sc=e[0]&3,cs=e[4]&0x3fffffff;long long of=((long long)e[5]<<2)|(e[4]>>30);
  if(of+cs>fin||us>1u<<29){mal++;printf("MAL %08X%08X fuera\n",e[3],e[2]);continue;}
  if(v[3][0]=='-'){printf("%08X%08X %u %u %u %lld\n",e[3],e[2],sc,us,cs,of);ok++;continue;}
  u8*a=malloc(cs+1);fseeko(d,of,SEEK_SET);if(fread(a,1,cs,d)!=cs){mal++;free(a);continue;}
  u8*b=a;long n=cs;if(sc){b=malloc(us+1);n=lzo(a,cs,b,us);if(n!=(long)us){mal++;printf("MAL %08X%08X esquema %u us %u cs %u -> %ld\n",e[3],e[2],sc,us,cs,n);free(a);free(b);continue;}}
  char p[1024];snprintf(p,sizeof p,"%s/%08X%08X.bin",v[3],e[3],e[2]);FILE*g=fopen(p,"wb");if(!g){puts("ERROR destino");return 1;}fwrite(b,1,n,g);fclose(g);ok++;if(b!=a)free(b);free(a);}
 printf("entradas %u correctas %ld fallidas %ld\n",h[3],ok,mal);return 0;}
