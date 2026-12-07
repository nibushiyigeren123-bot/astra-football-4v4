#include <bits/stdc++.h>
using namespace std;

struct P { double x=0,y=0,vx=0,vy=0; };
struct Act { int ax=0,ay=0,kx=0,ky=0,msg=0; };

static double clampd(double v,double lo,double hi){ return max(lo,min(hi,v)); }
static void limit(double &x,double &y,double m){
    double d=hypot(x,y);
    if(d>m && d>1e-9){ double s=m/d; x*=s; y*=s; }
}
static double dst(const P&a,const P&b){ return hypot(a.x-b.x,a.y-b.y); }

static P predict(P b,int n){
    for(int i=0;i<n;i++){
        b.x+=b.vx; b.y+=b.vy;
        if(b.x<150){ b.x=150; b.vx=abs(b.vx); }
        if(b.x>16850){ b.x=16850; b.vx=-abs(b.vx); }
        if(b.y<150){ b.y=150; b.vy=abs(b.vy); }
        if(b.y>11150){ b.y=11150; b.vy=-abs(b.vy); }
        b.vx=trunc(b.vx*0.97); b.vy=trunc(b.vy*0.97);
    }
    return b;
}

static bool openLane(const P&a,const P&b,const P*fo){
    double dx=b.x-a.x,dy=b.y-a.y,dd=dx*dx+dy*dy;
    if(dd<1) return true;
    for(int i=0;i<4;i++){
        double u=clampd(((fo[i].x-a.x)*dx+(fo[i].y-a.y)*dy)/dd,0.0,1.0);
        double px=a.x+u*dx-fo[i].x,py=a.y+u*dy-fo[i].y;
        if(px*px+py*py<620.0*620.0) return false;
    }
    return true;
}

static void aimAt(P b,P target,double speed,int &kx,int &ky){
    double dx=target.x-b.x,dy=target.y-b.y,d=hypot(dx,dy);
    if(d<1){ kx=(int)speed; ky=0; return; }
    kx=(int)llround(dx/d*speed); ky=(int)llround(dy/d*speed);
}

