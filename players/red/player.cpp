#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string>
#include "soccer.hpp"

namespace red {

using soccer::Action;
using soccer::Obs;
using soccer::Config;
constexpr int horizon = 62;
constexpr double pi = 3.14159265358979323846;

double bound(double x, double lo, double hi) { return std::max(lo, std::min(hi, x)); }
struct Vec {
    double x = 0, y = 0;
    Vec operator+(Vec p) const { return {x + p.x, y + p.y}; }
    Vec operator-(Vec p) const { return {x - p.x, y - p.y}; }
    Vec operator*(double k) const { return {x * k, y * k}; }
    double square() const { return x * x + y * y; }
    double length() const { return std::sqrt(square()); }
};
Vec limited(Vec a, double norm) {
    double d = a.length();
    return d > norm ? a * (norm / d) : a;
}
Vec rounded(Vec a) { return {std::round(a.x), std::round(a.y)}; }

struct Ball {
    int x, y, vx, vy;
    Vec pos() const { return {double(x), double(y)}; }
};
struct Track {
    std::array<Ball, horizon + 1> pt{};
    int end = 0, goal = 0;
};
enum Style { standard, press, possession, counter };
Style parseStyle(const std::string& s) {
    if (s == "press") return press;
    if (s == "possession") return possession;
    if (s == "counter") return counter;
    return standard;
}
struct Intercept {
    int time = horizon + 8;
    double arrival = horizon + 8;
    Vec target;
};

struct Reception {
    double mass = 0, peak = 0;
    int step = 0;
    Vec spot;
    void add(double probability, int t, Vec p) {
        mass += probability;
        if (probability > peak) { peak = probability; step = t; spot = p; }
    }
};

class Team {
    double w, h, cy, goalHalf;
    int turns;
    Style style;
    soccer::Wall walls[8];
    int wallCount;
    double coast[horizon + 1]{}, radius[horizon + 1]{}, flight[horizon + 1]{};
    std::array<Vec, 48> directions;
    Vec pos[8], vel[8], center[horizon + 1][8];
    Vec previousVel[8]{}, firstAccel[8]{}, response[horizon + 1][4];
    bool seen = false;
    int cool[8]{};
    Ball ball{};
    int tick = 0, scoreDiff = 0, lastHunter = -1;

    void prepare(const Obs& o) {
        tick = int(o.t);
        scoreDiff = int(o.my_score - o.opp_score);
        ball = {int(o.bx), int(o.by), int(o.bvx), int(o.bvy)};
        for (int j = 0; j < 8; ++j) {
            const auto& p = o.pl[j];
            pos[j] = {double(p.x), double(p.y)};
            vel[j] = {double(p.vx), double(p.vy)};
            firstAccel[j] = seen && j >= 4 ? limited(vel[j]*(1.0/0.9) - previousVel[j],40)*0.75 : Vec{};
            previousVel[j] = vel[j];
            cool[j] = int(p.cd);
            for (int n = 0; n <= horizon; ++n) {
                Vec v = pos[j] + vel[j] * coast[n];
                center[n][j] = {bound(v.x, 300, w - 300), bound(v.y, 300, h - 300)};
            }
        }
        seen = true;
    }

