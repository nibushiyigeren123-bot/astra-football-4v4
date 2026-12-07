#include <iostream>
#include <cmath>
#include <string>
using namespace std;
int main(){
 ios::sync_with_stdio(false);cin.tie(nullptr);
 string s;int one,W,H,G,S,seat;string style;
 if(!(cin>>s))return 0;
 cin>>one>>W>>H>>G>>S>>seat>>style;
 while(cin>>s){
  if(s!="STEP")continue;
  int t,os,ds,bx,by,bvx,bvy;cin>>t>>os>>ds>>bx>>by>>bvx>>bvy;
  int x=0,y=0,cd=0;
  for(int i=0;i<8;i++){int px,py,vx,vy,c;cin>>px>>py>>vx>>vy>>c;if(i==seat){x=px;y=py;cd=c;}}
  for(int i=0;i<3;i++){int m;cin>>m;}
  double dx=bx-x,dy=by-y,d=sqrt(dx*dx+dy*dy),ax=0,ay=0;
  if(d>1){ax=dx/d*40;ay=dy/d*40;}
  int kx=0,ky=0;
  if(d<=500&&cd==0){
   double gx=W,gy=H/2.0,vx=gx-bx,vy=gy-by,v=sqrt(vx*vx+vy*vy);
   if(v>1){kx=(int)(vx/v*800);ky=(int)(vy/v*800);}
  }
  cout<<(int)ax<<' '<<(int)ay<<' '<<kx<<' '<<ky<<" 0\n"<<flush;
 }
 return 0;
}
