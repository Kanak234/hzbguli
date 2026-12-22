// Port of old (v1.2.0) and new traffic followers on the real road graph. Same maths as the UE code.
#include <bits/stdc++.h>
using namespace std; typedef double D;
struct V{D x,y;}; V operator+(V a,V b){return{a.x+b.x,a.y+b.y};}V operator-(V a,V b){return{a.x-b.x,a.y-b.y};}V operator*(V a,D s){return{a.x*s,a.y*s};}
D dot(V a,V b){return a.x*b.x+a.y*b.y;}D len(V a){return hypot(a.x,a.y);}V nrm(V a){D l=len(a);return l<1e-4?V{0,0}:a*(1/l);}
V L(V d){return{d.y,-d.x};}D wrap(D a){while(a>180)a-=360;while(a<-180)a+=360;return a;}D yaw(V d){return atan2(d.y,d.x)*180/M_PI;}
V dir(D y){return{cos(y*M_PI/180),sin(y*M_PI/180)};}D turn(D c,D t,D m){D e=wrap(t-c);return wrap(c+max(-m,min(m,e)));}
vector<V>N;struct E{int u,v;D sp,w;};vector<E>Es;vector<vector<int>>Out;mt19937 rng(7);D rnd(D a,D b){return uniform_real_distribution<D>(a,b)(rng);}
struct Trk{ // spin = turned >=360 deg (net) while staying inside a 12 m circle, within 20 s
 deque<array<D,3>>h;D acc=0,py=0;bool init=false;int spins=0;D maxStep=0;D spinT=0;
 void add(V p,D y,D dt){if(!init){py=y;init=true;}D s=wrap(y-py);acc+=s;py=y;h.push_back({p.x,p.y,acc});if(h.size()>400)h.pop_front();
  bool sp=false;for(int i=(int)h.size()-1;i>=0;i-=5){if(hypot(h[i][0]-p.x,h[i][1]-p.y)>1200)break;if(fabs(acc-h[i][2])>=360){sp=true;break;}}
  if(sp){spinT+=dt;if(spinT<=dt*1.5)spins++;}}};
struct Old{V p;D y;vector<int>q;vector<V>P;D cur=20,des=30;Trk t;D dist=0;
 void ens(){auto pl=[&]{D l=0;for(size_t k=1;k<q.size();k++)l+=len(N[q[k]]-N[q[k-1]]);return l;};int s=0;
  while(pl()<4000&&s++<16){int la=q.back(),pr=q.size()>=2?q[q.size()-2]:-1;if(Out[la].empty())break;V in=pr>=0?nrm(N[la]-N[pr]):V{0,0};int be=Out[la][0];D bs=-2;
   for(int e:Out[la]){int to=Es[e].v;if(to==pr)continue;D al=len(in)<.5?.5:dot(in,nrm(N[to]-N[la]));D sc=al+rnd(-.18,.18);if(sc>bs){bs=sc;be=e;}}
   des=max(18.,min(45.,Es[be].sp));if(Es[be].v==la)break;q.push_back(Es[be].v);}
  P.clear();for(size_t k=0;k<q.size();k++){V d;if(k+1<q.size())d=nrm(N[q[k+1]]-N[q[k]]);else d=nrm(N[q[k]]-N[q[k-1]]);if(k>0&&k+1<q.size()){V a=nrm(nrm(N[q[k]]-N[q[k-1]])+d);if(len(a)>.5)d=a;}P.push_back(N[q[k]]+L(d)*165);}}
 void step(D dt){ens();while(P.size()>=3&&q.size()>=3){V tn=P[1]-p,sd=nrm(P[1]-P[0]);if(len(tn)<350||dot(tn,sd)<=0){q.erase(q.begin());P.erase(P.begin());ens();}else break;}
  V aim=P.back();D rem=1200;V c=p;for(size_t k=1;k<P.size();k++){D s=len(P[k]-c);if(s>=rem){aim=c+(P[k]-c)*(rem/max(s,1.));break;}rem-=s;c=P[k];}
  D dy=len(aim-p)<1e-3?y:yaw(aim-p);D er=fabs(wrap(dy-y));D tk=min(des,34.);if(er>18)tk=min(tk,20.);if(er>42)tk=min(tk,13.);D ar=(tk>cur?18:38)*dt;cur+=max(-ar,min(ar,tk-cur));
  D m=cur/3.6*100*dt;y=turn(y,dy,95*dt);p=p+dir(y)*m;dist+=m;t.add(p,y,dt);}};