    // The referee tests the goal after player contacts and before wall contacts.
    int stepBall(Ball& b, int n, bool contacts) const {
        b.x += b.vx;
        b.y += b.vy;
        if (contacts && n <= 2) {
            const Ball initial = b;
            for (int j = 0; j < 8; ++j) {
                Vec body = center[n][j] + firstAccel[j]*coast[n];
                const int dx = initial.x - int(bound(body.x,300,w-300));
                const int dy = initial.y - int(bound(body.y,300,h-300));
                const int d2 = dx * dx + dy * dy;
                if (d2 >= 450 * 450 || d2 == 0) continue;
                const int d = int(std::sqrt(double(d2)));
                const int pen = 451 - d;
                b.x += pen * dx / d;
                b.y += pen * dy / d;
                Vec velocity = (vel[j]+firstAccel[j])*(n==1 ? 1.0 : 0.9);
                const int dot = (initial.vx - int(velocity.x)) * dx + (initial.vy - int(velocity.y)) * dy;
                if (dot < 0) {
                    b.vx -= int((3LL * dot * dx) / (2LL * d2));
                    b.vy -= int((3LL * dot * dy) / (2LL * d2));
                }
            }
        }
        if (b.y >= cy - goalHalf && b.y <= cy + goalHalf) {
            if (b.x < 0) return -1;
            if (b.x > w) return 1;
        }
        if (b.x < 150 || b.x > w - 150 || b.y < 150 || b.y > h - 150 ||
            std::min(b.x, int(w) - b.x) + std::min(b.y, int(h) - b.y) < 1213) {
            soccer::i64 x = b.x, y = b.y, vx = b.vx, vy = b.vy;
            soccer::wall_collide(walls, wallCount, int(cy - goalHalf), int(cy + goalHalf),
                                 true, 150, 4, 5, x, y, vx, vy);
            b = {int(x), int(y), int(vx), int(vy)};
        }
        b.vx = b.vx * 97 / 100;
        b.vy = b.vy * 97 / 100;
        return 0;
    }

    Track trajectory(Vec speed, bool contacts = true) const {
        Track tr;
        Ball b = ball;
        b.vx = int(speed.x);
        b.vy = int(speed.y);
        tr.pt[0] = b;
        for (int n = 1; n <= horizon; ++n) {
            tr.goal = stepBall(b, n, contacts);
            tr.pt[n] = b;
            tr.end = n;
            if (tr.goal) break;
        }
        return tr;
    }

    Intercept intercept(const Track& tr, int j) const {
        Intercept result;
        double closest = 1e20;
        for (int n = 0; n <= tr.end; ++n) {
            Vec target = tr.pt[n].pos();
            if (n < cool[j] && tr.goal == 0 && n < tr.end) continue;
            double reach = cool[j] <= n ? (n == 0 ? 500.0 : 478.0) : 415.0;
            if (n == tr.end && tr.goal != 0) reach = 425;
            double margin = (target - center[n][j]).length() - reach - radius[n];
            if (margin < closest) {
                closest = margin;
                result.target = target;
                result.time = n;
                result.arrival = n + std::max(0.0, margin) / 300.0;
            }
            if (margin <= 0) {
                result.time = n;
                result.target = target;
                result.arrival = n + std::max(-0.85, margin / 450.0);
                return result;
            }
        }
        return result;
    }

    Vec chase(int j, const Intercept& intercept) const {
        const int n = std::max(1, intercept.time);
        const Vec delta = intercept.target - (pos[j] + vel[j] * coast[n]);
        return limited(delta * (39.0 / std::max(39.0, radius[n])), 40);
    }

    Vec moveTo(int j, Vec target) const {
        target.x = bound(target.x, 305, w - 305);
        target.y = bound(target.y, 305, h - 305);
        const Vec desired = limited((target - pos[j]) * 0.245, 395);
        return limited(desired - vel[j], 40);
    }

    void forecastResponse() {
        Track old = trajectory({double(ball.vx),double(ball.vy)});
        Intercept arrivals[4];
        int first = 0;
        for (int i=0; i<4; ++i) {
            arrivals[i] = intercept(old,i+4);
            if (arrivals[i].arrival < arrivals[first].arrival) first=i;
        }
        for (int i=0; i<4; ++i) {
            int j = i+4;
            if (i==first && (i!=3 || arrivals[i].target.x>w-4200))
                firstAccel[j] = chase(j,arrivals[i])*0.82 + firstAccel[j]*0.18;
            for (int n=0; n<=horizon; ++n) {
                Vec p = pos[j] + (vel[j]+firstAccel[j])*coast[n];
                response[n][i] = {bound(p.x,300,w-300),bound(p.y,300,h-300)};
            }
        }
    }

    double fieldValue(Vec p, bool ours) const {
        const double x = bound(p.x, 0, w);
        const double lateral = std::abs(p.y - cy);
        const double toTheirGoal = std::sqrt((w - x) * (w - x) + lateral * lateral);
        const double toOurGoal = std::sqrt(x * x + lateral * lateral);
        double territory = (x - w * 0.5) * 0.0026;
        if (ours) {
            return territory + 48 + (style == possession ? 3 : 0)
                   + 0.0065 * std::max(0.0, 7900 - toTheirGoal)
                   - 0.0017 * lateral;
        }
        return territory - 47 - 0.0085 * std::max(0.0, 8100 - toOurGoal)
               + 0.0011 * lateral;
    }

