/* The mod builder's slow loops in C (docs/port/RELEASE.md): one library, loaded by lz10.py. Every
   function gives the same bytes as the Python code it stands for; without the library that code runs.
   lz10 / lz10c: packing; fe10_solve, fe10_blur, fe10_level: font_trace.py; fe10_cape and mathfast.c:
   the battle models. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* returns the decompressed size or -1 */
long lz10(const unsigned char* d, size_t n, unsigned char* out, size_t cap){
  if(n<4||d[0]!=0x10) return -1;
  size_t size=d[1]|d[2]<<8|(size_t)d[3]<<16, pos=4, o=0;
  if(size==0){ if(n<8) return -1; size=d[4]|d[5]<<8|(size_t)d[6]<<16|(size_t)d[7]<<24; pos=8; }
  if(size>cap) return -2;
  while(o<size){ if(pos>=n) return -1;
    unsigned f=d[pos++];
    for(int b=0;b<8&&o<size;b++){
      if(f&(0x80>>b)){ if(pos+1>=n) return -1;
        unsigned b0=d[pos], b1=d[pos+1]; pos+=2;
        size_t len=(b0>>4)+3, dist=((b0&15)<<8|b1)+1; if(dist>o) return -1;
        for(size_t i=0;i<len&&o<size;i++){ out[o]=out[o-dist]; o++; }
      } else { if(pos>=n) return -1; out[o++]=d[pos++]; } } }
  return (long)size; }

/* refined_props.lz10_compress: the longest match among the last `chain` places within 4096 bytes
   that begin with the same three bytes, the nearest of equal ones. out: n + n/8 + 16 bytes. Returns
   the packed size (a multiple of 4), -1 without memory */
long lz10c(const unsigned char* d, size_t n, unsigned char* out, int chain){
  enum { HB=16 };
  size_t o=0, i=0;
  int32_t *head=malloc(sizeof(int32_t)<<HB), *prev=malloc(sizeof(int32_t)*(n?n:1));
  if(!head||!prev){ free(head); free(prev); return -1; }
  memset(head,0xff,sizeof(int32_t)<<HB);
  out[o++]=0x10; out[o++]=n&255; out[o++]=n>>8&255; out[o++]=n>>16&255;
  #define KEY(p) ((uint32_t)d[p]<<16|(uint32_t)d[(p)+1]<<8|d[(p)+2])
  #define HASH(k) ((k)*2654435761u>>(32-HB))
  while(i<n){
    size_t at=o++; unsigned char f=0;
    for(int b=0;b<8&&i<n;b++){
      size_t bl=0, bd=0;
      if(i+3<=n){
        uint32_t k=KEY(i); size_t mx=n-i<18?n-i:18; int left=chain;
        for(int32_t j=head[HASH(k)];j>=0&&left;j=prev[j]){
          size_t dist=i-(size_t)j, l=3;
          if(dist>4096) break;
          if(KEY(j)!=k) continue;
          left--;
          while(l<mx&&d[j+l]==d[i+l]) l++;
          if(l>bl){ bl=l; bd=dist; if(l==mx) break; } } }
      size_t step=bl>=3?bl:1;
      for(size_t k=i;k<i+step&&k+2<n;k++){ uint32_t h=HASH(KEY(k)); prev[k]=head[h]; head[h]=(int32_t)k; }
      if(bl>=3){ f|=0x80>>b; size_t v=(bl-3)<<12|(bd-1); out[o++]=(unsigned char)(v>>8); out[o++]=v&255; }
      else out[o++]=d[i];
      i+=step; }
    out[at]=f; }
  #undef KEY
  #undef HASH
  while(o%4) out[o++]=0;
  free(head); free(prev);
  return (long)o; }

/* ---- font_trace.py. No fused multiply-add: numpy rounds after the multiplication */
#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#endif
/* AVX2 where the processor has it: the same additions and products, eight at a time */
#if defined(__x86_64__) && defined(__GNUC__)
#include <cpuid.h>
#define AVX2 __attribute__((target("avx2")))
static int has_avx2(void){
  static int is=-1; unsigned a,b,c,d,lo,hi;
  if(is<0){ int y=0;
    if(__get_cpuid(1,&a,&b,&c,&d)&&(c>>27&1)&&(c>>28&1)){
      __asm__ volatile("xgetbv":"=a"(lo),"=d"(hi):"c"(0));
      if((lo&6)==6&&__get_cpuid_count(7,0,&a,&b,&c,&d)) y=b>>5&1; }
    is=y; }
  return is; }