int main(){
    ios::sync_with_stdio(false); cin.tie(nullptr);
    string tag; int W,H,GOAL,STEPS,SEAT; string style;
    if(!(cin>>tag>>W>>H>>GOAL>>STEPS>>SEAT>>style)) return 0;
    const double CX=W*0.5,CY=H*0.5;
    int t,os,rs;
    while(cin>>t>>os>>rs){
        P b; cin>>b.x>>b.y>>b.vx>>b.vy;
        P own[4]; for(int i=0;i<4;i++) cin>>own[i].x>>own[i].y>>own[i].vx>>own[i].vy;
        int cd[4]; for(int i=0;i<4;i++) cin>>cd[i];
        P fo[4]; for(int i=0;i<4;i++) cin>>fo[i].x>>fo[i].y>>fo[i].vx>>fo[i].vy;
        int fcd[4]; for(int i=0;i<4;i++) cin>>fcd[i];
        int msg[3]; for(int i=0;i<3;i++) cin>>msg[i];
        P me=own[SEAT];
        double d=dst(me,b);

        bool chaser=true;
        double best=d-20.0;
        for(int i=0;i<4;i++) if(i!=SEAT){
            double di=dst(own[i],b)-25.0;
            if(di<best){ best=di; chaser=false; }
        }
        if(SEAT==3 && b.x>6000 && me.x>CX && d<2400) chaser=true;
        if(SEAT==0 && b.x<4200 && me.x<5000 && d<1700) chaser=true;

        double tx,ty; int outmsg=0;
        if(chaser){
            int lead=(int)clampd(d/260.0,0.0,28.0);
            P pb=predict(b,lead);
            tx=pb.x+b.vx*0.08; ty=pb.y+b.vy*0.08;
            outmsg=1;
        }else{
            double shift=clampd((b.x-CX)/CX,-1.0,1.0);
            double baseX;
            if(SEAT==0) baseX=2450+shift*1200;
            else if(SEAT==1) baseX=5200+shift*1600;
            else if(SEAT==2) baseX=7700+shift*2300;
            else baseX=10800+shift*2900;
            if(style=="press") baseX+=500;
            if(style=="counter") baseX-=450;
            baseX=clampd(baseX,1100.0,15100.0);
            double lane[4]={CY-1300,CY+1350,CY+2200,CY-2200};
            ty=lane[SEAT]+(b.y-CY)*0.34;
            if(SEAT==0 && b.x<6500){
                ty=clampd(CY+(b.y-CY)*0.55,4100.0,7200.0);
                tx=min(baseX,b.x-500.0);
            }else if(b.x<baseX-1000) tx=baseX-700;
            else tx=baseX+1400;
            if(b.x<3500) tx=min(tx,b.x-1400);
            tx=clampd(tx,500.0,16200.0); ty=clampd(ty,450.0,10850.0);
            outmsg=2;
        }

        if(!chaser){
            for(int i=0;i<4;i++){
                double dx=tx-me.x,dy=ty-me.y,dd=dx*dx+dy*dy;
                if(dd<1) continue;
                double u=clampd(((fo[i].x-me.x)*dx+(fo[i].y-me.y)*dy)/dd,0.0,1.0);
                double px=me.x+u*dx-fo[i].x,py=me.y+u*dy-fo[i].y;
                if(px*px+py*py<520.0*520.0) ty+=ty<fo[i].y?-650:650;
            }
        }

        Act a;
        double ax=tx-me.x,ay=ty-me.y;
        if(hypot(ax,ay)<300){ ax-=me.vx*0.8; ay-=me.vy*0.8; }
        limit(ax,ay,40.0);
        a.ax=(int)llround(ax); a.ay=(int)llround(ay);
        a.msg=outmsg;

        if(cd[SEAT]==0 && d<=495.0){
            int code=0;
            if(me.x<7000 || b.x<6500){
                double yy=clampd(b.y+(own[3].y-b.y)*0.18,1400.0,9900.0);
                P target={16500.0,yy,0,0}; aimAt(b,target,800,a.kx,a.ky); code=1;
            }else{
                bool shoot=false;
                if(me.x>10800 || (me.x>8000 && fabs(me.y-CY)<2400)) shoot=true;
                if(me.x>7000 && own[3].x<me.x-1800 && fabs(me.y-CY)<1200) shoot=false;
                if(shoot){
                    double post=me.y<CY?7150.0:4150.0;
                    post+=((t/37+SEAT*11)%7-3)*55.0;
                    P target={16900.0,clampd(post,4300.0,7000.0),0,0};
                    aimAt(b,target,800,a.kx,a.ky); code=4;
                }else{
                    int bestMate=-1; double bs=-1e100;
                    for(int i=0;i<4;i++) if(i!=SEAT){
                        double score=(own[i].x-me.x)*1.5-fabs(own[i].y-me.y)*0.5-dst(own[i],b)*0.12;
                        if(!openLane(me,own[i],fo)) score-=7000;
                        for(int j=0;j<4;j++) if(j!=i && dst(own[j],own[i])<650) score-=1800;
                        if(score>bs){ bs=score; bestMate=i; }
                    }
                    if(bestMate>=0 && bs>500){
                        P target={own[bestMate].x+own[bestMate].vx*6,own[bestMate].y+own[bestMate].vy*6,0,0};
                        aimAt(b,target,800,a.kx,a.ky); code=10+bestMate;
                    }else{
                        P target={16500.0,CY+(me.y<CY?500.0:-500.0),0,0};
                        aimAt(b,target,800,a.kx,a.ky); code=5;
                    }
                }
            }
            if(a.kx==0 && a.ky==0) a.kx=800;
        }
        cout<<a.ax<<' '<<a.ay<<' '<<a.kx<<' '<<a.ky<<' '<<a.msg<<'\n';
        cout.flush();
    }
    return 0;
}
