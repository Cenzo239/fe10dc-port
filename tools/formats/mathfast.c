/* The mod builder's small matrices, joint chains and animation curves (gmodel.py, battle_*.py) on
   Python's own objects; part of lz10_fast.c's library, used by mathfast.py.
   Every function gives the same bits as the Python function it stands for: the same operations in
   the same order, no fused multiply-add, the C runtime's sin / cos /
   asin / atan2 that Python's math uses. mathfast.py checks that when it loads them.

   No Python headers and no import library: mathfast.py hands over the addresses of the few
   functions of Python's C API (all in the stable ABI) and makes the functions callable. The
   layout of float, list and tuple is that of 64-bit CPython with the GIL (3.8 to 3.14). */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct { ptrdiff_t refs; void* type; } Obj;
typedef struct { Obj o; double v; } FloatObj;
typedef struct { Obj o; ptrdiff_t n; Obj** item; } ListObj;
typedef struct { Obj o; ptrdiff_t n; Obj* item[1]; } TupleObj;
typedef struct { const char* name; void* fn; int flags; const char* doc; } MethodDef;

static struct {
  Obj* (*float_new)(double);
  double (*as_double)(Obj*);
  Obj* (*list_new)(ptrdiff_t);
  void (*incref)(Obj*);
  void (*decref)(Obj*);
  Obj* (*err)(void);
  void (*err_set)(Obj*, const char*);
  Obj* (*dict_new)(void);
  Obj* (*dict_get)(Obj*, Obj*);
  int (*dict_set)(Obj*, Obj*, Obj*);
  int (*dict_next)(Obj*, ptrdiff_t*, Obj**, Obj**);
  long (*as_long)(Obj*);
  Obj* (*long_new)(long);
  Obj* (*tuple_new)(ptrdiff_t);
  int (*tuple_set)(Obj*, ptrdiff_t, Obj*);
  Obj* (*bytes_new)(const char*, ptrdiff_t);
  char* (*bytes_at)(Obj*);
  ptrdiff_t (*bytes_len)(Obj*);
  Obj* (*cfunction)(MethodDef*, Obj*, Obj*);
  double (*sin)(double);
  double (*cos)(double);
  double (*asin)(double);
  double (*atan2)(double, double);
} P;
static struct { Obj *Float, *List, *Tuple, *Long, *None, *TypeError; Obj *flags, *values, *channel, *keys, *konst, *node, *curves, *still; } K;

#define DEG (180.0 / 3.14159265358979323846)
#define RAD (3.14159265358979323846 / 180.0)
#define IS(o, T) (((Obj*)(o))->type == (void*)K.T)
#define ARGS Obj *self, Obj *const *a, ptrdiff_t n
#define NEED(k) do{ (void)self; if(n!=(k)){ P.err_set(K.TypeError,"mathfast: wrong number of arguments"); return 0; } }while(0)

static double num(Obj* o){ return IS(o,Float)?((FloatObj*)o)->v:P.as_double(o); }
/* -x as Python has it: the int 0 has no sign */
static double neg(Obj* o){ return IS(o,Float)?-((FloatObj*)o)->v:0.0-P.as_double(o); }
/* the items of a list or tuple of at least k */
static Obj** items(Obj* o, ptrdiff_t k){
  if(IS(o,List)&&((ListObj*)o)->n>=k) return ((ListObj*)o)->item;
  if(IS(o,Tuple)&&((TupleObj*)o)->n>=k) return ((TupleObj*)o)->item;
  P.err_set(K.TypeError,"mathfast: a list or tuple of numbers expected"); return 0; }
/* rows x cols of a nested list; 0 with a Python error */
static int get(Obj* o, double* m, int cols){
  Obj** r=items(o,3); if(!r) return 0;
  for(int i=0;i<3;i++){ Obj** c=items(r[i],cols); if(!c) return 0;
    for(int j=0;j<cols;j++){ double v=num(c[j]); if(v==-1.0&&P.err()) return 0; m[i*cols+j]=v; } }
  return 1; }
static Obj* row(const double* v, int k){
  Obj* l=P.list_new(k); if(!l) return 0;
  for(int i=0;i<k;i++){ Obj* f=P.float_new(v[i]); if(!f){ P.decref(l); return 0; } ((ListObj*)l)->item[i]=f; }
  return l; }
static Obj* put(const double* m, int cols){
  Obj* l=P.list_new(3); if(!l) return 0;
  for(int i=0;i<3;i++){ Obj* r=row(m+i*cols,cols); if(!r){ P.decref(l); return 0; } ((ListObj*)l)->item[i]=r; }
  return l; }

/* ---- 3x3 (battle_retarget.py) */
static void mul3(const double* a, const double* b, double* o){
  for(int i=0;i<3;i++) for(int j=0;j<3;j++) o[3*i+j]=0.0+a[3*i]*b[j]+a[3*i+1]*b[3+j]+a[3*i+2]*b[6+j]; }