#define BOTH(name, params, args) \
  AVX2 static void name##_avx2 params { name##_any args; } \
  static void name##_base params { name##_any args; } \
  static void name##_go params { if(has_avx2()) name##_avx2 args; else name##_base args; }
#else
#define BOTH(name, params, args) static void name##_go params { name##_any args; }
#endif
#define INL static inline __attribute__((always_inline)) void

/* o[x] = c[x] * k[r] + sum over i of k[i] * (P(i)[x] + Q(i)[x]); BLK sums at a time stay in registers */
#define BLK 32
#define WSUM(o, c, P, Q, w) do{ long x_=0; \
    for(;x_+BLK<=(w);x_+=BLK){ float t[BLK]; const float* e=(c)+x_; \
      for(int j=0;j<BLK;j++) t[j]=k[r]*e[j]; \
      for(long i=0;i<r;i++){ const float *p=(P)+x_, *q=(Q)+x_; float g=k[i]; \
        for(int j=0;j<BLK;j++){ float u_=p[j]+q[j]; float m_=g*u_; t[j]=t[j]+m_; } } \
      memcpy((o)+x_,t,sizeof t); } \
    for(;x_<(w);x_++){ float t=k[r]*(c)[x_]; \
      for(long i=0;i<r;i++){ float u_=(P)[x_]+(Q)[x_]; float m_=k[i]*u_; t=t+m_; } \
      (o)[x_]=t; } }while(0)
/* a row along itself, its ends repeated; tmp: n + 2r */
INL line_any(const float* b, long n, const float* k, long r, float* tmp, float* o){
  for(long x=0;x<r;x++){ tmp[x]=b[0]; tmp[r+n+x]=b[n-1]; }
  memcpy(tmp+r,b,(size_t)n*sizeof(float));
  WSUM(o,tmp+r,tmp+i,tmp+2*r-i,n); }
/* pictures lie column by column here: a "line" is a column of h values, there are w.
   mid: w * h, tmp: h + 2r */
INL blur_any(const float* a, long h, long w, const float* k, long r, float* tmp, float* mid, float* out){
  for(long x=0;x<w;x++) line_any(a+h*x,h,k,r,tmp,mid+h*x);
  #define COL(j) (mid+h*((j)<0?0:(j)>=w?w-1:(j)))
  for(long x=0;x<w;x++) WSUM(out+h*x,COL(x),COL(x-r+i),COL(x+r-i),h);
  #undef COL
}
BOTH(blur,(const float* a, long h, long w, const float* k, long r, float* tmp, float* mid, float* out),(a,h,w,k,r,tmp,mid,out))
void fe10_blur(const float* a, long h, long w, const float* k, long r, float* tmp, float* mid, float* out){
  blur_go(a,h,w,k,r,tmp,mid,out); }

/* solve(): all steps but the last. f: the level set, w columns of h = gh * 16; on: gh x gw cells of
   16 x 16; ow: hh x ww cells of 16 rows x 21 columns at (oy, ox), or 0. edge[s], k2 at kat[s], r2[s]:
   what the step s uses; tmp: see font_trace.py */
#define G 16
#define GW 21
/* reduce_to: e[column][row] of the cells of 16 rows x sx columns, u the first one's corner, h apart
   the columns; numpy adds up each row of a cell (eight sums, then the rest) and then the rows. t: a column */
INL cells_any(const float* u, long h, long gh, long gw, long sx, float* t, float* e){
  long n=gh*G;
  for(long c=0;c<gw;c++){ float* o=e+c*gh; const float* p=u+h*c*sx;
    #define P2(j) (p[(j)*h+y]+p[(8+(j))*h+y])
    for(long y=0;y<n;y++) t[y]=((P2(0)+P2(1))+(P2(2)+P2(3)))+((P2(4)+P2(5))+(P2(6)+P2(7)));
    #undef P2
    for(long x=16;x<sx;x++){ const float* q=p+x*h; for(long y=0;y<n;y++) t[y]+=q[y]; }
    for(long y=0;y<gh;y++){ float v=0.0f; for(int j=0;j<G;j++) v+=t[y*G+j]; o[y]=v/(float)(G*sx); } } }
