// Rubik two-phase search core (C, compiled to WebAssembly; also native-testable).
#include <stdint.h>
#ifndef SEED_BASE
#define SEED_BASE 0
#endif
static void *memcpy(void*d,const void*s,unsigned long n){unsigned char*dd=d;const unsigned char*ss=s;for(unsigned long i=0;i<n;i++)dd[i]=ss[i];return d;}
#ifdef __wasm__
#define EXPORT __attribute__((visibility("default")))
#else
#define EXPORT
#endif
static const uint8_t BASIC_CP[6][8]={{3,0,1,2,4,5,6,7},{4,1,2,0,7,5,6,3},{1,5,2,3,0,4,6,7},{0,1,2,3,5,6,7,4},{0,2,6,3,4,1,5,7},{0,1,3,7,4,5,2,6}};
static const uint8_t BASIC_CO[6][8]={{0,0,0,0,0,0,0,0},{2,0,0,1,1,0,0,2},{1,2,0,0,2,1,0,0},{0,0,0,0,0,0,0,0},{0,1,2,0,0,2,1,0},{0,0,1,2,0,0,2,1}};
static const uint8_t BASIC_EP[6][12]={{3,0,1,2,4,5,6,7,8,9,10,11},{8,1,2,3,11,5,6,7,4,9,10,0},{0,9,2,3,4,8,6,7,1,5,10,11},{0,1,2,3,5,6,7,4,8,9,10,11},{0,1,10,3,4,5,9,7,8,2,6,11},{0,1,2,11,4,5,6,10,8,9,3,7}};
static const uint8_t BASIC_EO[6][12]={{0,0,0,0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0,0,0,0},{0,1,0,0,0,1,0,0,1,1,0,0},{0,0,0,0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0,0,0,0},{0,0,0,1,0,0,0,1,0,0,1,1}};
typedef struct{uint8_t cp[8],co[8],ep[12],eo[12];}Cubie;
static Cubie MOVES[18];
static const uint8_t POP8[256]={0,1,1,2,1,2,2,3,1,2,2,3,2,3,3,4,1,2,2,3,2,3,3,4,2,3,3,4,3,4,4,5,1,2,2,3,2,3,3,4,2,3,3,4,3,4,4,5,2,3,3,4,3,4,4,5,3,4,4,5,4,5,5,6,1,2,2,3,2,3,3,4,2,3,3,4,3,4,4,5,2,3,3,4,3,4,4,5,3,4,4,5,4,5,5,6,2,3,3,4,3,4,4,5,3,4,4,5,4,5,5,6,3,4,4,5,4,5,5,6,4,5,5,6,5,6,6,7,1,2,2,3,2,3,3,4,2,3,3,4,3,4,4,5,2,3,3,4,3,4,4,5,3,4,4,5,4,5,5,6,2,3,3,4,3,4,4,5,3,4,4,5,4,5,5,6,3,4,4,5,4,5,5,6,4,5,5,6,5,6,6,7,2,3,3,4,3,4,4,5,3,4,4,5,4,5,5,6,3,4,4,5,4,5,5,6,4,5,5,6,5,6,6,7,3,4,4,5,4,5,5,6,4,5,5,6,5,6,6,7,4,5,5,6,5,6,6,7,5,6,6,7,6,7,7,8};
static int8_t epPairs[18][4][2];static int epPairN[18];
static void cubie_solved(Cubie*c){for(int i=0;i<8;i++){c->cp[i]=i;c->co[i]=0;}for(int i=0;i<12;i++){c->ep[i]=i;c->eo[i]=0;}}
static void cubie_apply(const Cubie*c,int m,Cubie*n){const Cubie*b=&MOVES[m];
 for(int i=0;i<8;i++){n->cp[i]=c->cp[b->cp[i]];n->co[i]=(c->co[b->cp[i]]+b->co[i])%3;}
 for(int i=0;i<12;i++){n->ep[i]=c->ep[b->ep[i]];n->eo[i]=(c->eo[b->ep[i]]+b->eo[i])&1;}}
static int Cnk(int n,int k){if(k<0||k>n)return 0;int r=1;for(int i=0;i<k;i++)r=r*(n-i)/(i+1);return r;}
static int twistOf(const uint8_t*co){int s=0,m=1;for(int i=0;i<7;i++){s+=co[i]*m;m*=3;}return s;}
static int flipOf(const uint8_t*eo){int s=0,m=1;for(int i=0;i<11;i++){s+=eo[i]*m;m*=2;}return s;}
static int sliceOf(const uint8_t*ep){int s=0,k=0;for(int i=0;i<12;i++)if(ep[i]>=8){k++;s+=Cnk(i,k);}return 494-s;}
static const int FACT8[8]={5040,720,120,24,6,2,1,1};
static int permIdx(const uint8_t*p,int n){int idx=0,mask=0;
 for(int i=0;i<n;i++){int x=p[i];int smaller=POP8[((1<<x)-1)&~mask];
  idx+=smaller*FACT8[i+(8-n)];mask|=1<<x;}return idx;}