    // Estimate the best first-time shot available to the recipient of a pass.
    // The nearest defender closes down while the keeper recovers toward the posts.
    double nextShot(const Reception& rec, bool ours) const {
        if (rec.mass < 0.16) return 0;
        const int n = rec.step;
        const Vec origin = rec.spot;
        const double goalX = ours ? w : 0;
        const double depth = std::abs(goalX - origin.x);
        if (turns-tick <= n || flight[std::min(horizon,turns-tick-n)] < depth) return 0;
        if (depth > 10300 || (depth < 150 && std::abs(origin.y - cy) > goalHalf)) return 0;
        int side = ours ? 4 : 0;
        Vec future[4], speed[4];
        int challenge = 0;
        double closest = 1e20;
        for (int i = 0; i < 4; ++i) {
            double d = (origin - center[n][side+i]).length();
            if (i == 3) d += depth > 3300 ? 8500 : 650 + 0.35 * std::abs(origin.y - cy);
            if (d < closest) { closest = d; challenge = i; }
        }
        for (int i = 0; i < 4; ++i) {
            int j = side + i;
            Vec c = center[n][j], target = c;
            if (i == challenge) target = origin;
            else if (i == 3) {
                Vec home = keeperHome({depth, origin.y});
                target = {ours ? w - home.x : home.x, home.y};
            }
            Vec delta = target - c;
            double d = delta.length();
            Vec dir = d < 1 ? Vec{} : delta * (1/d);
            double move = std::min(radius[n] * 0.85, std::max(0.0, d - (i == challenge ? 590 : 0)));
            future[i] = c + dir * move;
            speed[i] = vel[j] * (1 - 0.10 * coast[n]);
            if (d - move > 420)
                speed[i] = speed[i] + dir * (31.0 * coast[n]);
        }
        double best = 0;
        for (int post : {-2, -1, 0, 1, 2}) {
            Vec to = Vec{goalX + (ours ? 170 : -170), cy + post * goalHalf * 0.455} - origin;
            double length = to.length();
            if (length < 1) continue;
            Vec dir = to * (1.0/length);
            double risk[4]{};
            for (int k = 1; k < 28; ++k) {
                Vec p = origin + dir * flight[k];
                bool crossed = ours ? p.x > w : p.x < 0;
                const double active = 0.84 * radius[std::max(0, k - 1)];
                const double uncertainty = 150 + 0.15 * active + std::min(280, n * 15);
                const double r = (crossed ? 405 : 480) + active;
                for (int i = 0; i < 4; ++i) {
                    Vec player = future[i] + speed[i] * coast[k];
                    player.x = bound(player.x, 300, w-300);
                    player.y = bound(player.y, 300, h-300);
                    double d2 = (p-player).square();
                    if (d2 >= (r+uncertainty)*(r+uncertainty)) continue;
                    double can = bound(0.5 + (r-std::sqrt(d2))/(2*uncertainty), 0, 0.975);
                    risk[i] = std::max(risk[i], can);
                }
                if (crossed) {
                    if (std::abs(p.y-cy) <= goalHalf) {
                        double open = 1;
                        for (double v : risk) open *= 1-v;
                        best = std::max(best, open);
                    }
                    break;
                }
            }
        }
        return rec.mass * best * bound(1 - 0.018*n, 0.50, 1);
    }