static void rot3(const double* m, int c, double* o){
  for(int j=0;j<3;j++){ double x=m[j], y=m[c+j], z=m[2*c+j], k=sqrt(0.0+x*x+y*y+z*z); if(k==0.0) k=1.0;
    o[j]=x/k; o[3+j]=y/k; o[6+j]=z/k; } }
static Obj* f_mul(ARGS){ NEED(2); double x[9],y[9],o[9]; if(!get(a[0],x,3)||!get(a[1],y,3)) return 0; mul3(x,y,o); return put(o,3); }
static Obj* f_rot(ARGS){ NEED(1); double x[9],o[9]; if(!get(a[0],x,3)) return 0; rot3(x,3,o); return put(o,3); }
static Obj* f_tr(ARGS){ NEED(1);
  Obj **r=items(a[0],3), **c[3]; if(!r) return 0;
  for(int i=0;i<3;i++) if(!(c[i]=items(r[i],3))) return 0;
  Obj* l=P.list_new(3); if(!l) return 0;
  for(int i=0;i<3;i++){ Obj* w=P.list_new(3); if(!w){ P.decref(l); return 0; }
    for(int j=0;j<3;j++){ P.incref(c[j][i]); ((ListObj*)w)->item[j]=c[j][i]; }
    ((ListObj*)l)->item[i]=w; }
  return l; }
static Obj* f_pos(ARGS){ NEED(1);
  Obj** r=items(a[0],3); if(!r) return 0;
  Obj* l=P.list_new(3); if(!l) return 0;
  for(int i=0;i<3;i++){ Obj** c=items(r[i],4); if(!c){ P.decref(l); return 0; } P.incref(c[3]); ((ListObj*)l)->item[i]=c[3]; }
  return l; }
static Obj* f_euler_xyz(ARGS){ NEED(1); double m[9], e[3];
  if(!get(a[0],m,3)) return 0;
  Obj** r=items(a[0],3);
  double sy=neg(items(r[2],3)[0]);
  sy=sy<1.0?sy:1.0; sy=sy>-1.0?sy:-1.0;
  e[1]=P.asin(sy);
  if(fabs(sy)<0.99999){ e[0]=P.atan2(m[7],m[8]); e[2]=P.atan2(m[3],m[0]); }
  else { e[0]=P.atan2(neg(items(r[1],3)[2]),m[4]); e[2]=0.0; }
  for(int i=0;i<3;i++) e[i]=e[i]*DEG;
  return row(e,3); }
/* battle_retarget.py's little helpers: sums from 0 in the order they are written there */
static double add3(double x, double y, double z){ return 0.0+x+y+z; }
static void norm3(const double* v, double* o){
  double k=sqrt(add3(v[0]*v[0],v[1]*v[1],v[2]*v[2])); if(k==0.0) k=1.0;
  for(int i=0;i<3;i++) o[i]=v[i]/k; }
static int three(Obj* o, double* v){ Obj** e=items(o,3); if(!e) return 0; for(int c=0;c<3;c++) v[c]=num(e[c]); return !P.err(); }
static Obj* f_norm(ARGS){ NEED(1); double v[3]; if(!three(a[0],v)) return 0; norm3(v,v); return row(v,3); }
static Obj* f_mul_v(ARGS){ NEED(2); double m[9], v[3], o[3]; if(!get(a[0],m,3)||!three(a[1],v)) return 0;
  for(int i=0;i<3;i++) o[i]=add3(m[3*i]*v[0],m[3*i+1]*v[1],m[3*i+2]*v[2]);
  return row(o,3); }
static Obj* f_align(ARGS){ NEED(2); double x[3], y[3]; if(!three(a[0],x)||!three(a[1],y)) return 0;
  norm3(x,x); norm3(y,y);
  double v0=x[1]*y[2]-x[2]*y[1], v1=x[2]*y[0]-x[0]*y[2], v2=x[0]*y[1]-x[1]*y[0], c=add3(x[0]*y[0],x[1]*y[1],x[2]*y[2]);
  if(c<-0.9999){ double t[9]={-1,0,0, 0,-1,0, 0,0,1}; return put(t,3); }
  double k=1.0/(1.0+c), m[9]={0,-v2,v1, v2,0,-v0, -v1,v0,0}, q[9], o[9];
  mul3(m,m,q);
  for(int i=0;i<9;i++) o[i]=(i%4==0?1:0)+m[i]+k*q[i];
  return put(o,3); }
static Obj* f_yaw_m(ARGS){ NEED(1); double m[9]; if(!get(a[0],m,3)) return 0;
  double g=P.atan2(m[2],m[8]), c=P.cos(g), s=P.sin(g), o[9]={c,0,s, 0,1,0, -s,0,c};
  return put(o,3); }
static void unturn(const double* e, double* o){
  double x=e[0]*RAD, y=e[1]*RAD, z=e[2]*RAD, cx=P.cos(x), sx=P.sin(x), cy=P.cos(y), sy=P.sin(y), cz=P.cos(z), sz=P.sin(z), t[9];
  double X[9]={1,0,0, 0,cx,-sx, 0,sx,cx}, Y[9]={cy,0,sy, 0,1,0, -sy,0,cy}, Z[9]={cz,-sz,0, sz,cz,0, 0,0,1};
  mul3(Y,X,t); mul3(Z,t,o); }