INL dead_any(const float* on, long gh, long gw, float dead, float* e){
  for(long c=0;c<gw;c++) for(long y=0;y<gh;y++){ float d=on[y*gw+c]-e[c*gh+y], q=(d<0?-d:d)-dead;
    q=q>0.0f?q:0.0f; e[c*gh+y]=d<0?-q:q; } }
INL solve_any(float* f, const float* on, long gh, long gw, const float* ow, long hh, long ww, long oy, long ox,
              long steps, const float* edge, const float* gain, float dead, const float* k1, long r1,
              const float* k2s, const long long* kat, const long long* r2s, float* tmp){
  long h=gh*G, w=gw*G;
  float *u=tmp, *E=u+h*w, *F=E+gh*gw, *b=F+hh*ww, *line=b+h, *q=line+h+128, *kinds=q+h, *ring=kinds+(size_t)h*(2*gw+ww+4);
  for(long s=0;s<steps;s++){
    float ed=edge[s], ga=gain[s]; const float* k2=k2s+kat[s]; long r2=(long)r2s[s], keep=2*r2+1;
    for(long i=0;i<h*w;i++){ float t=0.5f+f[i]*16.0f/ed; t=t<0.0f?0.0f:t; u[i]=t>1.0f?1.0f:t; }
    cells_any(u,h,gh,gw,G,b,E); dead_any(on,gh,gw,dead,E);
    if(ow){ cells_any(u+h*ox+oy,h,hh,ww,GW,b,F); dead_any(ow,hh,ww,dead,F); }
    /* the differences pushed back, blurred down the columns: few columns differ from their neighbour */
    short kind[4096]; char any[4096]; long nk=0;
    for(long x=0;x<w;x++){
      long c=x/G, d=ow&&x>=ox&&x<ox+ww*GW?(x-ox)/GW:-1;
      if(x){ long x0=x-1, d0=ow&&x0>=ox&&x0<ox+ww*GW?(x0-ox)/GW:-1;
        if(x0/G==c&&d0==d){ kind[x]=(short)(nk-1); continue; } }
      int a=0;
      for(long y=0;y<gh;y++){ float v=E[c*gh+y]; a|=v!=0.0f; for(int j=0;j<G;j++) b[y*G+j]=v; }
      if(d>=0) for(long y=0;y<hh;y++){ float v=0.8f*F[d*hh+y]; a|=v!=0.0f; for(int j=0;j<G;j++) b[oy+y*G+j]+=v; }
      if(a) line_any(b,h,k1,r1,line,kinds+h*nk);
      any[nk]=(char)a; kind[x]=(short)nk++; }
    for(long i=0;i<h;i++) q[i]=0.0f;
    float* zero=kinds+h*nk; memset(zero,0,(size_t)h*sizeof(float));
    for(long x=0,d=0;d<w;x++){
      if(x<w){
        long lo=x-r1<0?0:x-r1, hi=x+r1>=w?w-1:x+r1; int a=0; float* o=f+h*x;
        for(long j=kind[lo];j<=kind[hi];j++) a|=any[j];
        if(a){
          #define COL(j) (any[kind[(j)<0?0:(j)>=w?w-1:(j)]]?kinds+h*kind[(j)<0?0:(j)>=w?w-1:(j)]:zero)
          { const float* k=k1; long r=r1; WSUM(q,COL(x),COL(x-r+i),COL(x+r-i),h); }
          #undef COL
          for(long y=0;y<h;y++){ float t=o[y]+ga*q[y]; t=t<-1.0f?-1.0f:t; b[y]=t>1.0f?1.0f:t; } }
        else for(long y=0;y<h;y++){ float t=o[y]; t=t<-1.0f?-1.0f:t; b[y]=t>1.0f?1.0f:t; }
        line_any(b,h,k2,r2,line,ring+h*(x%keep)); }
      if(x>=r2){
        #define COL(j) (ring+h*(((j)<0?0:(j)>=w?w-1:(j))%keep))
        const float* k=k2; long r=r2;
        WSUM(f+h*d,COL(d),COL(d-r+i),COL(d+r-i),h);
        #undef COL
        d++; } } } }