const D OFF=165;
struct New{V p;D y;int prev,cur_;deque<int>recent;vector<V>P;D S=0,sp=20,des=30,wb=250;Trk t;D dist=0;D offroad=0;long n=0;
 void app(V a){if(!P.empty()&&len(a-P.back())<40)return;P.push_back(a);}
 int pick(int pr,int at){int be=-1;D bs=-1e9;V in=nrm(N[at]-N[pr]);for(int e:Out[at]){int to=Es[e].v;if(to==at||to<0)continue;D sc=dot(in,nrm(N[to]-N[at]))+rnd(-.35,.35);
   if(to==pr)sc-=10;if(Out[to].size()<=1)sc-=2.5;if(find(recent.begin(),recent.end(),to)!=recent.end())sc-=1.5;if(sc>bs){bs=sc;be=e;}}return be;}
 void emit(int a,int b,int c){V di=nrm(N[b]-N[a]),dn=nrm(N[c]-N[b]);D co=dot(di,dn);
  if(co<-0.7){for(int k=0;k<=8;k++){D th=M_PI*k/8;app(N[b]+L(di)*(OFF*cos(th))+di*(230*sin(th)));}app(N[b]+L(dn)*OFF+dn*60);return;}
  V av=nrm(di+dn);D half=sqrt(max(0.,(1+co)/2));V C=N[b]+L(av)*(OFF/max(half,.62));
  D tr=min(400.,min(len(N[b]-N[a]),len(N[c]-N[b]))*.4);if(co>.985||tr<60){V l=P.empty()?C:P.back();if(dot(C-l,di)>0||dot(C-l,dn)>0)app(C);return;}
  V A=C-di*tr,B=C+dn*tr;for(int k=0;k<=5;k++){D u=k/5.;V q=A*((1-u)*(1-u))+C*(2*u*(1-u))+B*(u*u);V l=P.back();if(k<5&&dot(q-l,di)<=0&&dot(q-l,dn)<=0)continue;app(q);}}
 D tot(){D l=0;for(size_t k=1;k<P.size();k++)l+=len(P[k]-P[k-1]);return l;}
 V at(D s){if(s<=0)return P[0];for(size_t k=1;k<P.size();k++){D l=len(P[k]-P[k-1]);if(s<=l)return P[k-1]+(P[k]-P[k-1])*(l>0?s/l:0);s-=l;}return P.back();}
 void ext(){int g=0;while(tot()-S<4500&&g++<40){int e=pick(prev,cur_);if(e<0)break;int nx=Es[e].v;des=max(18.,min(45.,Es[e].sp));emit(prev,cur_,nx);recent.push_back(cur_);if(recent.size()>24)recent.pop_front();prev=cur_;cur_=nx;}
  while(P.size()>3){D l=len(P[1]-P[0]);if(S-l>wb){P.erase(P.begin());S-=l;}else break;}}
 D bl=0,ig=0,side=0,pass=0;bool parked=false;int id=0;bool stop=false;D still=0;
 void step(D dt){
  auto tan=[&](D s){return yaw(at(s+60)-at(s-60));};D y0=tan(S+wb/2);D b=0;for(D a:{300.,600.,1000.})b=max(b,fabs(wrap(tan(S+wb/2+a)-y0)));
  D tk=min(des,34.);if(b>20)tk=min(tk,22.);if(b>45)tk=min(tk,14.);if(b>100)tk=min(tk,8.);if(pass>0)tk=min(tk,15.);if(ig>0)tk=min(tk,9.);if(stop)tk=0;D ar=(tk>sp?18:55)*dt;sp+=max(-ar,min(ar,tk-sp));
  D m=sp/3.6*100*dt;S+=m;V R=at(S-wb/2),F=at(S+wb/2);p=(R+F)*.5;{V r=L(nrm(F-R))*-1;D ts=pass>0?270:0;D ms=150*dt*(sp>1?1:0);side+=max(-ms,min(ms,ts-side));p=p+r*side;}D ty=len(F-R)>5?yaw(F-R):y;D ny=turn(y,ty,150*dt);t.maxStep=max(t.maxStep,fabs(wrap(ny-y)));y=ny;dist+=m;t.add(p,y,dt);}};