    double kickValue(const Track& tr, int kicker, bool kicked) const {
        double best[8]{};
        double remain = 1, value = 0;
        Reception ours, theirs;
        for (int n = 1; n <= tr.end; ++n) {
            const bool goal = n == tr.end && tr.goal;
            const Vec p = tr.pt[n].pos();
            if (n == turns-tick && !goal) {
                value += remain * (scoreDiff > 0 ? 175 : scoreDiff < 0 ? -160 : 0);
                remain = 0;
                break;
            }
            double noUs = 1, noThem = 1;
            for (int j = 0; j < 8; ++j) {
                if (n < cool[j] || (kicked && j == kicker && n < 6)) continue;
                const bool own = j < 4;
                double r = own ? radius[n] * 0.93 : radius[n-1] * 0.96 + 9*coast[n];
                const double uncertainty = 72 + std::min(1260.0, 0.145 * r + 9 * n);
                const double base = (goal ? 410.0 : 495.0) + r;
                const Vec delta = p - (own ? center[n][j] : response[n][j-4]);
                if (delta.square() >= (base + uncertainty) * (base + uncertainty)) continue;
                const double d = delta.length();
                double prob = bound(0.5 + (base - d) / (2 * uncertainty), 0.0, 1.0);
                const double likely = own ? 0.988 : (j == 7 ? 0.966 : 0.946);
                prob *= likely;
                if (tr.goal == 1 && own && d > 450) prob *= 0.38;
                if (prob <= best[j]) continue;
                double incremental = (prob - best[j]) / (1 - best[j]);
                best[j] = prob;
                if (own) noUs *= 1 - incremental;
                else noThem *= 1 - incremental;
            }
            if (noUs < 1 || noThem < 1) {
                double us = (1 - noUs) * (0.5 + 0.5 * noThem);
                double them = (1 - noThem) * (0.5 + 0.5 * noUs);
                double timeCost = 0.52 * n;
                ours.add(remain * us, n, p);
                theirs.add(remain * them, n, p);
                value += remain * (us * (fieldValue(p, true) - timeCost)
                                 + them * (fieldValue(p, false) + std::min(4.0, 0.14 * n)));
                remain *= noUs * noThem;
            }
            if (goal) {
                value += remain * (tr.goal == 1 ? 265 - n * 0.55 : -330 + n * 0.45);
                remain = 0;
                break;
            }
            if (remain < 0.004) break;
        }
        const Vec end = tr.pt[tr.end].pos();
        return value + remain * (fieldValue(end, true) + fieldValue(end, false)) * 0.5
               + 127 * nextShot(ours, true) - 146 * nextShot(theirs, false);
    }

    Vec selectKick(int kicker, int opponentsReady) const {
        Vec bestKick{};
        double top = -1e12;
        const Vec start = ball.pos();
        int ourReady = 0;
        if (opponentsReady) {
            for (int j = 0; j < 4; ++j)
                ourReady += cool[j] == 0 && (pos[j] - start).square() <= 250000;
        }
        const Vec enemyKick = limited((Vec{-180,cy} - start) * 2, 800);
        auto tryKick = [&](Vec direction, double speed) {
            const double len = direction.length();
            if (len < 1) return;
            Vec shot = rounded(direction * (speed / len));
            soccer::i64 x = int(shot.x), y = int(shot.y);
            soccer::clamp_len(x, y, 800);
            shot = {double(x), double(y)};
            Track tr = trajectory(shot);
            double value = kickValue(tr, kicker, true);
            if (opponentsReady) {
                Vec joint = rounded(limited(shot * ourReady + enemyKick * std::min(1.5, double(opponentsReady)), 800));
                double contested = kickValue(trajectory(joint), kicker, true);
                value = value * 0.47 + 0.53 * contested + 0.0035 * shot.x;
            }
            if (value > top) { top = value; bestKick = shot; }
        };
        for (int s = 0; s <= 12; ++s) {
            const double aimY = cy + goalHalf * (s - 6) / 6.25;
            const double targetX = w + 180;
            tryKick({targetX - start.x, aimY - start.y}, 800);
            if ((s & 1) == 0) {
                for (const double wall : {150.0, h - 150}) {
                    double imageY = wall + (wall - aimY) / 0.80;
                    tryKick({targetX - start.x, imageY - start.y}, 800);
                }
            }
        }
        for (const Vec d : directions) {
            tryKick(d * 1000, 800);
            tryKick(d * 1000, 545);
            tryKick(d * 1000, 340);
        }
        for (int j = 0; j < 4; ++j) {
            if (j == kicker) continue;
            for (const int lead : {4, 10, 17}) {
                Vec point = center[lead][j];
                if (j != 3) point.x = std::min(w - 420.0, point.x + 85 * lead);
                Vec delta = point - start;
                tryKick(delta, 800);
                tryKick(delta, bound(delta.length() / (lead * (1 - 0.012 * lead)), 265, 790));
            }
        }
        // A ball already on its way to goal can be faster than a second kick.
        if (!opponentsReady && (ball.vx > 140 || std::abs(ball.vy) > 250)) {
            Track old = trajectory({double(ball.vx), double(ball.vy)});
            if (old.goal == 1 && kickValue(old, kicker, false) > top + 0.2) return {};
        }
        return bestKick;
    }