BOTH(solve,(float* f, const float* on, long gh, long gw, const float* ow, long hh, long ww, long oy, long ox,
            long steps, const float* edge, const float* gain, float dead, const float* k1, long r1,
            const float* k2s, const long long* kat, const long long* r2s, float* tmp),
     (f,on,gh,gw,ow,hh,ww,oy,ox,steps,edge,gain,dead,k1,r1,k2s,kat,r2s,tmp))
void fe10_solve(float* f, const float* on, long gh, long gw, const float* ow, long hh, long ww, long oy, long ox,
                long steps, const float* edge, const float* gain, float dead, const float* k1, long r1,
                const float* k2s, const long long* kat, const long long* r2s, float* tmp){
  solve_go(f,on,gh,gw,ow,hh,ww,oy,ox,steps,edge,gain,dead,k1,r1,k2s,kat,r2s,tmp); }
/* solve()'s last step: the sum, added as numpy does, of 0.5 + (b - mid) * crisp cut to 0..1 */
static float level(const float* b, long n, float mid, float crisp){
  #define AT(i) (at_=0.5f+(b[i]-mid)*crisp, at_=at_<0.0f?0.0f:at_, at_>1.0f?1.0f:at_)
  float at_;
  if(n<8){ float s=0.0f; for(long i=0;i<n;i++) s+=AT(i); return s; }
  if(n<=128){ float r[8]; long i=8; for(int j=0;j<8;j++) r[j]=AT(j);
    for(;i<n-n%8;i+=8) for(int j=0;j<8;j++) r[j]+=AT(i+j);
    float s=((r[0]+r[1])+(r[2]+r[3]))+((r[4]+r[5])+(r[6]+r[7]));
    for(;i<n;i++) s+=AT(i);
    return s; }
  #undef AT
  long m=n/2; m-=m%8;
  return level(b,m,mid,crisp)+level(b+m,n-m,mid,crisp); }
float fe10_level(const float* b, long n, float mid, float crisp){ return level(b,n,mid,crisp); }
#undef G
#undef GW

/* ---- text_labels/painted.py. Pictures: h rows of w pixels of c floats */
/* sum over i of row(i)[x] * k[i], from 0, one after the other */
#define KSUM(o, n, ROW, T, m) do{ long x_=0; \
    for(;x_+BLK<=(n);x_+=BLK){ T t[BLK]; for(int j=0;j<BLK;j++) t[j]=0; \
      for(long i=0;i<(m);i++){ const float* e_=(ROW)+x_; T g=k[i]; for(int j=0;j<BLK;j++){ T m_=e_[j]*g; t[j]=t[j]+m_; } } \
      for(int j=0;j<BLK;j++) (o)[x_+j]=(float)t[j]; } \
    for(;x_<(n);x_++){ T t=0; for(long i=0;i<(m);i++){ T m_=(ROW)[x_]*k[i]; t=t+m_; } (o)[x_]=(float)t; } }while(0)
/* blur(): down the columns, then along the rows, the edges repeated. mid: one row and 2r pixels; out: another picture */
INL gauss_any(const float* a, long h, long w, long c, const float* k, long r, float* line, float* out){
  long n=w*c;
  #define ROW(y) (a+n*((y)<0?0:(y)>=h?h-1:(y)))
  for(long y=0;y<h;y++) KSUM(out+n*y,n,ROW(y-r+i),float,2*r+1);
  #undef ROW
  for(long y=0;y<h;y++){ float* o=out+n*y;
    for(long x=0;x<r;x++) for(long j=0;j<c;j++){ line[x*c+j]=o[j]; line[(r+w+x)*c+j]=o[(w-1)*c+j]; }
    memcpy(line+r*c,o,(size_t)n*sizeof(float));
    KSUM(o,n,line+i*c,float,2*r+1); } }
BOTH(gauss,(const float* a, long h, long w, long c, const float* k, long r, float* line, float* out),(a,h,w,c,k,r,line,out))
void fe10_gauss(const float* a, long h, long w, long c, const float* k, long r, float* line, float* out){
  gauss_go(a,h,w,c,k,r,line,out); }