V fw(const New&c){return dir(c.y);}
int main(int ac,char**av){ifstream f("g.txt");int n,m;f>>n>>m;N.resize(n);for(auto&v:N)f>>v.x>>v.y;Out.resize(n);for(int i=0;i<m;i++){E e;f>>e.u>>e.v>>e.sp>>e.w;if(e.u<0||e.v<0)continue;Out[e.u].push_back(Es.size());Es.push_back(e);}
 V hubs[4]={{-33561,14397},{-31000,18500},{-40000,14000},{-20000,8000}};D dt=.05;
 for(int mode=0;mode<3;mode++){D mv=0,tt=0,dist=0;int longj=0,ov=0;D worst=0;
 for(int h=0;h<4;h++){V hub=hubs[h];rng.seed(h+1);vector<int>cand;for(size_t i=0;i<Es.size();i++){V a=N[Es[i].u];if(fabs(a.x-hub.x)<10500&&fabs(a.y-hub.y)<10500&&Es[i].w>=500)cand.push_back(i);}
  if(cand.empty())continue;vector<New>C;int nid=0;
  auto spawn=[&](bool pk){for(int t=0;t<60;t++){int e=cand[rng()%cand.size()];int a=Es[e].u,b=Es[e].v;V d=nrm(N[b]-N[a]);V s=N[a]+(N[b]-N[a])*rnd(0,.75)+L(d)*160;bool ok=true;for(auto&o:C)if(len(o.p-s)<900)ok=false;if(!ok)continue;New w;w.p=s;w.y=yaw(d);w.prev=a;w.cur_=b;w.P={s-d*250,s};w.S=250;w.id=nid++;w.parked=pk;C.push_back(w);return;}};
  spawn(true);spawn(true);spawn(true);
  for(D t=0;t<600;t+=dt){if(fmod(t,.8)<dt&&C.size()<38)for(int k=0;k<2;k++)spawn(false);
   for(size_t i=0;i<C.size();i++){New&c=C[i];if(c.parked)continue;c.ext();c.stop=false;c.ig=max(0.,c.ig-dt);bool hold=false;V r=L(fw(c))*-1;V A[5];D ah[5]={220,420,640,860,1080};for(int k=0;k<5;k++)A[k]=c.at(c.S+125+ah[k]);
     bool staticAhead=false;D gapmin=1e9;
     for(size_t j=0;j<C.size();j++){if(i==j)continue;New&o=C[j];if(len(o.p-c.p)>2200)continue;
      if(mode==2){ // new rules
        bool lane=false;int kk=9;for(int k=0;k<5;k++)if(len(A[k]-o.p)<205){lane=true;kk=min(kk,k);}
        if(o.parked){if(lane)staticAhead=true;continue;}
        // shifted path while passing
        bool tz=false;for(int k=0;k<5;k++)if(len(A[k]+r*c.side-o.p)<190){tz=true;kk=min(kk,k);}
        if(!tz)continue;D al=dot(fw(c),fw(o));
        if(al>.5){if(kk<=2)c.stop=true;} // follow: ~7.5 m gap
        else if(o.id<c.id&&c.ig<=0&&kk<=3)c.stop=true; // crossing / oncoming: lower id goes first
      } else {bool t=false;for(int k=0;k<5;k++)if(len(A[k]-o.p)<(mode?205:220))t=true;if(t&&c.ig<=0)c.stop=true;}}
     if(mode==2){if(staticAhead)c.pass=1.2;else c.pass=max(0.,c.pass-dt);c.bl=c.stop?c.bl+dt:0;if(c.bl>4){c.ig=2;c.bl=0;c.id=-(++nid);}}
     if(mode==1){c.bl=c.stop?c.bl+dt:0;if(c.bl>8){c.ig=2.5;c.bl=0;}}
     c.step(dt);tt+=dt;if(c.sp>1)mv+=dt;c.still=c.sp<1?c.still+dt:0;worst=max(worst,c.still);if(fabs(c.still-20)<dt/2)longj++;}
   for(size_t i=0;i<C.size();i++)for(size_t j=i+1;j<C.size();j++)if(fmod(t,1.)<dt&&len(C[i].p-C[j].p)<120)ov++;
   for(size_t i=0;i<C.size();)if(!C[i].parked&&len(C[i].p-hub)>26000){dist+=C[i].dist;C.erase(C.begin()+i);}else i++;}
  for(auto&c:C)dist+=c.dist;}
 printf("mode %s: moving %.0f%% of time | waits over 20s: %d | longest wait %.0fs | overlaps(car-seconds) %d\n",mode==0?"v1.2.0 rule ":mode==1?"first draft":"new rules   ",100*mv/tt,longj,worst,ov);}}