static Obj* f_euler_to_m(ARGS){ NEED(1); double e[3], o[9]; if(!three(a[0],e)) return 0; unturn(e,o); return put(o,3); }

/* battle_retarget.Retarget.frame: turns(pairs, matrices, order, rest). In numbers of the machine's own
   kind, as bytes: pairs [battle joint; tr(rot(map rest)), correction, rot(battle rest)] as two objects,
   order [joint, parent] parents first, rest [rot(local)]; matrices: the map joints' world matrices
   -> ({joint: world turn}, {mapped joint: turn on its parent}) */
#define JOINTS 512
static void tmul(const double* p, const double* b, double* o){   /* mul(tr(p), b) */
  double t[9]={p[0],p[3],p[6],p[1],p[4],p[7],p[2],p[5],p[8]}; mul3(t,b,o); }
static void euler3(const double* m, double* e){
  double sy=-m[6];
  sy=sy<1.0?sy:1.0; sy=sy>-1.0?sy:-1.0;
  e[1]=P.asin(sy);
  if(fabs(sy)<0.99999){ e[0]=P.atan2(m[7],m[8]); e[2]=P.atan2(m[3],m[0]); }
  else { e[0]=P.atan2(-m[5],m[4]); e[2]=0.0; }
  for(int i=0;i<3;i++) e[i]=e[i]*DEG; }
static int keep(Obj* d, Obj* key, Obj* v){ if(!v) return 0; int r=P.dict_set(d,key,v); P.decref(v); return r==0; }
static Obj* f_turns(ARGS){ NEED(6);   /* (joints, pair matrices, matrices, order, rest, indices) */
  static double bw[JOINTS][9], want[JOINTS][9]; static char has[JOINTS];
  if(!IS(a[2],List)||!IS(a[5],Tuple)){ P.err_set(K.TypeError,"mathfast: a list expected"); return 0; }
  const int32_t *pj=(const int32_t*)P.bytes_at(a[0]), *od=(const int32_t*)P.bytes_at(a[3]);
  const double *pm=(const double*)P.bytes_at(a[1]), *re=(const double*)P.bytes_at(a[4]);
  ptrdiff_t np=P.bytes_len(a[0])/4, no=P.bytes_len(a[3])/8, nj=P.bytes_len(a[4])/72; Obj **ms=((ListObj*)a[2])->item, **ix=((TupleObj*)a[5])->item;
  if(P.err()) return 0;
  if(nj>JOINTS||((ListObj*)a[2])->n<np||P.bytes_len(a[1])<np*216||((TupleObj*)a[5])->n<nj){ P.err_set(K.TypeError,"mathfast: too many joints"); return 0; }
  memset(has,0,sizeof has);
  for(ptrdiff_t i=0;i<np;i++){ double m[12], r[9], t[9]; int32_t b=pj[i];
    if(b<0||b>=nj){ P.err_set(K.TypeError,"mathfast: no such joint"); return 0; }
    if(!get(ms[i],m,4)) return 0;
    rot3(m,4,r); mul3(r,pm+27*i,t); mul3(t,pm+27*i+9,r); mul3(r,pm+27*i+18,want[b]); has[b]=1; }
  Obj *w=P.dict_new(), *d=P.dict_new(), *two=P.tuple_new(2); if(!d||!w||!two) return 0;
  P.tuple_set(two,0,w); P.tuple_set(two,1,d);
  static const double ONE[9]={1,0,0,0,1,0,0,0,1};
  for(ptrdiff_t q=0;q<no;q++){ int32_t i=od[2*q], up=od[2*q+1];
    if(i<0||i>=nj||up>=nj){ P.err_set(K.TypeError,"mathfast: no such joint"); goto no; }
    const double* pr=up>=0?bw[up]:ONE;
    if(has[i]){ double l[9]; tmul(pr,want[i],l); memcpy(bw[i],want[i],sizeof bw[i]);
      if(!keep(d,ix[i],put(l,3))) goto no; }
    else mul3(pr,re+9*i,bw[i]);
    if(!keep(w,ix[i],put(bw[i],3))) goto no; }
  if(!P.err()) return two;
no: P.decref(two); return 0; }
/* eulers({joint: turn}, strips): track_euler of each; strips[joint] None or (before or None, after or None) */
static Obj* f_eulers(ARGS){ NEED(2);
  ptrdiff_t at=0; Obj *k, *v, *d; if(!IS(a[1],List)){ P.err_set(K.TypeError,"mathfast: a list expected"); return 0; }
  ListObj* st=(ListObj*)a[1]; if(!(d=P.dict_new())) return 0;
  while(P.dict_next(a[0],&at,&k,&v)){
    long i=P.as_long(k); double m[9], b[9], t[9], e[3];
    if(i<0||i>=st->n){ P.err_set(K.TypeError,"mathfast: no such joint"); goto no; }
    if(!get(v,m,3)) goto no;
    if(st->item[i]!=K.None){ Obj** s=items(st->item[i],2); if(!s) goto no;
      if(s[0]!=K.None){ if(!get(s[0],b,3)) goto no; mul3(b,m,t); memcpy(m,t,sizeof m); }
      if(s[1]!=K.None){ if(!get(s[1],b,3)) goto no; mul3(m,b,t); memcpy(m,t,sizeof m); } }
    euler3(m,e);
    if(!keep(d,k,row(e,3))) goto no; }
  if(!P.err()) return d;
no: P.decref(d); return 0; }