/* resize(): Pillow's for pictures of floats. how: 0 box, 1 bilinear, 2 bicubic */
static double weight_of(int how, double x){
  if(how==0) return x>-0.5&&x<=0.5?1.0:0.0;
  if(x<0.0) x=-x;
  if(how==1) return x<1.0?1.0-x:0.0;
  if(x<1.0) return ((-0.5+2.0)*x-(-0.5+3.0))*x*x+1;
  if(x<2.0) return (((x-5)*x+8)*x-4)*-0.5;
  return 0.0; }
/* for each of n places: at[2i] the first pixel, at[2i+1] how many; their weights from k + i * the result on */
static long weights(int how, long from, long n, int32_t* at, double* k){
  double scale=(double)from/n, fs=scale<1.0?1.0:scale, sup=(how==0?0.5:how)*fs, ss=1.0/fs;
  long size=(long)sup; if((double)size<sup) size++;
  size=size*2+1;
  if(k) for(long i=0;i<n;i++){
    double mid=(i+0.5)*scale, all=0.0, *q=k+i*size; long lo=(long)(mid-sup+0.5), hi=(long)(mid+sup+0.5);
    if(lo<0) lo=0;
    if(hi>from) hi=from;
    hi-=lo;
    for(long x=0;x<hi;x++){ q[x]=weight_of(how,(x+lo-mid+0.5)*ss); all+=q[x]; }
    if(all!=0.0) for(long x=0;x<hi;x++) q[x]/=all;
    at[2*i]=(int32_t)lo; at[2*i+1]=(int32_t)hi; }
  return size; }
INL across_any(const float* a, long h, long c, long w, long W, const int32_t* at, const double* q, long size, float* o){
  for(long y=0;y<h;y++) for(long x=0;x<W;x++){
    const float* p=a+(y*w+at[2*x])*c; const double* k=q+x*size; long n=at[2*x+1]; float* e=o+(y*W+x)*c;
    if(c==4){ double t[4]={0,0,0,0}; for(long i=0;i<n;i++) for(int j=0;j<4;j++){ double m_=p[4*i+j]*k[i]; t[j]=t[j]+m_; }
      for(int j=0;j<4;j++) e[j]=(float)t[j]; }
    else for(long j=0;j<c;j++){ double t=0; for(long i=0;i<n;i++){ double m_=p[i*c+j]*k[i]; t=t+m_; } e[j]=(float)t; } } }
INL down_any(const float* a, long H, long n, const int32_t* at, const double* q, long size, float* o){
  for(long y=0;y<H;y++){ const double* k=q+y*size; const float* p=a+n*at[2*y]; long m=at[2*y+1]; KSUM(o+n*y,n,p+n*i,double,m); } }
BOTH(across,(const float* a, long h, long c, long w, long W, const int32_t* at, const double* q, long size, float* o),(a,h,c,w,W,at,q,size,o))
BOTH(down,(const float* a, long H, long n, const int32_t* at, const double* q, long size, float* o),(a,H,n,at,q,size,o))
long fe10_resize(const float* a, long h, long w, long c, long H, long W, int how, float* o){
  long n=W>H?W:H, m=weights(how,w,W,0,0), m2=weights(how,h,H,0,0); if(m2>m) m=m2;
  int32_t* at=malloc(sizeof(int32_t)*(size_t)(2*n)); double* k=malloc(sizeof(double)*(size_t)(n*m)); float* mid=0;
  int bad=!at||!k, first=H<h&&h-H>2*(w-W);    /* (Pillow 12: the rows first where that saves the most) */
  if(!bad&&W!=w&&H!=h) bad=!(mid=malloc(sizeof(float)*(size_t)((first?H*w:h*W)*c)));
  if(!bad&&first&&W!=w){
    long s=weights(how,h,H,at,k); down_go(a,H,w*c,at,k,s,mid);
    s=weights(how,w,W,at,k); across_go(mid,H,c,w,W,at,k,s,o); }
  else if(!bad){
    if(W!=w){ long s=weights(how,w,W,at,k); across_go(a,h,c,w,W,at,k,s,H!=h?mid:o); a=mid; }
    if(H!=h){ long s=weights(how,h,H,at,k); down_go(a,H,W*c,at,k,s,o); } }
  free(at); free(k); free(mid);
  return bad?-1:0; }