static void permFrom(int idx,int n,uint8_t*out){int avail[8];for(int i=0;i<n;i++)avail[i]=i;
 const int f[9]={1,1,2,6,24,120,720,5040,40320};
 for(int i=0;i<n;i++){int d=f[n-1-i];int k=idx/d;idx%=d;out[i]=avail[k];
  for(int j=k;j<n-1;j++)avail[j]=avail[j+1];}}
static uint16_t twistMove[2187*18],flipMove[2048*18],sliceMove[495*18],cornerMove[40320*18];
static uint16_t cornerMove2[40320*10],edgeMove2[40320*10],slicePermMove2[24*10];
static int8_t prunFlipSlice[2048*495],prunTwistSlice[2187*495];
static int8_t prunCornerSlice[40320*24],prunEdgeSlice[40320*24];
static int8_t cpP2dist[40320],euP2dist[40320],esP2dist[24];
static const int P2[10]={0,1,2,9,10,11,4,13,7,16};
static void buildPrun(const uint16_t*ma,int na,const uint16_t*mb,int nb,int nm,int8_t*dist){
 for(int i=0;i<na*nb;i++)dist[i]=-1;dist[0]=0;
 static int frontier[1100000],next[1100000];int fn=1;frontier[0]=0;int dep=0;
 while(fn>0){int nn=0;
  for(int fi=0;fi<fn;fi++){int s=frontier[fi];int a=s/nb,b=s-a*nb;
   for(int j=0;j<nm;j++){int ns=ma[a*nm+j]*nb+mb[b*nm+j];
    if(dist[ns]<0){dist[ns]=dep+1;next[nn++]=ns;}}}
  memcpy(frontier,next,nn*sizeof(int));fn=nn;dep++;}}
static void buildDist1(const uint16_t*move,int n,int nm,int8_t*dist){
 for(int i=0;i<n;i++)dist[i]=-1;dist[0]=0;static int fr[40320],nx[40320];int fn=1;fr[0]=0;int dep=0;
 while(fn>0){int nn=0;for(int i=0;i<fn;i++){int s=fr[i];
   for(int j=0;j<nm;j++){int ns=move[s*nm+j];if(dist[ns]<0){dist[ns]=dep+1;nx[nn++]=ns;}}}
  memcpy(fr,nx,nn*sizeof(int));fn=nn;dep++;}}
