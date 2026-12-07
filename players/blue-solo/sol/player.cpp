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
    double x=0, y=0;
    V operator+(V z) const { return {x+z.x,y+z.y}; }
    V operator-(V z) const { return {x-z.x,y-z.y}; }
    V operator*(double s) const { return {x*s,y*s}; }
};
double sq(V a) { return a.x*a.x+a.y*a.y; }
double len(V a) { return sqrt(sq(a)); }
double dot(V a,V b) { return a.x*b.x+a.y*b.y; }
double lim(double x,double a,double b) { return max(a,min(x,b)); }
V unit(V a) { double d=len(a); return d>1e-7?a*(1/d):V{}; }
V cap(V a,double s) { double d=sq(a); return d>s*s?a*(s/sqrt(d)):a; }

struct Player { V x,v; int cd=0; };
struct Ball { V x,v; int goal=0; };

struct Bot {
    static constexpr int N=56;
    double W=17000,H=11300,G=2000,C=5650;
    int seat=0,t=0,ours=0,theirs=0,steps=1200,last=-10;
    string style;
    array<Player,8> p{};
    array<int,4> message{};
    array<double,N+1> drift{},reach{};
    array<Ball,N+1> path{};
    array<array<V,8>,N+1> coast{};
    array<int,8> eta{};
    array<V,8> meet{};
    V b,bv;

    Bot() {
        double h=0;
        for(int n=1;n<=N;++n) {
            drift[n]=drift[n-1]+1-h;
            h=1-(1-h)*.9;
            reach[n]=reach[n-1]+4*drift[n];
        }
    }

    V legal(V x,double r=305) const {
        x.x=lim(x.x,r,W-r);
        x.y=lim(x.y,r,H-r);
        for(int sx:{-1,1}) for(int sy:{-1,1}) {
            double d=(1000+r*1.41421356237
                -(sx==1?x.x:W-x.x)-(sy==1?x.y:H-x.y))*.5;
            if(d>0) x=x+V{sx*d,sy*d};
        }
        return x;
    }

    bool mouth(double y) const { return abs(y-C)<G*.5-150; }

    Ball advance(Ball s) const {
        if(s.goal) return s;
        V old=s.x;
        s.x=s.x+s.v;
        if(s.x.x<=0 || s.x.x>=W) {
            double line=s.x.x<=0?0:W;
            double f=abs(s.v.x)>1e-7?lim((line-old.x)/s.v.x,0,1):1;
            if(mouth(old.y+f*s.v.y) && mouth(s.x.y)) {
                s.goal=line==0?-1:1;
                return s;
            }
        }
        auto wall=[&](V normal,double dep) {
            if(dep<=0) return;
            s.x=s.x+normal*dep;
            double speed=dot(s.v,normal);
            if(speed<0) s.v=s.v-normal*(1.73*speed);
        };
        constexpr double q=.7071067811865475;
        const double k=1000+150/q;
        wall({q,q},q*(k-s.x.x-s.x.y));
        wall({q,-q},q*(k-s.x.x-H+s.x.y));
        wall({-q,q},q*(k-W+s.x.x-s.x.y));
        wall({-q,-q},q*(k-W+s.x.x-H+s.x.y));
        wall({0,1},150-s.x.y);
        wall({0,-1},s.x.y-H+150);
        if(!mouth(s.x.y)) {
            wall({1,0},150-s.x.x);
            wall({-1,0},s.x.x-W+150);
        }
        s.v={trunc(s.v.x*.97),trunc(s.v.y*.97)};
        return s;
    }

    double gap(int i,V x,int n) const {
        return len(x-coast[n][i])-reach[n];
    }

    void predict() {
        for(int n=0;n<=N;++n) for(int i=0;i<8;++i)
            coast[n][i]=legal(p[i].x+p[i].v*drift[n],300);
        path[0]={b,bv};
        for(int n=1;n<=N;++n) path[n]=advance(path[n-1]);
        for(int i=0;i<8;++i) {
            eta[i]=N+8;
            meet[i]=legal(path[N].goal?b:path[N].x);
            for(int n=max(0,p[i].cd);n<=N;++n) {
                if(path[n].goal) break;
                V ball=path[n].x;
                if(gap(i,ball,n)>482) continue;
                V spot=legal(ball+cap(coast[n][i]-ball,400));
                if(sq(spot-ball)>490.*490.) spot=legal(ball);
                if(sq(spot-ball)>495.*495.) continue;
                eta[i]=n;
                meet[i]=spot;
                break;
            }
        }
    }

    V drive(V target,bool urgent) const {
        const auto& m=p[seat];
        V d=legal(target)-m.x;
        double r=len(d);
        // The speed cap drops before arrival so a settled defender can reverse.
        double speed=min({390.,r/(urgent?1.8:2.7),
                          sqrt((urgent?90.:71.)*r)});
        return cap(unit(d)*speed-m.v,40);
    }

