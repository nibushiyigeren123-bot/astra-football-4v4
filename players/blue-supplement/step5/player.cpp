#include <bits/stdc++.h>
using namespace std;
struct P{double x=0,y=0,vx=0,vy=0;};
static double lim(double v,double a,double b){return max(a,min(b,v));}
static double dist(P a,P b){return hypot(a.x-b.x,a.y-b.y);}
static void norm(double &x,double &y,double m){double d=hypot(x,y);if(d>m){x*=m/d;y*=m/d;}}
static P predict(P b,int n){
  for(int i=0;i<n;i++){
    b.x+=b.vx;b.y+=b.vy;
    if(b.x<150){b.x=150;b.vx=fabs(b.vx);}
    if(b.x>16850){b.x=16850;b.vx=-fabs(b.vx);}
    if(b.y<150){b.y=150;b.vy=fabs(b.vy);}
    if(b.y>11150){b.y=11150;b.vy=-fabs(b.vy);}
    b.vx=trunc(b.vx*.97);b.vy=trunc(b.vy*.97);
  }
  return b;
}
int main(){
  ios::sync_with_stdio(false);cin.tie(nullptr);
  string line;
  if(!getline(cin,line))return 0;
  istringstream head(line);
  string tag,style;int version,W,H,G,N,S;
  if(!(head>>tag>>version>>W>>H>>G>>N>>S>>style))return 0;
  double CX=W*.5,CY=H*.5;
  while(getline(cin,line)){
    istringstream in(line);string mark;
    if(!(in>>mark)){cout<<"0 0 0 0 "<<200+S<<'\n'<<flush;continue;}
    long long v[50];bool ok=true;
    for(int i=0;i<50;i++)if(!(in>>v[i])){ok=false;break;}
    if(!ok||mark!="STEP"){cout<<"0 0 0 0 "<<200+S<<'\n'<<flush;continue;}
    P b{(double)v[3],(double)v[4],(double)v[5],(double)v[6]};
    P own[4],fo[4];int cd[4];
    for(int i=0;i<4;i++){
      int k=7+5*i;
      own[i]={(double)v[k],(double)v[k+1],(double)v[k+2],(double)v[k+3]};
      cd[i]=(int)v[k+4];
    }
    for(int i=0;i<4;i++){
      int k=27+5*i;
      fo[i]={(double)v[k],(double)v[k+1],(double)v[k+2],(double)v[k+3]};
    }
    P me=own[S];
    int chaser=0;double best=1e100;
    for(int i=0;i<4;i++){
      int n=(int)lim(dist(own[i],b)/350.0,0.0,30.0);
      P p=predict(b,n);
      double q=dist(own[i],p)+hypot(own[i].vx,own[i].vy)*3.0;
      if(q<best){best=q;chaser=i;}
    }
    int holder=-1;double hd=620.0;
    for(int i=0;i<4;i++)if(i!=S&&cd[i]==0){
      double q=dist(own[i],b);
      if(q<hd){hd=q;holder=i;}
    }
    double tx,ty;
    if(chaser==S){
      int n=(int)lim(dist(me,b)/350.0,0.0,30.0);
      P p=predict(b,n);
      tx=p.x-me.vx*2.0;ty=p.y-me.vy*2.0;
    }else if(holder>=0){
      double side=(b.y<CY)?1.0:-1.0;
      tx=own[holder].x+2300.0;
      ty=b.y+side*3000.0;
    }else if(chaser==2&&S!=2){
      tx=b.x-1700.0;
      ty=CY+((b.y<CY)?900.0:-900.0);
    }else{
      double sh=(b.x-CX)/CX;
      double lane[4]={CY-1300,CY+1500,CY+2300,CY-2300};
      double base[4]={2400,5200,8000,11000};
      tx=base[S]+sh*2200.0;
      if(b.x<tx)tx=b.x-1200.0;
      ty=lane[S]+(b.y-CY)*.35;
    }
    tx=lim(tx,500.0,W-500.0);ty=lim(ty,500.0,H-500.0);
    double ax=tx-me.x,ay=ty-me.y;
    if(hypot(ax,ay)<350.0){ax-=me.vx*.8;ay-=me.vy*.8;}
    norm(ax,ay,40.0);
    int AX=(int)llround(ax),AY=(int)llround(ay),KX=0,KY=0;
    double dx=b.x-me.x,dy=b.y-me.y;
    if(cd[S]==0&&dx*dx+dy*dy<=250000.0){
      KX=800;KY=0;
      if(me.x>12000.0&&b.x<W-150.0){
        double a=atan2(CY-b.y,(W-150.0)-b.x);
        KX=(int)llround(cos(a)*800.0);
        KY=(int)llround(sin(a)*800.0);
      }
    }
    cout<<AX<<' '<<AY<<' '<<KX<<' '<<KY<<' '<<200+S<<'\n'<<flush;
  }
  return 0;
}