EXPORT void init_tables(void){
 for(int f=0;f<6;f++){Cubie cur; cubie_solved(&cur);
  for(int p=0;p<3;p++){Cubie n;
   for(int i=0;i<8;i++){n.cp[i]=cur.cp[BASIC_CP[f][i]];n.co[i]=(cur.co[BASIC_CP[f][i]]+BASIC_CO[f][i])%3;}
   for(int i=0;i<12;i++){n.ep[i]=cur.ep[BASIC_EP[f][i]];n.eo[i]=(cur.eo[BASIC_EP[f][i]]+BASIC_EO[f][i])&1;}
   cur=n;MOVES[f*3+p]=cur;}}
 Cubie c,n;
 for(int i=0;i<2187;i++){cubie_solved(&c);int x=i,s=0;for(int k=0;k<7;k++){c.co[k]=x%3;s+=c.co[k];x/=3;}c.co[7]=(3-s%3)%3;
  for(int m=0;m<18;m++){cubie_apply(&c,m,&n);twistMove[i*18+m]=twistOf(n.co);}}
 for(int i=0;i<2048;i++){cubie_solved(&c);int s=0;for(int k=0;k<11;k++){c.eo[k]=(i>>k)&1;s+=c.eo[k];}c.eo[11]=s&1;
  for(int m=0;m<18;m++){cubie_apply(&c,m,&n);flipMove[i*18+m]=flipOf(n.eo);}}
 for(int i=0;i<495;i++){cubie_solved(&c);int pos[4],rem=494-i;
  for(int k=4;k>=1;k--){int p=k-1;while(Cnk(p+1,k)<=rem)p++;pos[k-1]=p;rem-=Cnk(p,k);}
  int u=0,sl=8;for(int p=0;p<12;p++){int is=0;for(int k=0;k<4;k++)if(pos[k]==p)is=1;c.ep[p]=is?sl++:u++;}
  for(int m=0;m<18;m++){cubie_apply(&c,m,&n);sliceMove[i*18+m]=sliceOf(n.ep);}}
 for(int i=0;i<40320;i++){cubie_solved(&c);permFrom(i,8,c.cp);
  for(int m=0;m<18;m++){cubie_apply(&c,m,&n);cornerMove[i*18+m]=permIdx(n.cp,8);}
  for(int j=0;j<10;j++){cubie_apply(&c,P2[j],&n);cornerMove2[i*10+j]=permIdx(n.cp,8);}}
 for(int i=0;i<40320;i++){cubie_solved(&c);permFrom(i,8,c.ep);
  for(int j=0;j<10;j++){cubie_apply(&c,P2[j],&n);edgeMove2[i*10+j]=permIdx(n.ep,8);}}
 for(int i=0;i<24;i++){cubie_solved(&c);uint8_t pp[4];permFrom(i,4,pp);
  for(int k=0;k<4;k++)c.ep[8+k]=pp[k]+8;
  for(int j=0;j<10;j++){cubie_apply(&c,P2[j],&n);uint8_t q[4];for(int k=0;k<4;k++)q[k]=n.ep[8+k]-8;slicePermMove2[i*10+j]=permIdx(q,4);}}
 buildPrun(flipMove,2048,sliceMove,495,18,prunFlipSlice);
 buildPrun(twistMove,2187,sliceMove,495,18,prunTwistSlice);
 buildPrun(cornerMove2,40320,slicePermMove2,24,10,prunCornerSlice);
 buildPrun(edgeMove2,40320,slicePermMove2,24,10,prunEdgeSlice);
 buildDist1(cornerMove2,40320,10,cpP2dist);
 buildDist1(edgeMove2,40320,10,euP2dist);
 buildDist1(slicePermMove2,24,10,esP2dist);
 for(int m=0;m<18;m++){int nn=0;for(int i=0;i<12;i++)if(MOVES[m].ep[i]!=i){epPairs[m][nn][0]=i;epPairs[m][nn][1]=MOVES[m].ep[i];nn++;}epPairN[m]=nn;}
}
// search
static long nodes,cap;static int spent,leaves,p2calls,solLen,Lglob,d1maxGlob,seedGlob,slackGlob;
static int path1[40],path2[40],solMoves[40],solTotal;
static uint8_t epCur[12];


static int cand[40*18],candKey[40*18],candA[40*18],candB[40*18],candC[40*18],candD[40*18];
static int cand2[40*10],candKey2[40*10],candA2[40*10],candB2[40*10],candC2[40*10];
static int orderIdx(int wantSlice){
 int idx=0,mask=0,pos=0;static const int f4[4]={6,2,1,1};
 for(int i=0;i<12;i++){int v=epCur[i];int isS=v>=8;if(isS!=wantSlice)continue;
  int x=wantSlice?v-8:v;int smaller=POP8[((1<<x)-1)&~mask];
  idx+=smaller*(wantSlice?f4[pos]:FACT8[pos]);mask|=1<<x;pos++;}
 return idx;}
static int dfs2(int depth,int rem,int cp,int eu,int es,int prevFace){
 if(++nodes>cap){spent=1;return 0;}
 int a=prunCornerSlice[cp*24+es],b=prunEdgeSlice[eu*24+es];int h=a>b?a:b;
 if(h==0){solLen=depth;return 1;}
 if(h>rem)return 0;
 int base=depth*10,n=0;
 for(int j=0;j<10;j++){int m=P2[j],f=m/3;
  if(f==prevFace)continue;if(prevFace>=0&&f==(prevFace+3)%6&&f<prevFace)continue;
  int ncp=cornerMove2[cp*10+j],neu=edgeMove2[eu*10+j],nes=slicePermMove2[es*10+j];
  int aa=prunCornerSlice[ncp*24+nes],bb=prunEdgeSlice[neu*24+nes];int nh=aa>bb?aa:bb;
  if(nh>rem-1)continue;
  cand2[base+n]=j;candKey2[base+n]=nh*1000+(((j+1)*(seedGlob+11+SEED_BASE)*2654435761u)>>8)%997;
  candA2[base+n]=ncp;candB2[base+n]=neu;candC2[base+n]=nes;n++;}
 for(int i=1;i<n;i++){int j=cand2[base+i],k=candKey2[base+i],aa=candA2[base+i],bb=candB2[base+i],cc=candC2[base+i],t=i-1;
  while(t>=0&&candKey2[base+t]>k){cand2[base+t+1]=cand2[base+t];candKey2[base+t+1]=candKey2[base+t];candA2[base+t+1]=candA2[base+t];candB2[base+t+1]=candB2[base+t];candC2[base+t+1]=candC2[base+t];t--;}
  cand2[base+t+1]=j;candKey2[base+t+1]=k;candA2[base+t+1]=aa;candB2[base+t+1]=bb;candC2[base+t+1]=cc;}
 for(int i=0;i<n;i++){int j=cand2[base+i];path2[depth]=P2[j];
  if(dfs2(depth+1,rem-1,candA2[base+i],candB2[base+i],candC2[base+i],P2[j]/3))return 1;
  if(spent)return 0;}
 return 0;}