    Vec keeperHome(Vec b) const {
        double x = bound(490 + 0.105 * b.x, 480, 1600);
        double y = cy + (b.y - cy) * x / std::max(x + 180, b.x);
        return {x, bound(y, cy - goalHalf - 100, cy + goalHalf + 100)};
    }

    Vec guardShot(Vec origin, int delay, Vec normal) const {
        if (origin.x < 180 || origin.x > 9200 || delay > 8) return normal;
        struct Ray { std::array<Vec, 25> pt; int end = 0; };
        Ray rays[7];
        for (int j = 0; j < 7; ++j) {
            Vec aim{-135, cy + (j - 3) * goalHalf * 0.317};
            Vec dir = (aim-origin) * (1 / (aim-origin).length());
            for (int k = 1; k < 25; ++k) {
                Vec p = origin + dir * flight[k];
                rays[j].pt[k] = p;
                if (p.x < 0) {
                    if (std::abs(p.y-cy) <= goalHalf) rays[j].end = k;
                    break;
                }
            }
        }
        // Acceleration before seeing the shot must cover every possible aim.
        // Once the shot is visible the goalkeeper can choose a different pursuit.
        const int commit = delay + 1;
        double leverage[25]{};
        for (int k = 1; k < 25; ++k)
            for (int i = 0; i < commit; ++i) leverage[k] += coast[delay+k-i];
        auto loss = [&](Vec a) {
            Vec reachCenter[25];
            for (int k = 1; k < 25; ++k) {
                Vec c = pos[3] + vel[3]*coast[delay+k] + a*leverage[k];
                reachCenter[k] = {bound(c.x,300,w-300),bound(c.y,300,h-300)};
            }
            double worst = -150, sum = 0;
            for (const Ray& ray : rays) {
                if (!ray.end) continue;
                double gap = 1e10;
                for (int k = 1; k <= ray.end; ++k) {
                    double d = (ray.pt[k] - reachCenter[k]).length();
                    gap = std::min(gap, d - radius[k-1]*0.97 - (k==ray.end ? 423 : 485));
                }
                gap = std::max(gap, -150.0);
                worst = std::max(worst,gap);
                sum += gap;
            }
            return worst + 0.10*sum + (a-normal).length()*0.20;
        };
        Vec best = normal;
        double bestLoss = loss(best);
        for (int i = -1; i < int(directions.size()); i += (i < 0 ? 1 : 3)) {
            Vec a = i < 0 ? Vec{} : directions[i]*40;
            double cost = loss(a);
            if (cost < bestLoss) { bestLoss = cost; best = a; }
        }
        return best;
    }

public:
    Team(const Config& c, Style st)
        : w(double(c.w)), h(double(c.h)), cy(h / 2), goalHalf(double(c.goal) / 2),
          turns(int(c.steps)), style(st) {
        wallCount = soccer::make_walls(c, walls);
        double friction = 1, ballSpeed = 800;
        for (int n = 1; n <= horizon; ++n) {
            coast[n] = coast[n - 1] + friction;
            radius[n] = radius[n - 1] + 39.0 * coast[n];
            flight[n] = flight[n - 1] + ballSpeed;
            ballSpeed = std::max(0.0, 0.97 * ballSpeed - 0.43);
            friction *= 0.9;
        }
        for (size_t i = 0; i < directions.size(); ++i) {
            double a = i * 2.0 * pi / directions.size();
            directions[i] = {std::cos(a), std::sin(a)};
        }
    }