/* ---- 3x4 (gmodel.py) */
static void mul4(const double* a, const double* b, double* o){
  for(int i=0;i<3;i++){ const double* r=a+4*i;
    for(int j=0;j<3;j++) o[4*i+j]=r[0]*b[j]+r[1]*b[4+j]+r[2]*b[8+j];
    o[4*i+3]=r[0]*b[3]+r[1]*b[7]+r[2]*b[11]+r[3]; } }
static const double ID[12]={1,0,0,0, 0,1,0,0, 0,0,1,0};
static void euler(double rx, double ry, double rz, long order, double* o){
  if(order==1&&rx!=0.0&&ry!=0.0&&rz!=0.0){
    double x=rx*RAD, y=ry*RAD, z=rz*RAD;
    double cx=P.cos(x), sx=P.sin(x), cy=P.cos(y), sy=P.sin(y), cz=P.cos(z), sz=P.sin(z), p=sy*sx, q=sy*cx;
    double m[12]={cz*cy, cz*p-sz*cx, cz*q+sz*sx, 0.0, sz*cy, sz*p+cz*cx, sz*q-cz*sx, 0.0, -sy, cy*sx, cy*cx, 0.0};
    memcpy(o,m,sizeof m); return; }
  static const char* ORD[]={"xyz","xyz","yzx","zxy","xzy","yxz","zyx","xyz","yzx","zxy","xzy","yxz","zyx"};
  const char* s=ORD[order>=1&&order<=12?order:0];
  memcpy(o,ID,sizeof ID);
  for(int i=0;i<3;i++){
    double v=s[i]=='x'?rx:s[i]=='y'?ry:rz, t[12];
    if(v==0.0) continue;
    double c=P.cos(v*RAD), k=P.sin(v*RAD);
    double X[12]={1,0,0,0, 0,c,-k,0, 0,k,c,0}, Y[12]={c,0,k,0, 0,1,0,0, -k,0,c,0}, Z[12]={c,-k,0,0, k,c,0,0, 0,0,1,0};
    mul4(s[i]=='x'?X:s[i]=='y'?Y:Z,o,t); memcpy(o,t,sizeof t); } }
static void before(double x, double y, double z, double* m){   /* mat_trans * m */
  double t[12]={1,0,0,x, 0,1,0,y, 0,0,1,z}, o[12]; mul4(t,m,o); memcpy(m,o,sizeof o); }
static void after(double* m, const double* b){ double o[12]; mul4(m,b,o); memcpy(m,o,sizeof o); }
static void after_t(double x, double y, double z, double* m){ double t[12]={1,0,0,x, 0,1,0,y, 0,0,1,z}; after(m,t); }
/* GNode.local_matrix */
static void local(const double* v, unsigned long f, long order, double* m){
  double t[12];
  memcpy(m,ID,sizeof ID);
  if(f&0x10){
    euler(v[3],v[4],v[5],order,m);
    if(f&0x40){ euler(v[9],v[10],v[11],order,t); double o[12]; mul4(t,m,o); memcpy(m,o,sizeof o); }
    if(f&0x800){ euler(v[24],v[25],v[26],order,t); after(m,t); }
    if(f&0x80){ after_t(-v[12],-v[13],-v[14],m); before(v[12],v[13],v[14],m);
      if(f&0x200) before(v[18],v[19],v[20],m); } }
  if(f&0x8){
    double s[12]={v[0],0,0,0, 0,v[1],0,0, 0,0,v[2],0};
    if(f&0x100){ after_t(-v[15],-v[16],-v[17],s); before(v[15],v[16],v[17],s);
      if(f&0x400) before(v[21],v[22],v[23],s); }
    after(m,s); }
  if(f&0x20){ m[3]+=v[6]; m[7]+=v[7]; m[11]+=v[8]; } }
static Obj* f_mat_mul(ARGS){ NEED(2); double x[12],y[12],o[12]; if(!get(a[0],x,4)||!get(a[1],y,4)) return 0; mul4(x,y,o); return put(o,4); }
static Obj* f_mat_euler(ARGS){ if(n!=3&&n!=4) NEED(4);
  double x=num(a[0]), y=num(a[1]), z=num(a[2]), o[12]; long k=n==4?P.as_long(a[3]):1; if(P.err()) return 0;
  euler(x,y,z,k,o); return put(o,4); }

