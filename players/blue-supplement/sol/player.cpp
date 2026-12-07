// ARENA_READ 4d9800a31193a06e
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
using namespace std;

struct V {
    double x=0,y=0;
    V operator+(V b) const {return {x+b.x,y+b.y};}
    V operator-(V b) const {return {x-b.x,y-b.y};}
    V operator*(double s) const {return {x*s,y*s};}
};
double sq(V a){return a.x*a.x+a.y*a.y;}
double norm(V a){return sqrt(sq(a));}
double dot(V a,V b){return a.x*b.x+a.y*b.y;}
V unit(V a){double r=norm(a);return r>1e-8?a*(1/r):V{};}
V cap(V a,double r){double s=sq(a);return s>r*r?a*(r/sqrt(s)):a;}

struct P {V x,v;int cd=0;};
struct B {V x,v;int goal=0;};

struct Bot {
    static constexpr int N=42;
    double W=17000,H=11300,G=2000,C=5650;
    int steps=1200,seat=0,t=0,own=0,opp=0;
    string style;
    array<P,8> p{};
    array<double,N+1> drift{},reach{};
    array<B,N+1> path{};
    array<array<V,8>,N+1> coast{};
    array<int,8> eta{};
    array<V,8> intercept{};
    V b,bv;

    Bot(){
        double decay=1;
        for(int n=1;n<=N;++n){
            drift[n]=drift[n-1]+decay;
            decay*=.9;
            reach[n]=reach[n-1]+39.3*drift[n];
        }
    }

    V legal(V z,double r=302) const {
        z.x=clamp(z.x,r,W-r);
        z.y=clamp(z.y,r,H-r);
        for(int sx:{-1,1}) for(int sy:{-1,1}){
            double d=.5*(1000+r*1.414213562373095
                -(sx==1?z.x:W-z.x)-(sy==1?z.y:H-z.y));
            if(d>0) z=z+V{sx*d,sy*d};
        }
        return z;
    }

    bool mouth(double y) const {return abs(y-C)<=G*.5-150;}

    B advance(B s) const {
        if(s.goal) return s;
        V old=s.x;
        s.x=s.x+s.v;
        if(s.x.x<=0 || s.x.x>=W){
            double line=s.x.x<=0?0:W;
            double f=abs(s.v.x)>1e-8?clamp((line-old.x)/s.v.x,0.,1.):1.;
            if(mouth(old.y+f*s.v.y) && mouth(s.x.y)){
                s.goal=line==0?-1:1;
                return s;
            }
        }
        auto wall=[&](V n,double d){
            if(d<=0) return;
            s.x=s.x+n*d;
            double u=dot(s.v,n);
            if(u<0) s.v=s.v-n*(1.73*u);
        };
        constexpr double q=.7071067811865475;
        const double k=1000+150/q;
        wall({q,q},q*(k-s.x.x-s.x.y));
        wall({q,-q},q*(k-s.x.x-H+s.x.y));
        wall({-q,q},q*(k-W+s.x.x-s.x.y));
        wall({-q,-q},q*(k-W+s.x.x-H+s.x.y));
        wall({0,1},150-s.x.y);
        wall({0,-1},s.x.y-H+150);
        if(!mouth(s.x.y)){
            wall({1,0},150-s.x.x);
            wall({-1,0},s.x.x-W+150);
        }
        s.v={trunc(.97*s.v.x),trunc(.97*s.v.y)};
        return s;
    }

    void predict(){
        path[0]={b,bv};
        for(int n=0;n<=N;++n){
            if(n) path[n]=advance(path[n-1]);
            for(int i=0;i<8;++i)
                coast[n][i]=legal(p[i].x+p[i].v*drift[n],300);
        }
        for(int i=0;i<8;++i){
            eta[i]=N+8;
            intercept[i]=legal(b);
            if(p[i].cd==0 && sq(p[i].x-b)<=250000){
                eta[i]=0;
                intercept[i]=p[i].x;
                continue;
            }
            double best=1e30;
            for(int n=1;n<=40 && !path[n].goal;++n){
                V z=path[n].x;
                V at=legal(z+cap(coast[n][i]-z,335));
                if(sq(at-z)>478.*478.) at=legal(z);
                double miss=norm(at-coast[n][i])-reach[n];
                double cost=max(0.,miss)+.50*max(0.,norm(at-z)-440)+21*n;
                if(cost<best){best=cost;intercept[i]=at;}
                if(n<p[i].cd || miss>20 || sq(at-z)>490.*490.) continue;
                eta[i]=n;
                intercept[i]=at;
                break;
            }
        }
    }

    V drive(V target,bool urgent) const {
        const P& m=p[seat];
        V d=legal(target)-m.x;
        double r=norm(d);
        double speed=min({390.,r/(urgent?1.75:2.65),sqrt((urgent?83.:66.)*r)});
        return cap(unit(d)*speed-m.v,39.25);
    }

