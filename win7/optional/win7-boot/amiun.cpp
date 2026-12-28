// lists and unpacks AMIBIOS 8 modules (LZH, 8K window)
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <string>
typedef unsigned char u8; typedef unsigned u32;
struct Lh{const u8*s,*e;u32 bits=0;int n=0;bool bad=false;
 u32 get(int k){u32 v=0;while(k--){if(!n){if(s<e)bits=*s++;else{bits=0;if(++over>64)bad=true;}n=8;}v=v<<1|((bits>>7)&1);bits<<=1;n--;}return v;}int over=0;
 struct Tree{int single=-1;int cnt[17]={0};std::vector<int>sym;};
 void build(Tree&t,const std::vector<int>&l){t=Tree();for(int x:l)if(x>16){bad=true;return;}else if(x)t.cnt[x]++;for(int b=1;b<=16;b++)for(size_t i=0;i<l.size();i++)if(l[i]==b)t.sym.push_back((int)i);}
 int dec(Tree&t){if(t.single>=0)return t.single;int c=0,f=0,i=0;for(int b=1;b<=16;b++){c|=get(1);int k=t.cnt[b];if(c-f<k)return t.sym[i+c-f];i+=k;f=(f+k)<<1;c<<=1;}bad=true;return 0;}
 void pt(Tree&t,int nn,int nb,int sp){int k=get(nb);if(!k){t=Tree();t.single=get(nb);return;}std::vector<int>l(nn+4,0);int i=0;while(i<k&&i<nn){int c=get(3);if(c==7)while(get(1)){if(++c>16){bad=true;return;}}l[i++]=c;if(i==sp){int z=get(2);while(z--&&i<nn)l[i++]=0;}}l.resize(nn);build(t,l);}
 bool run(std::vector<u8>&o,u32 size){Tree T,C,P;while(o.size()<size&&!bad){u32 blk=get(16);if(!blk)blk=65536;pt(T,19,5,3);int k=get(9);if(!k){C=Tree();C.single=get(9);}else{std::vector<int>l(512,0);int i=0;while(i<k&&!bad){int c=dec(T);if(c<=2){int z=c==0?1:c==1?(int)get(4)+3:(int)get(9)+20;while(z--&&i<510)l[i++]=0;}else l[i++]=c-2;}l.resize(510);build(C,l);}pt(P,14,4,-1);
  while(blk--&&o.size()<size&&!bad){int c=dec(C);if(c<256)o.push_back((u8)c);else{int len=c-253,p=dec(P);u32 d=p?(p==1?1:(1u<<(p-1))+get(p-1)):0;d++;if(d>o.size()){while(len--)o.push_back(0x20);bad=o.empty();}else while(len--)o.push_back(o[o.size()-d]);}}}return !bad;}
};
static u32 r32(const u8*p){return p[0]|p[1]<<8|p[2]<<16|(u32)p[3]<<24;}
int main(int c,char**v){FILE*f=fopen(v[1],"rb");std::vector<u8>d(1<<24);d.resize(fread(d.data(),1,d.size(),f));fclose(f);u32 a=strtoul(v[2],0,16);
 for(int i=0;i<99&&a+20<d.size();i++){const u8*h=&d[a];u32 next=r32(h);int id=h[6],un=h[7]&0x80;std::vector<u8>o;bool ok=true;u32 cs=0;if(un)o.assign(h+12,h+12+std::min<u32>(h[4]|h[5]<<8,(u32)(d.size()-a-12)));else{cs=r32(h+12);u32 ex=r32(h+16);if(ex>4000000||cs>d.size()-a){printf("%x bad\n",a);a=next;continue;}Lh l;l.s=h+20;l.e=h+20+cs;ok=l.run(o,ex);}
  printf("%06x id %02x %s comp %u size %zu %s\n",a,id,un?"raw":"lzh",cs,o.size(),ok?"ok":"BAD");char n[300];snprintf(n,300,"%s/%02d_%02x.bin",v[3],i,id);if(FILE*g=fopen(n,"wb")){fwrite(o.data(),1,o.size(),g);fclose(g);}if(next>=d.size())break;a=next;}}