/* gmodel.World: one record per joint of the scene, in a bytearray's memory that mathfast.py owns */
typedef struct { double rest[27], val[27], loc[12]; long parent, order; unsigned long flags, used; long have, fresh; } Joint;
static Obj* f_joint_size(ARGS){ NEED(0); (void)a; return P.long_new((long)sizeof(Joint)); }
/* joint(address, index, parent, flags, order, values) */
static Obj* f_joint(ARGS){ NEED(6);
  Joint* j=(Joint*)(uintptr_t)num(a[0])+P.as_long(a[1]); Obj** v=items(a[5],27); if(!v) return 0;
  j->parent=P.as_long(a[2]); j->flags=(unsigned long)num(a[3]); j->order=P.as_long(a[4]); j->have=j->fresh=0;
  for(int i=0;i<27;i++) j->rest[i]=num(v[i]);
  if(P.err()) return 0;
  P.incref(K.None); return K.None; }
/* a world matrix (new or kept) into out, with its parents'. fl: 0, or pose is {joint: {channel: [value
   per frame]}} with the flags {joint: flags} in fl, and the frame is t */
static Obj* world_t(Joint* js, Obj** out, Obj** ups, Obj** ms, Obj* pose, long i, Obj* ident, Obj** ix, int deep, Obj* fl, ptrdiff_t t){
  if(out[i]!=K.None) return out[i];
  Joint* j=js+i; Obj* up=ident;
  if(deep>4000){ P.err_set(K.TypeError,"mathfast: joints in a circle"); return 0; }
  if(j->parent>=0&&!(up=world_t(js,out,ups,ms,pose,j->parent,ident,ix,deep+1,fl,t))) return 0;
  double val[27]; unsigned long f=j->flags;
  memcpy(val,j->rest,sizeof val);
  Obj* p=P.dict_get(pose,ix[i]);
  if(p){
    Obj *g=fl?P.dict_get(fl,ix[i]):P.dict_get(p,K.flags), *vs=fl?p:P.dict_get(p,K.values), *ch, *v; ptrdiff_t at=0;
    if(!g||!vs){ P.err_set(K.TypeError,"mathfast: a pose without flags or values"); return 0; }
    f|=(unsigned long)num(g);
    while(P.dict_next(vs,&at,&ch,&v)){ long c=P.as_long(ch); double d;
      if(fl){ Obj** e=items(v,t+1); if(!e) return 0; v=e[t]; }
      d=num(v); if(c>=0&&c<27) val[c]=d; }
    if(P.err()) return 0; }
  int same=j->have&&j->used==f&&!memcmp(val,j->val,sizeof val);
  if(!same){ local(val,f,j->order,j->loc); memcpy(j->val,val,sizeof val); j->used=f; j->have=1; }
  if(!same||!j->fresh||ups[i]!=up){
    double u[12], o[12]; if(!get(up,u,4)) return 0;
    mul4(u,j->loc,o);
    Obj *m=put(o,4), *old; if(!m) return 0;
    old=ms[i]; ms[i]=m; P.decref(old);
    P.incref(up); old=ups[i]; ups[i]=up; P.decref(old); j->fresh=1; }
  P.incref(ms[i]); P.decref(out[i]); out[i]=ms[i];
  return out[i]; }
static Obj* world(Joint* js, Obj** out, Obj** ups, Obj** ms, Obj* pose, long i, Obj* ident, Obj** ix, int deep){
  return world_t(js,out,ups,ms,pose,i,ident,ix,deep,0,0); }
/* world(address, out, ups, ms, pose, index, identity, indices) */
static Obj* f_world(ARGS){ NEED(8);
  long i=P.as_long(a[5]), k=(long)((ListObj*)a[1])->n;
  if(i<0) i+=k;
  if(i<0||i>=k){ P.err_set(K.TypeError,"mathfast: no such joint"); return 0; }
  Obj* m=world((Joint*)(uintptr_t)num(a[0]),((ListObj*)a[1])->item,((ListObj*)a[2])->item,((ListObj*)a[3])->item,a[4],i,a[6],((TupleObj*)a[7])->item,0);
  if(m) P.incref(m);
  return m; }
/* worlds(the arguments of world without the index): all of them into out */
static Obj* f_worlds(ARGS){ NEED(7); long k=(long)((ListObj*)a[1])->n;
  for(long i=0;i<k;i++)
    if(!world((Joint*)(uintptr_t)num(a[0]),((ListObj*)a[1])->item,((ListObj*)a[2])->item,((ListObj*)a[3])->item,a[4],i,a[5],((TupleObj*)a[6])->item,0)) return 0;
  P.incref(a[1]); return a[1]; }