    V strike() const {
        struct Option { V k; double bonus; };
        vector<Option> options;
        options.reserve(210);
        const bool danger=b.x<4100;
        const bool keep=style=="possession";
        auto add=[&](V at,double speed,double bonus=0.) {
            if(sq(at-b)>25) options.push_back({unit(at-b)*speed,bonus});
        };
        for(int j=-10;j<=10;++j)
            add({W+1,C+j*(G*.5-215)/10.},798,0);
        for(int j=-19;j<=19;++j) {
            double a=.105*j;
            V d={cos(a),sin(a)};
            options.push_back({d*798,0});
            if(j%2==0) options.push_back({d*605,-.22});
            if(!danger && abs(j)<=10 && j%2==0)
                options.push_back({d*(keep?335.:395.),-.35});
        }
        for(int i=0;i<4;++i) if(i!=seat) {
            for(double n:{3.,7.,12.,18.}) {
                V x=legal(p[i].x+p[i].v*n+V{360,0});
                double d=len(x-b);
                if(x.x<b.x-(danger?150:900) || d<700) continue;
                add(x,lim(d/(n+1)+65,325,798),keep?.48:.16);
                add(x,798,.09);
            }
        }
        // Wide escapes when the forward channel is occupied.
        if(danger) for(int side:{-1,1}) for(double dx:{.12,.36,.68,1.2})
            options.push_back({unit({dx,double(side)})*798,.1});

        double best=-1e30;
        V answer={798,0};
        for(const auto& op:options) {
            V k={round(op.k.x),round(op.k.y)};
            Ball s{b,k};
            double value=-1e30, risk=0, blocked=0;
            for(int n=1;n<=44;++n) {
                s=advance(s);
                if(s.goal) {
                    value=s.goal<0?-150:
                        43-.49*n-2.4*risk-3.0*blocked+
                        .4*(1-abs(s.x.y-C)/(G*.5));
                    break;
                }
                double rival=1e8, foeBody=1e8, ally=1e8;
                double nearBody=1e8;
                for(int i=4;i<8;++i) {
                    double g=gap(i,s.x,n);
                    foeBody=min(foeBody,g-450);
                    nearBody=min(nearBody,len(s.x-coast[n][i])-450);
                    if(p[i].cd<=n) rival=min(rival,g-490);
                }
                for(int i=0;i<4;++i)
                    if(n>=(i==seat?6:p[i].cd))
                        ally=min(ally,gap(i,s.x,n)-470);
                double prog=(s.x.x-b.x)*.001;
                double edge=1-abs(s.x.y-C)/(H*.5);
                risk+=lim((140-foeBody)/720,0,1.2);
                blocked+=lim(-nearBody/400,0,1.);
                if(n<=2 && nearBody<-55 && rival<0) {
                    value=-9+1.2*prog+.001*k.x;
                    break;
                }
                if(n<3) continue;

                double control=lim((rival-ally)/650,-3,3);
                value=(danger?1.1:.76)*prog+(.9+(keep?.38:0))*control
                    +lim((s.x.x-2600)/1500,-2.,2.)+.58*edge
                    -.83*risk-1.9*blocked+op.bonus;
                if(ally<=0 && rival>170) {
                    // Keep evaluating actual scoring trajectories; otherwise
                    // this is a plausible receiving point.
                    if(k.x<410 || s.x.x<W-4200 || abs(s.x.y-C)>1500) {
                        value+=1.85;
                        break;
                    }
                }
                if(rival<=0 || foeBody< -170) {
                    value-=rival< -100?2.5:1.65;
                    if(ally<=0 || n<=4 || s.x.x<W-3200 ||
                       k.x<420 || abs(s.x.y-C)>G*.65) break;
                }
                if(n>=29 && (s.v.x<120 || s.x.x<W-5200)) break;
            }
            if(danger && k.x<0) value-=5;
            if(value>best) {best=value;answer=k;}
        }
        return answer;
    }

