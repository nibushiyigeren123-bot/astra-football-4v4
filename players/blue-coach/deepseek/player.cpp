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
double tx=800,ty,cy=H/2.0;
if(bvx<0&&bx>800){double u=(800-bx)/bvx;ty=by+bvy*u;}
else if(bx>800){double u=(bx-800)/bx;ty=by+u*(cy-by);}
else ty=by;
double lo=cy-G/2.0+300,hi=cy+G/2.0-300;
if(ty<lo)ty=lo;if(ty>hi)ty=hi;
double ax=(tx-px)*.08-pvx*.4,ay=(ty-py)*.08-pvy*.4;
double L=hypot(ax,ay);if(L>39){ax*=39/L;ay*=39/L;}
int kx=0,ky=0;
double dx=bx-px,dy=by-py;
if(dx*dx+dy*dy<=250000&&C[SEAT]==0){kx=640;ky=(by<cy?-480:480);}
cout<<(int)llround(ax)<<" "<<(int)llround(ay)<<" "<<kx<<" "<<ky<<" 203"<<endl;
}
return 0;
}