    V strike(bool opening) const {
        struct Option {V k;double bonus;bool shot;int receiver;};
        vector<Option> list;
        list.reserve(160);
        bool danger=b.x<4100;
        bool keep=style=="possession";
        auto add=[&](V z,double s,double bonus=0.,bool shot=false,int receiver=-1){
            if(sq(z-b)>25) list.push_back({unit(z-b)*s,bonus,shot,receiver});
        };
        for(int j=-13;j<=13;++j)
            add({W+20,C+j*(G*.5-200)/13.},798,0.,true);
        for(int j=-15;j<=15;++j){
            double a=.115*j;
            V d={cos(a),sin(a)};
            list.push_back({d*798,0,false,-1});
            if(j%2==0) list.push_back({d*555,danger?-.8:0.,false,-1});
        }
        for(int i=0;i<4;++i) if(i!=seat){
            for(int n:{5,9,14,20}){
                V z=legal(coast[n][i]+V{380+20.*n,0});
                double d=norm(z-b);
                if(d<850 || z.x<b.x-(danger?0:1100)) continue;
                double travel=(1-pow(.97,n))/.03;
                add(z,clamp(d/travel+25.,310.,798.),keep?.8:.33,false,i);
                add(z,798,.12,false,i);
            }
        }

        V ans{798,0},shotAns{},passAns{};
        double best=-1e30,bestShot=-1e30,bestPass=-1e30;
        for(const auto& op:list){
            V k{round(op.k.x),round(op.k.y)};
            if(opening && k.x<300) continue;
            if(op.shot){
                array<B,N+1> flight{};
                flight[0]={b,k};
                int goalStep=0;
                for(int n=1;n<=N;++n){
                    flight[n]=advance(flight[n-1]);
                    if(flight[n].goal){
                        if(flight[n].goal==1) goalStep=n;
                        break;
                    }
                }
                if(goalStep){
                    bool blocked=false;
                    double risk=0.,peak=0.;
                    for(int n=1;n<goalStep && !blocked;++n){
                        double tickRisk=0.;
                        for(int i=0;i<8;++i){
                            if(i==seat && n>2) continue;
                            double d=norm(flight[n].x-coast[n][i]);
                            bool rival=i>=4;
                            bool ready=rival && p[i].cd<=n;
                            double cover=ready?490.:435.;
                            if(n<=3 && (d<405. ||
                                (rival && d<cover+.8*reach[n]-45.))){
                                blocked=true;
                                break;
                            }
                            double body=clamp((570.-d)/230.,0.,1.);
                            double reachRisk=rival?clamp((cover+reach[n]+90.-d)/700.,0.,1.):0.;
                            double urgency=ready?1.:.72;
                            tickRisk=max(tickRisk,1.25*body+urgency*reachRisk);
                        }
                        risk+=tickRisk/(1.+.075*n);
                        peak=max(peak,tickRisk/(1.+.045*n));
                    }
                    if(!blocked){
                        double edge=abs(flight[goalStep].x.y-C);
                        double val=56.-.64*goalStep-1.9*risk-5.*peak-.0006*edge;
                        if(opening) val+=.001*k.x;
                        if(val>bestShot){bestShot=val;shotAns=k;}
                    }
                    continue;
                }
            }
            double val=-1e4,risk=0,body=0;
            B s{b,k};
            for(int n=1;n<=N;++n){
                s=advance(s);
                if(s.goal){
                    val=s.goal<0?-200:56-.64*n-4*risk-8*body
                        -.0015*abs(s.x.y-C);
                    break;
                }
                double rival=1e5,physical=1e5,ally=1e5,inert=1e5,receiver=1e5;
                for(int i=0;i<8;++i){
                    double d=norm(s.x-coast[n][i]);
                    if(i!=seat || n<=2) inert=min(inert,d-450.);
                    if(i>=4){
                        physical=min(physical,d-reach[n]-435);
                        if(p[i].cd<=n) rival=min(rival,d-reach[n]-490);
                    }else if(n>=(i==seat?6:p[i].cd)){
                        double bias=i==seat&&danger?320:0;
                        ally=min(ally,d-reach[n]-460+bias);
                        if(i==op.receiver) receiver=d-reach[n]-460;
                    }
                }
                risk+=clamp((115-min(rival,physical))/710.,0.,1.4);
                body+=clamp((20-inert)/390.,0.,1.1);
                double progress=(s.x.x-b.x)*.001;
                double control=clamp((rival-ally)/660.,-3.,3.);
                val=(danger?1.35:.88)*progress+(keep?1.37:1.09)*control
                    +clamp((s.x.x-3000)/1450.,-2.5,2.5)
                    +.65*(1-abs(s.x.y-C)/(H*.5))-1.12*risk-2.7*body
                    +op.bonus;

                if(inert<-45 || physical<-150 || rival<-100){
                    val-=n<=2?12.:4.8;
                    break;
                }
                if(rival<=0){val-=3.6;break;}
                if(n>=3 && receiver<=0 && min(rival,physical)>150 &&
                   k.x>0 && abs(k.y)>.16*k.x){
                    double passVal=val+clamp(min(rival,physical)/500.,0.,2.)-.08*n;
                    if(opening) passVal+=.001*k.x;
                    if(passVal>bestPass){bestPass=passVal;passAns=k;}
                }
                if(n>=3 && ally<=0 && rival>150){
                    double gy=s.x.y+(W-s.x.x)*s.v.y/max(1.,s.v.x);
                    if(s.v.x<270 || !mouth(gy) || W-s.x.x>(s.v.x-20)*28){
                        val+=keep?3.1:2.7;
                        break;
                    }
                }
                if(n>=27 && (s.v.x<190 || s.x.x<W-5400)) break;
            }
            if(danger && k.x<0) val-=8;
            if(danger && k.x<280 && abs(k.y)<530) val-=3;
            if(opening) val+=.001*k.x;
            if(val>best){best=val;ans=k;}
        }
        if(bestShot>-1e29) return shotAns;
        if(bestPass>-1e29 && best<35.) return passAns;
        return ans;
    }