    void act() {
        predict();
        const auto& me=p[seat];
        const bool keeper=seat==0;
        const bool trailing=t>steps-215 && ours<theirs;
        const bool leading=t>steps-295 && ours>theirs;
        int mate=seat==0?1:0, foe=4;
        auto priority=[&](int i) {
            return eta[i]+.00024*len(p[i].x-b);
        };
        for(int i=0;i<4;++i)
            if(i!=seat && priority(i)<priority(mate)) mate=i;
        for(int i=5;i<8;++i)
            if(priority(i)<priority(foe)) foe=i;
        int goal=N+1;
        for(int n=1;n<=N;++n) if(path[n].goal==-1) {goal=n;break;}
        bool shot=goal<=N;
        double reserve=b.x<3250?-1.9:b.x<6400?1.0:b.x<10000?5.4:10.;
        if(style=="press") reserve-=1.7;
        if(style=="counter" || leading) reserve+=1.7;
        if(trailing) reserve-=3.3;
        if(last==t-1) reserve-=1.25;
        if(message[mate]==1 || message[mate]==2) reserve+=.32;
        bool chase=priority(seat)<priority(mate);
        if(keeper) {
            chase=priority(seat)+reserve<priority(mate)
                && (eta[seat]<=eta[foe]+2 || b.x<4400)
                && (b.x<10200 || trailing || me.x.x>5600);
            if(b.x<1800 && eta[seat]<=eta[mate]+1) chase=true;
            if(shot && eta[seat]<goal &&
               (eta[seat]<=eta[mate]+2 || goal<=10)) chase=true;
        }

        double myDist=sq(me.x-b);
        bool kickNow=me.cd==0 && myDist<=500.*500.;
        if(kickNow) {
            for(int i=0;i<4;++i) if(i!=seat && p[i].cd==0) {
                double d=sq(p[i].x-b);
                if(d<=500.*500. &&
                    (d+13000<myDist || (abs(d-myDist)<=13000 && i<seat))) {
                    // Do not defer a last-line save to an unknown intention.
                    if(!(keeper && b.x<950 && bv.x< -260)) kickNow=false;
                }
            }
        }
        V k{},target;
        int out=keeper?3:0;
        if(kickNow) {
            k=strike();
            target=b+unit(k)*930;
            if(keeper && (b.x>3950 || eta[foe]<=2))
                target={lim(.24*b.x+850,850,4400),C+(b.y-C)*.22};
            out=2;
        } else if(chase) {
            last=t;
            target=meet[seat];
            if(eta[seat]>=N && !shot) target=legal(path[N].x);
            // On a stationary ball, get within range without charging through it.
            if(len(bv)<115 && len(b-me.x)<1050 && b.x>me.x.x+100)
                target=legal(b+V{-285,lim((me.x.y-b.y)*.23,-160,160)});
            out=1;
        } else if(keeper) {
            V threat=eta[foe]<=4?b:path[6].goal?b:path[6].x;
            double depth=lim(735+.245*threat.x,620,4510);
            if(style=="press") depth+=350;
            if(style=="counter") depth-=330;
            if(leading) depth-=300;
            if(trailing) depth+=620;
            bool contested=eta[foe]<=eta[mate]+2;
            if(contested && threat.x<6200)
                depth=min(depth,lim(.22*threat.x+240,600,1510));
            depth=lim(depth,410,max(410.,threat.x-380));
            double ratio=lim(depth/max(800.,threat.x),0.,.72);
            target={depth,C+lim((threat.y-C)*ratio,-1640.,1640.)};
            if(threat.x<2100)
                target.y=lim(target.y,C-G*.45,C+G*.45);
            if(bv.x< -160 && b.x>depth && (shot || eta[foe]>3)) {
                for(int n=1;n<=N && !path[n].goal;++n) {
                    if(path[n].x.x>depth+120) continue;
                    if(shot || abs(path[n].x.y-C)<G*.5+460)
                        target.y=lim(path[n].x.y,C-1320,C+1320);
                    break;
                }
            }
            if(shot && goal>1) {
                // If kicking is unavailable, look for a physical block instead.
                double best=-1e30;
                for(int n=1;n<goal;++n) {
                    V z=legal(path[n].x);
                    double miss=max(0.,gap(seat,z,n))+len(z-path[n].x);
                    double val=-miss-17*n+.035*z.x;
                    if(val>best) {best=val;target=z;}
                }
            }
        } else {
            bool attack=eta[mate]+1<eta[foe];
            double lane=seat==1?.23:seat==2?.77:.5;
            double x=b.x+(attack?(seat==3?1550:2500):-1800);
            if(style=="counter" && !attack) x-=650;
            target={lim(x,1300,W-1300),
                    lim(H*lane+.17*(b.y-C),750,H-750)};
        }
        if(out!=1 && out!=2 && !shot)
            for(int i=0;i<4;++i) if(i!=seat) {
                V d=target-p[i].x;
                double r=len(d);
                if(r<680 && r>1) target=target+unit(d)*(.55*(680-r));
            }
        V a=cap(drive(target,chase || shot || kickNow || b.x<3500),39.25);
        cout<<lround(a.x)<<' '<<lround(a.y)<<' '
            <<lround(k.x)<<' '<<lround(k.y)<<' '<<out<<'\n'<<flush;
    }
};

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);
    Bot q;
    string line, tag;
    int version;
    if(!getline(cin,line)) return 0;
    istringstream header(line);
    if(!(header>>tag>>version>>q.W>>q.H>>q.G>>q.steps>>q.seat>>q.style) ||
       tag!="ARENA4" || version!=1 || q.seat<0 || q.seat>3) return 0;
    q.C=q.H*.5;
    while(getline(cin,line)) {
        istringstream in(line);
        if(!(in>>tag>>q.t>>q.ours>>q.theirs>>q.b.x>>q.b.y>>q.bv.x>>q.bv.y)
           || tag!="STEP") break;
        for(auto& a:q.p)
            if(!(in>>a.x.x>>a.x.y>>a.v.x>>a.v.y>>a.cd)) return 0;
        for(int i=0;i<4;++i) if(i!=q.seat) {
            if(!(in>>q.message[i])) return 0;
            if(q.message[i]<0 || q.message[i]>255) q.message[i]=0;
        }
        q.act();
    }
    return 0;
}