    Action play(const Obs& o) {
        prepare(o);
        const int seat = o.idx;
        int kicker = -1, opponentsReady = 0;
        bool ready[8]{};
        for (int j = 0; j < 8; ++j) {
            if (cool[j] || (pos[j] - ball.pos()).square() > 500.0 * 500.0) continue;
            ready[j] = true;
            if (j < 4) {
                if (kicker < 0 || (pos[j] - ball.pos()).square() < (pos[kicker] - ball.pos()).square()) kicker = j;
            } else ++opponentsReady;
        }
        Vec kick{}, plannedSpeed{double(ball.vx), double(ball.vy)};
        int shootingSeat = kicker;
        bool sendKick = kicker == seat || (kicker >= 0 && opponentsReady && ready[seat]);
        if (kicker >= 0) {
            forecastResponse();
            kick = selectKick(kicker, opponentsReady);
            if (kick.square() > 0) {
                plannedSpeed = kick;
                cool[kicker] = 6;
                if (opponentsReady) {
                    int count = 0;
                    for (int j = 0; j < 8; ++j) {
                        if (ready[j]) { cool[j] = 6; count += j < 4; }
                    }
                    Vec opposed = limited((Vec{-180,cy} - ball.pos()) * 2, 800);
                    plannedSpeed = rounded(limited(kick*count + opposed*std::min(1.5,double(opponentsReady)),800));
                }
                kicker = -1;
                opponentsReady = 0;
            }
        }
        Track tr = trajectory(plannedSpeed);
        Intercept hit[8];
        for (int j = 0; j < 8; ++j) hit[j] = intercept(tr, j);
        int opponent = 4;
        for (int j = 5; j < 8; ++j)
            if (hit[j].arrival < hit[opponent].arrival) opponent = j;
        int hunter = 0;
        double best = 1e12;
        for (int j = 0; j < 4; ++j) {
            double cost = hit[j].arrival - (lastHunter == j ? 0.75 : 0);
            if (j == 3) {
                if (hit[j].target.x > 4600 || (hit[j].target.x > 2700 && hit[j].arrival > hit[opponent].arrival - 2)) cost += 55;
                cost += 1.6 + std::abs(hit[j].target.y - cy) * 0.00038;
                if (std::abs(hit[j].target.y - cy) > 2650 && hit[j].arrival + 3 > hit[opponent].arrival) cost += 22;
            }
            if (cost < best) { best = cost; hunter = j; }
        }
        if (kicker >= 0) hunter = kicker;
        lastHunter = hunter;

        const int meet = std::min({hit[hunter].time, hit[opponent].time, 27, tr.end});
        Vec focus = tr.pt[meet].pos();
        bool control = kicker >= 0 || hit[hunter].arrival + 0.4 < hit[opponent].arrival;
        Track freeFlight;
        bool danger = false;
        if (plannedSpeed.x < -70) {
            freeFlight = trajectory(plannedSpeed, false);
            danger = freeFlight.goal == -1 && freeFlight.end < 42;
        }
        Vec acceleration[4]{};
        acceleration[hunter] = chase(hunter, hit[hunter]);
        if (hunter != 3 || (kicker < 0 && hit[opponent].arrival + 1.2 < hit[3].arrival)) {
            Vec keeper = keeperHome(focus);
            acceleration[3] = moveTo(3, keeper);
            if (danger) {
                Intercept save = intercept(freeFlight, 3);
                if (save.target.x < 3950 || save.arrival < hit[opponent].arrival - 2)
                    acceleration[3] = chase(3, save);
            } else if (kicker < 0 && hit[opponent].arrival < hit[hunter].arrival + 3.5) {
                acceleration[3] = guardShot(hit[opponent].target, hit[opponent].time, acceleration[3]);
            }
        }
        int remaining[3], count = 0;
        for (int j = 0; j < 3; ++j) if (j != hunter) remaining[count++] = j;
        double push = (style == press ? 440 : style == counter ? -340 : 0);
        if (turns - tick < 150) push += scoreDiff < 0 ? 750 : scoreDiff > 0 ? -650 : 0;
        Vec screen;
        bool secure = !danger && (kicker >= 0 ? opponentsReady == 0 : hit[hunter].arrival + 2.8 < hit[opponent].arrival);
        if (secure) {
            screen = {bound(focus.x - 2450 + push, 2700, w - 2750), cy + (focus.y - cy) * 0.25};
        } else {
            double x = bound(focus.x * 0.60 - 390 + push, 950, w - 4000);
            screen = {x, cy + (focus.y - cy) * bound(x / std::max(900.0, focus.x), 0.12, 0.60)};
            int mark = -1;
            double threat = 1e9;
            for (int j = 4; j < 8; ++j) {
                if (j == opponent) continue;
                Vec p = center[8][j];
                double cost = p.x + 0.53 * std::abs(p.y-cy);
                if (p.x < focus.x + 1300 && cost < threat) { mark = j; threat = cost; }
            }
            if (mark >= 0) {
                Vec receiver = center[8][mark];
                Vec guard = receiver + limited(Vec{-receiver.x,cy-receiver.y}, 700);
                screen.x = std::min(screen.x, std::max(650.0, guard.x));
                double importance = bound((focus.x + 1200 - receiver.x)/3600.0,0.0,0.82);
                screen.y += (guard.y - screen.y) * importance;
            }
        }
        double frontX = bound(focus.x + (control ? 5250 : 3300) + push,
                              control ? w * 0.64 : w * 0.56, w - 1000);
        double width = bound(1100 + (w - frontX) * 0.14, 1250, 2460);
        int assignment[3] = {0, 1, 2};
        Vec chosen[3]{};
        double bestFormation = 1e30;
        for (int flank : {-1, 1}) {
            Vec front{frontX, cy + flank * width};
            Vec trail = screen;
            if (control && std::abs(focus.y - cy) < 1700) trail.y -= flank * 900;
            Vec slots[3] = {front, trail, keeperHome(focus)};
            int order[3] = {0, 1, 2};
            do {
                double cost = 0;
                for (int i = 0; i < count; ++i) {
                    int j = remaining[i];
                    cost += (slots[order[i]] - center[6][j]).length();
                }
                cost += 0.95 * flank * (focus.y - cy);
                for (int j = 4; j < 8; ++j) cost += 0.3 * std::max(0.0, 2400 - (front - center[5][j]).length());
                if (cost < bestFormation) {
                    bestFormation = cost;
                    for (int i = 0; i < count; ++i) { assignment[i] = order[i]; chosen[i] = slots[assignment[i]]; }
                }
            } while (std::next_permutation(order, order + count));
        }
        for (int i = 0; i < count; ++i) acceleration[remaining[i]] = moveTo(remaining[i], chosen[i]);

        Vec a = rounded(acceleration[seat]);
        if (seat == shootingSeat && kick.square() > 0 &&
            (ball.pos()+plannedSpeed-center[1][seat]).square() < 515.0*515.0) a = {};
        if (!sendKick) kick = {};
        Action action;
        action.ax = int(a.x); action.ay = int(a.y);
        action.kx = int(kick.x); action.ky = int(kick.y);
        action.msg = 0;
        return action;
    }
};
} // namespace red