/* battle_attacks.Clip.worlds: clip_worlds(address, ups, ms, identity, indices, flags, channels, frames) */
static Obj* f_clip_worlds(ARGS){ NEED(8); long k=(long)((ListObj*)a[1])->n; ptrdiff_t m=P.as_long(a[7]);
  Obj* l=P.list_new(m<0?0:m); if(!l) return 0;
  for(ptrdiff_t t=0;t<m;t++){ Obj* o=P.list_new(k); if(!o){ P.decref(l); return 0; }
    for(long i=0;i<k;i++){ P.incref(K.None); ((ListObj*)o)->item[i]=K.None; }
    ((ListObj*)l)->item[t]=o;
    for(long i=0;i<k;i++)
      if(!world_t((Joint*)(uintptr_t)num(a[0]),((ListObj*)o)->item,((ListObj*)a[1])->item,((ListObj*)a[2])->item,a[6],i,a[3],((TupleObj*)a[4])->item,0,a[5],t)){ P.decref(l); return 0; } }
  return l; }
/* battle_stances.crosses(p, q, sheet) -> [(column, piece), ...], some of them more than once */
#define SHEET 4096
static Obj* f_crosses(ARGS){ NEED(3);
  static double v[SHEET][3]; static ptrdiff_t at[SHEET+1];
  double p[3], q[3], d[3]; ptrdiff_t n0=0, nc, cnt=0; static int hit[2*SHEET][2];
  if(!three(a[0],p)||!three(a[1],q)) return 0;
  if(!IS(a[2],List)||(nc=((ListObj*)a[2])->n)>SHEET){ P.err_set(K.TypeError,"mathfast: a list expected"); return 0; }
  for(ptrdiff_t c=0;c<nc;c++){ ListObj* l=(ListObj*)((ListObj*)a[2])->item[c]; at[c]=n0;
    if(!IS(l,List)||n0+l->n>SHEET){ P.err_set(K.TypeError,"mathfast: a list expected"); return 0; }
    for(ptrdiff_t k=0;k<l->n;k++) if(!three(l->item[k],v[n0++])) return 0; }
  at[nc]=n0;
  for(int i=0;i<3;i++) d[i]=q[i]-p[i];
  for(ptrdiff_t c=0;c+1<nc;c++){ ptrdiff_t m=at[c+1]-at[c], r=at[c+2]-at[c+1]; if(r<m) m=r;
    double (*L)[3]=v+at[c], (*R)[3]=v+at[c+1];
    for(ptrdiff_t k=0;k+1<m;k++) for(int t=0;t<2;t++){
      const double *t0=t?R[k+1]:L[k], *t1=t?L[k+1]:R[k], *t2=t?R[k]:L[k+1]; double e1[3], e2[3], s[3];
      for(int i=0;i<3;i++){ e1[i]=t1[i]-t0[i]; e2[i]=t2[i]-t0[i]; }
      double h[3]={d[1]*e2[2]-d[2]*e2[1], d[2]*e2[0]-d[0]*e2[2], d[0]*e2[1]-d[1]*e2[0]}, g=e1[0]*h[0]+e1[1]*h[1]+e1[2]*h[2];
      if(fabs(g)<1e-9) continue;
      for(int i=0;i<3;i++) s[i]=p[i]-t0[i];
      double u=(s[0]*h[0]+s[1]*h[1]+s[2]*h[2])/g; if(!(0<=u&&u<=1)) continue;
      double w[3]={s[1]*e1[2]-s[2]*e1[1], s[2]*e1[0]-s[0]*e1[2], s[0]*e1[1]-s[1]*e1[0]}, y=(d[0]*w[0]+d[1]*w[1]+d[2]*w[2])/g, z;
      if(!(y>=0&&u+y<=1)) continue;
      z=(e2[0]*w[0]+e2[1]*w[1]+e2[2]*w[2])/g; if(!(0<=z&&z<=1)) continue;
      if(cnt&&hit[cnt-1][0]==c&&hit[cnt-1][1]==k) continue;
      hit[cnt][0]=(int)c; hit[cnt++][1]=(int)k; } }
  Obj* l=P.list_new(2*cnt); if(!l) return 0;
  for(ptrdiff_t i=0;i<2*cnt;i++){ Obj* t=P.tuple_new(2); if(!t){ P.decref(l); return 0; }
    P.tuple_set(t,0,P.long_new(hit[i/2][0]+(i&1))); P.tuple_set(t,1,P.long_new(hit[i/2][1])); ((ListObj*)l)->item[i]=t; }
  return l; }
/* GEnvelope.blend_matrix(influences, {node: matrix}) */
static Obj* f_blend(ARGS){ NEED(2); double o[12]={0}, m[12]; ptrdiff_t k=IS(a[0],List)?((ListObj*)a[0])->n:IS(a[0],Tuple)?((TupleObj*)a[0])->n:-1;
  Obj** e=k<0?0:items(a[0],k); if(!e){ P.err_set(K.TypeError,"mathfast: a list expected"); return 0; }
  for(ptrdiff_t i=0;i<k;i++){ Obj **t=items(e[i],2), *b=t?P.dict_get(a[1],t[0]):0; double w;
    if(!b){ P.err_set(K.TypeError,"mathfast: a joint without a matrix"); return 0; }
    if(!get(b,m,4)) return 0;
    w=num(t[1]); for(int c=0;c<12;c++) o[c]+=w*m[c]; }
  if(P.err()) return 0;
  return put(o,4); }