/* to the nearest whole number 0..255, halves to the even one */
#define BYTE(v) (v_=(v), v_=v_<0.0f?0.0f:v_, v_=v_>255.0f?255.0f:v_, (unsigned char)(int)((v_+12582912.0f)-12582912.0f))
/* finish(): fill (3 floats a pixel) or 0 */
INL finish_any(const float* b, const float* fill, long n, unsigned char* o){
  for(long i=0;i<n;i++){ float al=b[4*i+3], v_;
    for(int j=0;j<3;j++){ float q=b[4*i+j]*255.0f; q=al>0.5f?q/al:0.0f;
      if(fill){ float t=al/24.0f; t=t<0.0f?0.0f:t; t=t>1.0f?1.0f:t; float u=q*t, e=1.0f-t; e=fill[3*i+j]*e; q=u+e; }
      o[4*i+j]=BYTE(q); }
    o[4*i+3]=BYTE(al); } }
BOTH(finish,(const float* b, const float* fill, long n, unsigned char* o),(b,fill,n,o))
void fe10_finish(const float* b, const float* fill, long n, unsigned char* o){ finish_go(b,fill,n,o); }

/* shrink() of build_text_labels.py: h x w is the new size */
INL shrink_any(const unsigned char* a, long h, long w, unsigned char* o){
  for(long y=0;y<h;y++) for(long x=0;x<w;x++,o+=4){
    const unsigned char *p=a+(y*w*4+x*2)*4, *q=p+w*8; float v_; int al=p[3]+p[7]+q[3]+q[7];
    for(int j=0;j<3;j++){
      int even=p[j]+p[4+j]+q[j]+q[4+j], by=p[j]*p[3]+p[4+j]*p[7]+q[j]*q[3]+q[4+j]*q[7];
      float v=al?((float)by/4.0f)/((float)al/4.0f):(float)even/4.0f;
      o[j]=BYTE(v); }
    o[3]=BYTE((float)al/4.0f); } }
BOTH(shrink,(const unsigned char* a, long h, long w, unsigned char* o),(a,h,w,o))
void fe10_shrink(const unsigned char* a, long h, long w, unsigned char* o){ shrink_go(a,h,w,o); }
#undef BYTE

/* close(): the grain of the first place in `order` (dx, dy) that has some, for every pixel that is not solid */
void fe10_grain(const float* solid, const unsigned char* inner, const float* fine, long h, long w, long c,
                const int32_t* order, long n, float* acc){
  for(long y=0;y<h;y++) for(long x=0;x<w;x++) if(solid[y*w+x]<0.5f)
    for(long i=0;i<n;i++){ long sx=x-order[2*i], sy=y-order[2*i+1];
      if(sx<0||sy<0||sx>=w||sy>=h||!inner[sy*w+sx]) continue;
      for(long j=0;j<c;j++) acc[(y*w+x)*c+j]=fine[(sy*w+sx)*c+j];
      break; } }
#undef AVX2

/* ---- battle_stances.py cape_clear(): need() for one frame.
   np points: pos (x, y, z), batch (or -1: a point that hangs on one node), node (or -1: as it is).
   The envelope's batches: from[b]..from[b+1] = bone and weight. bones, skin: 12 numbers per node; yt: 3 x 3.
   nc strands: start[c] and the pieces' directions first[c]..first[c+1] in ds. nt turns with their cosines and
   sines. out: the turn of every piece. Returns -1 without memory */
static double* apply(const double* m, const double* v, double* o){
  for(int i=0;i<3;i++) o[i]=m[4*i]*v[0]+m[4*i+1]*v[1]+m[4*i+2]*v[2]+m[4*i+3];
  return o; }