int main() {
    char tag[16], style[32];
    int version, width, height, goal, steps, seat;
    if (std::scanf("%15s%d%d%d%d%d%d%31s", tag, &version, &width, &height, &goal, &steps, &seat, style) != 8 ||
        std::string(tag) != "ARENA4" || version != 1 || seat < 0 || seat >= 4) return 0;
    soccer::Config cfg;
    cfg.w = width; cfg.h = height; cfg.goal = goal; cfg.steps = steps;
    red::Team team(cfg, red::parseStyle(style));
    soccer::Obs o;
    o.idx = seat;
    while (std::scanf("%15s", tag) == 1 && std::string(tag) == "STEP") {
        if (std::scanf("%lld%lld%lld%lld%lld%lld%lld", &o.t, &o.my_score, &o.opp_score,
                       &o.bx, &o.by, &o.bvx, &o.bvy) != 7) break;
        for (auto& p : o.pl)
            if (std::scanf("%lld%lld%lld%lld%lld", &p.x, &p.y, &p.vx, &p.vy, &p.cd) != 5) return 0;
        for (auto& m : o.mate_msg) if (std::scanf("%lld", &m) != 1) return 0;
        auto a = team.play(o);
        std::printf("%lld %lld %lld %lld %lld\n", a.ax, a.ay, a.kx, a.ky, a.msg);
        std::fflush(stdout);
    }
    return 0;
}