/* battle_retarget.MapWorld: pivot(m, values) moves the origin to the rotate pivot */
static Obj* f_pivot(ARGS){ NEED(2); double m[12]; Obj** v=items(a[1],15); if(!v||!get(a[0],m,4)) return 0;
  double x=num(v[12]), y=num(v[13]), z=num(v[14]);
  for(int i=0;i<3;i++){ double* r=m+4*i; r[3]=0.0+r[0]*x+r[1]*y+r[2]*z+r[3]; }
  return put(m,4); }

/* ---- animations. A curve's value at a frame (a new reference); from: where the last search ended or 0 */
#define KEY(i, w) (((TupleObj*)k[i])->item[w])
static Obj* value(Obj* cu, double fr, ptrdiff_t* from){
  Obj *ks=P.dict_get(cu,K.keys), *v; ptrdiff_t nk=((ListObj*)ks)->n; Obj** k=((ListObj*)ks)->item;
  if(!nk){ v=P.dict_get(cu,K.konst); if(!v) return P.float_new(0.0); }
  else if(fr<=num(KEY(0,0))) v=KEY(0,1);
  else if(fr>=num(KEY(nk-1,0))) v=KEY(nk-1,1);
  else {
    ptrdiff_t lo=1, hi=nk-1;
    if(from&&*from){ lo=*from; while(num(KEY(lo,0))<fr) lo++; hi=lo; }
    while(lo<hi){ ptrdiff_t mid=(lo+hi)/2; if(num(KEY(mid,0))<fr) lo=mid+1; else hi=mid; }
    if(from) *from=lo;
    double a0=num(KEY(lo-1,0)), b0=num(KEY(lo,0)), a1=num(KEY(lo-1,1)), b1=num(KEY(lo,1));
    double s=b0!=a0?(fr-a0)/(b0-a0):0.0;
    return P.float_new(a1+(b1-a1)*s); }
  P.incref(v); return v; }
#undef KEY
/* GAnim.sample(tracks, frame, shared) */
static Obj* f_sample(ARGS){ NEED(3);
  double fr=num(a[1]); long share=P.as_long(a[2]); Obj* pose=P.dict_new(); if(!pose) return 0;
  ptrdiff_t nt=((ListObj*)a[0])->n;
  for(ptrdiff_t t=0;t<nt;t++){
    Obj *tr=((ListObj*)a[0])->item[t], *cs=P.dict_get(tr,K.curves), *vals, *e=share?P.dict_get(tr,K.still):0; int still=share!=0;
    if(e){ P.dict_set(pose,P.dict_get(tr,K.node),e); continue; }   /* a joint that never moves: one entry for all frames */
    vals=P.dict_new(); e=P.dict_new();
    for(ptrdiff_t c=0;c<((ListObj*)cs)->n;c++){
      Obj *cu=((ListObj*)cs)->item[c];
      if(((ListObj*)P.dict_get(cu,K.keys))->n>1) still=0;
      keep(vals,P.dict_get(cu,K.channel),value(cu,fr,0)); }
    P.dict_set(e,K.flags,P.dict_get(tr,K.flags)); P.dict_set(e,K.values,vals); P.decref(vals);
    if(still) P.dict_set(tr,K.still,e);
    P.dict_set(pose,P.dict_get(tr,K.node),e); P.decref(e); }
  if(P.err()){ P.decref(pose); return 0; }
  return pose; }
/* GAnim.channels(tracks, first frame, last frame) -> ({joint: flags}, {joint: {channel: [value per frame]}}) */
static Obj* f_channels(ARGS){ NEED(3);
  long s=P.as_long(a[1]), e=P.as_long(a[2]), m=e-s+1; Obj *fl=P.dict_new(), *ch=P.dict_new(), *two=P.tuple_new(2);
  if(!fl||!ch||!two) return 0;
  P.tuple_set(two,0,fl); P.tuple_set(two,1,ch);
  for(ptrdiff_t t=0;t<((ListObj*)a[0])->n&&m>0;t++){
    Obj *tr=((ListObj*)a[0])->item[t], *cs=P.dict_get(tr,K.curves), *d=P.dict_new(); if(!d) goto no;
    P.dict_set(fl,P.dict_get(tr,K.node),P.dict_get(tr,K.flags));
    if(((ListObj*)cs)->n) P.dict_set(ch,P.dict_get(tr,K.node),d);
    P.decref(d);
    for(ptrdiff_t c=0;c<((ListObj*)cs)->n;c++){
      Obj *cu=((ListObj*)cs)->item[c], *l=P.list_new(m); ptrdiff_t from=0; if(!l) goto no;
      for(long i=0;i<m;i++) if(!(((ListObj*)l)->item[i]=value(cu,(double)(s+i),&from))){ P.decref(l); goto no; }
      if(!keep(d,P.dict_get(cu,K.channel),l)) goto no; } }
  if(!P.err()) return two;
no: P.decref(two); return 0; }
/* s16 keys (GAnim._curve): keys(data, offset, count, divisor) -> [(frame, value)] */
static Obj* f_keys(ARGS){ NEED(4);
  const unsigned char* d=(const unsigned char*)P.bytes_at(a[0]); long at=P.as_long(a[1]), k=P.as_long(a[2]); double q=num(a[3]);
  if(P.err()) return 0;
  Obj* l=P.list_new(k); if(!l) return 0;
  for(long i=0;i<k;i++){ const unsigned char* b=d+at+4*i;
    Obj* t=P.tuple_new(2); if(!t){ P.decref(l); return 0; }
    P.tuple_set(t,0,P.long_new((int16_t)(b[0]<<8|b[1]))); P.tuple_set(t,1,P.float_new((int16_t)(b[2]<<8|b[3])/q));
    ((ListObj*)l)->item[i]=t; }
  return l; }