static int dfs1(int depth,int tw,int fl,int sl,int cp,int prevFace){
 if(++nodes>cap){spent=1;return 0;}
 int a=prunFlipSlice[fl*495+sl],b=prunTwistSlice[tw*495+sl];int h=a>b?a:b;
 if(h==0){leaves++;
  int eu=permIdx(epCur,8);uint8_t q[4];for(int i=0;i<4;i++)q[i]=epCur[8+i]-8;int es=permIdx(q,4);
  int aa=prunCornerSlice[cp*24+es],bb=prunEdgeSlice[eu*24+es];int h2=aa>bb?aa:bb;
  if(depth+h2<=Lglob){p2calls++;
   if(dfs2(0,Lglob-depth,cp,eu,es,-1)){
    solTotal=depth+solLen;
    for(int i=0;i<depth;i++)solMoves[i]=path1[i];
    for(int i=0;i<solLen;i++)solMoves[depth+i]=path2[i];
    return 1;}
   if(spent)return 0;}}
 if(depth>=d1maxGlob||depth+h>d1maxGlob)return 0;
 if(slackGlob<90){
  int eu=orderIdx(0),es=orderIdx(1);
  int est=cpP2dist[cp];if(euP2dist[eu]>est)est=euP2dist[eu];if(esP2dist[es]>est)est=esP2dist[es];
  if(depth+h+est>Lglob+slackGlob)return 0;}
 int base=depth*18,n=0;
 for(int m=0;m<18;m++){int f=m/3;
  if(f==prevFace)continue;if(prevFace>=0&&f==(prevFace+3)%6&&f<prevFace)continue;
  int ntw=twistMove[tw*18+m],nfl=flipMove[fl*18+m],nsl=sliceMove[sl*18+m];
  int na=prunFlipSlice[nfl*495+nsl],nb=prunTwistSlice[ntw*495+nsl];int nh=na>nb?na:nb;
  if(depth+1+nh>d1maxGlob)continue;
  cand[base+n]=m;candKey[base+n]=nh*1000+(((m+1)*(seedGlob+7+SEED_BASE)*2654435761u)>>8)%997;
  candA[base+n]=ntw;candB[base+n]=nfl;candC[base+n]=nsl;candD[base+n]=cornerMove[cp*18+m];n++;}
 for(int i=1;i<n;i++){int m=cand[base+i],k=candKey[base+i],aa=candA[base+i],bb=candB[base+i],cc=candC[base+i],dd=candD[base+i],t=i-1;
  while(t>=0&&candKey[base+t]>k){cand[base+t+1]=cand[base+t];candKey[base+t+1]=candKey[base+t];candA[base+t+1]=candA[base+t];candB[base+t+1]=candB[base+t];candC[base+t+1]=candC[base+t];candD[base+t+1]=candD[base+t];t--;}
  cand[base+t+1]=m;candKey[base+t+1]=k;candA[base+t+1]=aa;candB[base+t+1]=bb;candC[base+t+1]=cc;candD[base+t+1]=dd;}
 for(int i=0;i<n;i++){int m=cand[base+i];path1[depth]=m;
  uint8_t tmp[4];int pn=epPairN[m];
  for(int k=0;k<pn;k++)tmp[k]=epCur[epPairs[m][k][1]];
  for(int k=0;k<pn;k++)epCur[epPairs[m][k][0]]=tmp[k];
  if(dfs1(depth+1,candA[base+i],candB[base+i],candC[base+i],candD[base+i],m/3))return 1;
  int inv=(m%3==1)?m:(m/3)*3+(2-m%3);int ipn=epPairN[inv];
  for(int k=0;k<ipn;k++)tmp[k]=epCur[epPairs[inv][k][1]];
  for(int k=0;k<ipn;k++)epCur[epPairs[inv][k][0]]=tmp[k];
  if(spent)return 0;}
 return 0;}