    bool before(int i,int j) const {
        if(eta[i]!=eta[j]) return eta[i]<eta[j];
        double a=sq(p[i].x-b),d=sq(p[j].x-b);
        return a<d || (a==d && i<j);
    }

    V runDeep(int mate,int foe) const {
        V anchor=eta[mate]<=N?path[eta[mate]].x:b;
        if(eta[mate]>17) anchor=path[9].goal?b:path[9].x;
        bool control=eta[mate]<=eta[foe]+1;
        double lead=control?2750:1650;
        if(style=="press") lead+=350;
        if(style=="possession" && control) lead-=350;
        if(style=="counter" && !control) lead-=250;
        if(t>=steps-240 && own<opp) lead+=500;
        double tx=clamp(anchor.x+lead,max(850.,anchor.x-1500),W-740.);
        if(anchor.x>W-3000) tx=max(W-3250.,anchor.x-550);
        double ty=0,best=-1e30;
        for(double lane:{.23,.34,.43,.50,.57,.66,.77}){
            V z=legal({tx,lane*H+.08*(anchor.y-C)});
            double mark=4500,spacing=4000,screen=3300;
            V d=z-anchor;
            for(int i=4;i<8;++i){
                V q=coast[7][i];
                mark=min(mark,norm(q-z));
                double u=clamp(dot(q-anchor,d)/max(1.,sq(d)),0.,1.);
                if(u>.14) screen=min(screen,norm(q-(anchor+d*u)));
            }
            for(int i=0;i<4;++i) if(i!=seat)
                spacing=min(spacing,norm(coast[7][i]-z));
            double score=.77*min(2650.,mark)+.54*min(2100.,spacing)
                +.56*min(1550.,screen)-.30*abs(z.y-C)
                -.34*abs(z.y-p[seat].x.y)-.090*norm(z-anchor);
            if(abs(z.y-anchor.y)<800) score-=290;
            if(score>best){best=score;ty=z.y;}
        }
        return {tx,ty};
    }

    void act(){
        predict();
        const P& me=p[seat];
        int mate=seat==0?1:0,foe=4;
        for(int i=0;i<4;++i) if(i!=seat && before(i,mate)) mate=i;
        for(int i=5;i<8;++i) if(before(i,foe)) foe=i;
        bool opening=abs(b.x-W*.5)<80. && sq(bv)<1. && eta[seat]==0;
        bool kick=eta[seat]==0 && before(seat,mate);
        bool chase=before(seat,mate);
        V target,k;
        if(kick){
            k=strike(opening);
            V follow=unit(k);
            target=b+follow*1020;
            if(k.x<160 && b.x>=4100) target.x=max(b.x+180,target.x);
        }else if(chase){
            target=intercept[seat];
            if(sq(bv)<125.*125. && sq(b-me.x)<1400.*1400.){
                // Close to a stationary ball, enter kicking range directly.
                V z=b+bv*min(3.,drift[3]);
                V offset=cap(me.x-z,me.cd==0?250.:360.);
                target=z+offset;
            }
        }else{
            target=runDeep(mate,foe);
        }
        V a=drive(target,kick || chase);
        cout<<lround(a.x)<<' '<<lround(a.y)<<' '
            <<lround(k.x)<<' '<<lround(k.y)<<" 200\n"<<flush;
    }
};

int main(){
    ios::sync_with_stdio(false);
    cin.tie(nullptr);
    Bot q;
    string line,tag;
    int version;
    if(!getline(cin,line)) return 0;
    istringstream header(line);
    if(!(header>>tag>>version>>q.W>>q.H>>q.G>>q.steps>>q.seat>>q.style)
       || tag!="ARENA4" || version!=1 || q.seat<0 || q.seat>3) return 0;
    q.C=q.H*.5;
    while(getline(cin,line)){
        istringstream in(line);
        if(!(in>>tag>>q.t>>q.own>>q.opp>>q.b.x>>q.b.y>>q.bv.x>>q.bv.y)
           || tag!="STEP") return 0;
        for(P& p:q.p)
            if(!(in>>p.x.x>>p.x.y>>p.v.x>>p.v.y>>p.cd)) return 0;
        for(int i=0,m;i<3;++i) if(!(in>>m)) return 0;
        q.act();
    }
    return 0;
}