long fe10_cape(long np, const double* pos, const int32_t* batch, const int32_t* node,
               long nb, const int32_t* from, const int32_t* bone, const double* weight,
               const double* bones, const double* skin, const double* yt, double room, double high, double wide, long whole,
               long nc, const double* start, const int32_t* first, const double* ds,
               long nt, const double* turn, const double* cs, const double* sn, double* out){
  enum { BINS=1024 };                         /* the points by height: those that count lie in the next bins at most */
  static const double AT[3]={0.34,0.67,1.0};
  const double step=high*1.001;
  double *mix=malloc(sizeof(double)*(size_t)(12*nb+6*np+1)), *q=mix+12*nb, *s=q+3*np;
  int32_t *bin=malloc(sizeof(int32_t)*(size_t)(np+1)), at[BINS+1], next[BINS];
  if(!mix||!bin){ free(mix); free(bin); return -1; }
  for(long b=0;b<nb;b++){ double* o=mix+12*b; long n=from[b+1]-from[b];
    if(n==1) memcpy(o,bones+12*bone[from[b]],12*sizeof(double));
    else { for(int j=0;j<12;j++) o[j]=0.0;
      for(long i=from[b];i<from[b+1];i++){ const double* m=bones+12*bone[i]; double w=weight[i]; for(int j=0;j<12;j++) o[j]+=w*m[j]; } } }
  double low=0.0; memset(at,0,sizeof at);
  for(long i=0;i<np;i++){ double a[3], c[3]; const double* v=pos+3*i;
    if(batch[i]>=0) v=apply(mix+12*batch[i],v,a);
    if(node[i]>=0) v=apply(skin+12*node[i],v,c);
    for(int k=0;k<3;k++) q[3*i+k]=yt[3*k]*v[0]+yt[3*k+1]*v[1]+yt[3*k+2]*v[2];
    if(!i||q[3*i+1]<low) low=q[3*i+1]; }
  for(long i=0;i<np;i++){ double b=(q[3*i+1]-low)/step; bin[i]=b<BINS-1?(int32_t)b:BINS-1; at[bin[i]+1]++; }
  for(int b=0;b<BINS;b++) at[b+1]+=at[b];
  memcpy(next,at,sizeof next);
  { double *x=s, *y=s+np, *z=s+2*np;
    for(long i=0;i<np;i++){ long j=next[bin[i]]++; x[j]=q[3*i]; y[j]=q[3*i+1]; z[j]=q[3*i+2]; } }
  for(long c=0;c<nc;c++){
    long f=first[c], n=first[c+1]-f; double p[3]={start[3*c],start[3*c+1],start[3*c+2]};
    for(long k0=0;k0<n;k0+=whole?n:1){
      long k1=whole?n:k0+1; double best=1e9; long bt=-1;
      for(long g=0;g<nt;g++){
        double r[3]={p[0],p[1],p[2]}, bad=0.0;
        for(long k=k0;k<k1;k++){
          const double* e=ds+3*(f+k); double d[3]={e[0],cs[g]*e[1]-sn[g]*e[2],sn[g]*e[1]+cs[g]*e[2]}, sum=0.0;
          double tall=high*(k==0?0.5:1.0);
          for(int j=0;j<3;j++){
            double X=r[0]+d[0]*AT[j], Y=r[1]+d[1]*AT[j], Z=r[2]+d[2]*AT[j], h=(Y-low)/step;
            /* the farthest back of the points around this place */
            if(h>=-1.0){ long b=h<BINS?(long)(h+1.0)-1:BINS, lo=b<1?0:b-1, hi=b>BINS-2?BINS:b+2;
              const double *x=s, *y=s+np, *z=s+2*np; double m=1e300;
              for(long i=at[lo], end=at[hi];i<end;i++){ double u=x[i]-X, v=y[i]-Y;
                u=u<0?-u:u; v=v<0?-v:v;
                if((u<wide)&(v<tall)&(z[i]<m)) m=z[i]; }
              double in=Z-m+room; if(m<1e300&&in>0) sum+=in; } }
          bad+=sum;
          for(int j=0;j<3;j++) r[j]+=d[j]; }
        double v=bad*8+turn[g];
        if(v<best||(v==best&&turn[g]<(bt<0?0.0:turn[bt]))){ best=v; bt=g; }
        if(bad==0.0) break; }
      double t=bt<0?0.0:turn[bt], co=1.0, si=0.0;
      if(bt>=0){ co=cs[bt]; si=sn[bt]; }
      for(long k=k0;k<k1;k++){ const double* e=ds+3*(f+k); out[f+k]=t;
        p[0]+=e[0]; p[1]+=co*e[1]-si*e[2]; p[2]+=si*e[1]+co*e[2]; } } }
  free(mix); free(bin);
  return 0; }

#include "mathfast.c"   /* the battle models' matrices and animations */