// IO buffers for wasm host
EXPORT uint8_t inbuf[40];
EXPORT int outbuf[64];
EXPORT int attempt(int L,int d1max,int nodeCap,int seed,int slack){
 Cubie c;memcpy(c.cp,inbuf,8);memcpy(c.co,inbuf+8,8);memcpy(c.ep,inbuf+16,12);memcpy(c.eo,inbuf+28,12);
 nodes=0;cap=nodeCap;spent=0;leaves=0;p2calls=0;solTotal=-1;Lglob=L;d1maxGlob=d1max;seedGlob=seed;slackGlob=slack;
 memcpy(epCur,c.ep,12);
 int ok=dfs1(0,twistOf(c.co),flipOf(c.eo),sliceOf(c.ep),permIdx(c.cp,8),-1);
 outbuf[0]=ok?solTotal:-1;outbuf[1]=(int)nodes;outbuf[2]=leaves;outbuf[3]=p2calls;outbuf[4]=spent;
 for(int i=0;i<40;i++)outbuf[5+i]=ok?solMoves[i]:-1;
 return ok;}
// --- premove tail enumeration: top-K tails by heuristic score ---
static int tailK,tailLenGlob,tailCount;
static int tailSeqs[256][6];static int tailScores[256];
static int tailPath[6];
static void tailConsider(int score){
 if(tailCount<tailK){int i=tailCount++;
  while(i>0&&tailScores[i-1]>score){tailScores[i]=tailScores[i-1];for(int k=0;k<6;k++)tailSeqs[i][k]=tailSeqs[i-1][k];i--;}
  tailScores[i]=score;for(int k=0;k<6;k++)tailSeqs[i][k]=tailPath[k];}
 else if(score<tailScores[tailK-1]){int i=tailK-1;
  while(i>0&&tailScores[i-1]>score){tailScores[i]=tailScores[i-1];for(int k=0;k<6;k++)tailSeqs[i][k]=tailSeqs[i-1][k];i--;}
  tailScores[i]=score;for(int k=0;k<6;k++)tailSeqs[i][k]=tailPath[k];}
}
static void tailDfs(int depth,int tw,int fl,int sl,int cp,int prevFace){
 if(depth==tailLenGlob){
  int a=prunFlipSlice[fl*495+sl],b=prunTwistSlice[tw*495+sl];int h1=a>b?a:b;
  int eu=orderIdx(0),es=orderIdx(1);
  int score=3*h1+2*cpP2dist[cp]+2*euP2dist[eu]+esP2dist[es];
  tailConsider(score);return;}
 for(int m=0;m<18;m++){int f=m/3;
  if(f==prevFace)continue;if(prevFace>=0&&f==(prevFace+3)%6&&f<prevFace)continue;
  tailPath[depth]=m;
  uint8_t tmp[4];int pn=epPairN[m];
  for(int k=0;k<pn;k++)tmp[k]=epCur[epPairs[m][k][1]];
  for(int k=0;k<pn;k++)epCur[epPairs[m][k][0]]=tmp[k];
  tailDfs(depth+1,twistMove[tw*18+m],flipMove[fl*18+m],sliceMove[sl*18+m],cornerMove[cp*18+m],f);
  int inv=(m%3==1)?m:(m/3)*3+(2-m%3);int ipn=epPairN[inv];
  for(int k=0;k<ipn;k++)tmp[k]=epCur[epPairs[inv][k][1]];
  for(int k=0;k<ipn;k++)epCur[epPairs[inv][k][0]]=tmp[k];}
}
EXPORT int tailbuf[256*8];
EXPORT int tail_search(int tailLen,int K){
 Cubie c;memcpy(c.cp,inbuf,8);memcpy(c.co,inbuf+8,8);memcpy(c.ep,inbuf+16,12);memcpy(c.eo,inbuf+28,12);
 tailLenGlob=tailLen;tailK=K;tailCount=0;
 for(int k=0;k<6;k++)tailPath[k]=-1;
 memcpy(epCur,c.ep,12);
 tailDfs(0,twistOf(c.co),flipOf(c.eo),sliceOf(c.ep),permIdx(c.cp,8),-1);
 for(int i=0;i<tailCount;i++){tailbuf[i*8]=tailScores[i];
  for(int k=0;k<6;k++)tailbuf[i*8+1+k]=tailSeqs[i][k];}
 return tailCount;}