/* battle_retarget.unwrap */
static Obj* f_unwrap(ARGS){ NEED(1); ptrdiff_t k=IS(a[0],List)?((ListObj*)a[0])->n:-1;
  if(k<0){ P.err_set(K.TypeError,"mathfast: a list expected"); return 0; }
  Obj* l=P.list_new(k); if(!l) return 0;
  double prev=0;
  for(ptrdiff_t i=0;i<k;i++){ Obj* o=((ListObj*)a[0])->item[i]; double v=num(o), w=v;
    if(i){ while(v-prev>180) v-=360; while(v-prev<-180) v+=360; }
    if(v==w){ P.incref(o); } else if(!(o=P.float_new(v))){ P.decref(l); return 0; }
    ((ListObj*)l)->item[i]=o; prev=v; }
  if(P.err()){ P.decref(l); return 0; }
  return l; }
/* write_ga: one channel's keys. curve(values, frames, scratch bytearray's address) ->
   (shift, last frame, count, bytes); None: a key does not fit, Python says so */
static Obj* f_curve(ARGS){ NEED(3);
  if(!IS(a[0],List)||!IS(a[1],List)){ P.err_set(K.TypeError,"mathfast: lists expected"); return 0; }
  ptrdiff_t k=((ListObj*)a[0])->n, kf=((ListObj*)a[1])->n; Obj **v=((ListObj*)a[0])->item, **f=((ListObj*)a[1])->item;
  unsigned char* out=(unsigned char*)(uintptr_t)num(a[2]);
  double mx=0; int shift=0; long cnt=0, r1=0, r2=0, last=0;
  for(ptrdiff_t i=0;i<k;i++){ double x=fabs(num(v[i])); if(!(x<1e30)) goto no; if(x>mx) mx=x; }
  if(mx==0) mx=1.0;
  while(shift<15&&mx*(double)(1<<(shift+1))<32000) shift++;
  if(k>kf) k=kf;
  for(ptrdiff_t i=0;i<k;i++){
    double x=rint(num(v[i])*(double)(1<<shift)); long fr=P.as_long(f[i]);
    if(x<-32768||x>32767||fr<-32768||fr>32767) goto no;
    long r=(long)x;
    if(cnt>=2&&r1==r&&r2==r) cnt--; else { r2=r1; r1=r; }
    unsigned char* o=out+4*cnt++; o[0]=(unsigned char)(fr>>8); o[1]=(unsigned char)fr; o[2]=(unsigned char)(r>>8); o[3]=(unsigned char)r; last=fr; }
  if(P.err()) return 0;
  { Obj* t=P.tuple_new(4); if(!t) return 0;
    P.tuple_set(t,0,P.long_new(shift)); P.tuple_set(t,1,P.long_new(last)); P.tuple_set(t,2,P.long_new(cnt));
    P.tuple_set(t,3,P.bytes_new((char*)out,4*cnt)); return t; }
no:
  if(P.err()) return 0;
  P.incref(K.None); return K.None; }

#define F(x) {#x, (void*)f_##x, 0x80, 0}   /* METH_FASTCALL */
static MethodDef DEFS[]={F(mul),F(rot),F(tr),F(pos),F(norm),F(mul_v),F(align),F(yaw_m),F(euler_xyz),F(euler_to_m),F(turns),F(eulers),
  F(mat_mul),F(mat_euler),F(joint_size),F(joint),F(world),F(worlds),F(clip_worlds),F(crosses),F(blend),F(pivot),F(sample),F(channels),F(keys),F(unwrap),F(curve)};
#undef F
/* api: the addresses in P's order; konst: the objects in K's order. A dict {name: function} */
Obj* fe10_math(void** api, Obj** konst){
  memcpy(&P,api,sizeof P); memcpy(&K,konst,sizeof K);
  Obj* d=P.dict_new(); if(!d) return 0;
  for(size_t i=0;i<sizeof DEFS/sizeof *DEFS;i++){
    Obj* f=P.cfunction(DEFS+i,0,0); if(!f) return 0;
    Obj* nm=P.bytes_new(DEFS[i].name,(ptrdiff_t)strlen(DEFS[i].name)); P.dict_set(d,nm,f); P.decref(nm); P.decref(f); }
  return d; }
