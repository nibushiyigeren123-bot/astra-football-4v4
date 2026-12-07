#include <bits/stdc++.h>
using namespace std;
int main(){
ios::sync_with_stdio(false);cin.tie(nullptr);
string s,st;int v,W,H,G,S,SEAT;
if(!(cin>>s>>v>>W>>H>>G>>S>>SEAT>>st))return 0;
int X[8],Y[8],VX[8],VY[8],C[8];
while(cin>>s){
if(s!="STEP")break;
int t,a,b;double bx,by,bvx,bvy;
cin>>t>>a>>b>>bx>>by>>bvx>>bvy;
for(int i=0;i<8;i++)cin>>X[i]>>Y[i]>>VX[i]>>VY[i]>>C[i];
int m1,m2,m3;cin>>m1>>m2>>m3;
int px=X[SEAT],py=Y[SEAT],pvx=VX[SEAT],pvy=VY[SEAT];
double cy=H/2.0;
double tx=800,ty=cy;
if(bvx<0&&bx>800){double u=(800-bx)/bvx;ty=by+bvy*u;}
else if(bx>800){double u=(bx-800)/bx;ty=by+u*(cy-by);}
else ty=by;
double lo=cy-G/2.0+300,hi=cy+G/2.0-300;
if(ty<lo)ty=lo;if(ty>hi)ty=hi;
double speed=hypot(bvx,bvy);
bool slowChase=false;
if(speed<80&&bx>px+100&&bx<2600&&fabs(by-cy)<G*0.75){
double myd=hypot(bx-px,by-py),oppd=1e18;
for(int i=0;i<8;i++)if(i!=SEAT)oppd=min(oppd,hypot(bx-X[i],by-Y[i]));
if(oppd>myd+250||oppd>1200){
slowChase=true;
tx=max(px+1.0,bx);ty=by;
if(ty<lo)ty=lo;if(ty>hi)ty=hi;
}
}
if(!slowChase&&bvx<-1.0&&bx>0){
bool found=false;
for(int k=1;k<=60;k++){
double x=bx+bvx*k,y=by+bvy*k;
if(x<=100)break;
double d=hypot(x-px,y-py);
if(d<=200+150.0*k){tx=x;ty=y;found=true;break;}
}
if(!found){tx=800;}
if(ty<lo)ty=lo;if(ty>hi)ty=hi;
}
double ax=(tx-px)*.08-pvx*.4,ay=(ty-py)*.08-pvy*.4;
double L=hypot(ax,ay);if(L>39){ax*=39/L;ay*=39/L;}
int ax_i=(int)llround(ax),ay_i=(int)llround(ay);
if(slowChase&&ax_i<=0)ax_i=1;
int kx=0,ky=0;
double dx=bx-px,dy=by-py;
if(dx*dx+dy*dy<=250000&&C[SEAT]==0){kx=640;ky=(by<cy?-480:480);}
cout<<ax_i<<" "<<ay_i<<" "<<kx<<" "<<ky<<" 203"<<endl;
}
return 0;
}