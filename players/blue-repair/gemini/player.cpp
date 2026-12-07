#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string>

namespace {

constexpr double kPlayerR = 300.0;
constexpr double kBallR = 150.0;
constexpr double kKickRange = 500.0;
constexpr double kMaxAccel = 40.0;
constexpr double kMaxKick = 800.0;
constexpr double kMaxPlayerSpeed = 360.0;
constexpr double kCornerCut = 1000.0;
constexpr int kPredSteps = 40;

struct Vec2 {
    double x = 0.0;
    double y = 0.0;

    Vec2 operator+(const Vec2& o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(const Vec2& o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(double s) const { return {x * s, y * s}; }
    Vec2 operator/(double s) const { return {x / s, y / s}; }

    double len2() const { return x * x + y * y; }
    double len() const { return std::hypot(x, y); }
    double dot(const Vec2& o) const { return x * o.x + y * o.y; }

    Vec2 norm() const {
        double l = len();
        if (l < 1e-9) return {0.0, 0.0};
        return {x / l, y / l};
    }

    Vec2 clampLen(double maxL) const {
        double l = len();
        if (l <= maxL || l < 1e-9) return *this;
        return {x * (maxL / l), y * (maxL / l)};
    }
};

struct Player {
    Vec2 pos;
    Vec2 vel;
    int cooldown = 0;
};

enum Role {
    ROLE_GK = 0,
    ROLE_CHASER = 1,
    ROLE_MID = 2,
    ROLE_ATTACK = 3
};

enum Style {
    STYLE_STANDARD = 0,
    STYLE_PRESS = 1,
    STYLE_POSSESSION = 2,
    STYLE_COUNTER = 3
};

double trunc97(double v) {
    return static_cast<double>(static_cast<long long>(v * 97.0 / 100.0));
}

double trunc90(double v) {
    return static_cast<double>(static_cast<long long>(v * 9.0 / 10.0));
}

double distPointToSeg(Vec2 p, Vec2 a, Vec2 b) {
    Vec2 ab = b - a;
    double ab2 = ab.len2();
    if (ab2 < 1e-9) return (p - a).len();
    double t = (p - a).dot(ab) / ab2;
    t = std::max(0.0, std::min(1.0, t));
    Vec2 proj = a + ab * t;
    return (p - proj).len();
}

Vec2 clampToField(Vec2 p, double W, double H, double margin) {
    p.x = std::max(margin, std::min(W - margin, p.x));
    p.y = std::max(margin, std::min(H - margin, p.y));
    double chamfer = kCornerCut + margin * 1.41421356;
    auto fixCorner = [&](double cx, double cy, double sx, double sy) {
        double dx = (p.x - cx) * sx;
        double dy = (p.y - cy) * sy;
        if (dx + dy < chamfer) {
            double push = 0.5 * (chamfer - (dx + dy));
            p.x += sx * push;
            p.y += sy * push;
        }
    };
    fixCorner(0.0, 0.0, 1.0, 1.0);
    fixCorner(W, 0.0, -1.0, 1.0);
    fixCorner(0.0, H, 1.0, -1.0);
    fixCorner(W, H, -1.0, -1.0);
    p.x = std::max(margin, std::min(W - margin, p.x));
    p.y = std::max(margin, std::min(H - margin, p.y));
    return p;
}

void stepBall(Vec2& pos, Vec2& vel, double W, double H, double gyMin, double gyMax, int& goalSide) {
    pos = pos + vel;
    bool inGoalY = (pos.y >= gyMin && pos.y <= gyMax);
    if (inGoalY && goalSide == 0) {
        if (pos.x <= 0.0) {
            goalSide = -1;
            return;
        } else if (pos.x >= W) {
            goalSide = 1;
            return;
        }
    }
    if (!inGoalY) {
        if (pos.x < kBallR) {
            pos.x = kBallR;
            if (vel.x < 0.0) vel.x = -vel.x * 0.8;
        } else if (pos.x > W - kBallR) {
            pos.x = W - kBallR;
            if (vel.x > 0.0) vel.x = -vel.x * 0.8;
        }
    }
    if (pos.y < kBallR) {
        pos.y = kBallR;
        if (vel.y < 0.0) vel.y = -vel.y * 0.8;
    } else if (pos.y > H - kBallR) {
        pos.y = H - kBallR;
        if (vel.y > 0.0) vel.y = -vel.y * 0.8;
    }

    const double chamfer = kCornerCut + kBallR * 1.41421356;
    auto bounceCorner = [&](double cx, double cy, double sx, double sy) {
        double dx = (pos.x - cx) * sx;
        double dy = (pos.y - cy) * sy;
        if (dx + dy < chamfer) {
            double pen = (chamfer - (dx + dy)) * 0.5;
            pos.x += sx * pen;
            pos.y += sy * pen;
            double vn = vel.x * sx + vel.y * sy;
            if (vn < 0.0) {
                vel.x -= 0.9 * sx * vn;
                vel.y -= 0.9 * sy * vn;
            }
        }
    };
    bounceCorner(0.0, 0.0, 1.0, 1.0);
    bounceCorner(W, 0.0, -1.0, 1.0);
    bounceCorner(0.0, H, 1.0, -1.0);
    bounceCorner(W, H, -1.0, -1.0);

    vel.x = trunc97(vel.x);
    vel.y = trunc97(vel.y);
}

struct BallPred {
    std::array<Vec2, kPredSteps + 1> pos{};
    std::array<Vec2, kPredSteps + 1> vel{};
    int goalStep = -1;
    int goalSide = 0;
};

BallPred predictBall(Vec2 pos, Vec2 vel, double W, double H, double gyMin, double gyMax) {
    BallPred res;
    res.pos[0] = pos;
    res.vel[0] = vel;
    for (int t = 1; t <= kPredSteps; ++t) {
        int gSide = res.goalSide;
        stepBall(pos, vel, W, H, gyMin, gyMax, gSide);
        if (res.goalSide == 0 && gSide != 0) {
            res.goalSide = gSide;
            res.goalStep = t;
        }
        res.pos[t] = pos;
        res.vel[t] = vel;
        if (res.goalSide != 0) {
            for (int k = t + 1; k <= kPredSteps; ++k) {
                res.pos[k] = pos;
                res.vel[k] = Vec2{0.0, 0.0};
            }
            break;
        }
    }
    return res;
}

Vec2 steerTo(const Player& p, Vec2 target, double maxSpeed, double W, double H, bool brakeAtTarget, double brakeGain = 0.30) {
    target = clampToField(target, W, H, kPlayerR + 15.0);
    Vec2 d = target - p.pos;
    double dist = d.len();
    if (dist < 10.0) {
        return brakeAtTarget ? (p.vel * -1.0).clampLen(kMaxAccel) : Vec2{0.0, 0.0};
    }
    double desiredSpeed = maxSpeed;
    if (brakeAtTarget) {
        desiredSpeed = std::min(maxSpeed, dist * brakeGain);
    }
    Vec2 vDes = d.norm() * desiredSpeed;
    return (vDes - p.vel).clampLen(kMaxAccel);
}

struct KickEval {
    bool scores = false;
    int goalStep = 999;
    double minOppClear = 1e9;
    double earlyOppClear = 1e9;
    bool hitsTeammateEarly = false;
    int oppEta = 999;
    int targetEta = 999;
};

KickEval simulateKick(Vec2 start, Vec2 vel, int kickerSeat, int targetSeat,
                      const std::array<Player, 4>& own, const std::array<Player, 4>& opp,
                      const std::array<double, kPredSteps + 1>& vScale,
                      const std::array<double, kPredSteps + 1>& aReach,
                      double W, double H, double gyMin, double gyMax, int maxSteps) {
    KickEval ev;
    Vec2 b = start;
    Vec2 v = vel;
    int gSide = 0;
    for (int t = 1; t <= maxSteps; ++t) {
        stepBall(b, v, W, H, gyMin, gyMax, gSide);
        if (gSide == 1 && !ev.scores) {
            ev.scores = true;
            ev.goalStep = t;
            break;
        }
        if (gSide == -1) {
            ev.minOppClear = -2000.0;
            break;
        }
        if (t <= 4) {
            for (int i = 0; i < 4; ++i) {
                if (i == kickerSeat || i == targetSeat) continue;
                Vec2 tc = own[i].pos + own[i].vel * vScale[t];
                if ((b - tc).len() < kPlayerR + kBallR + 40.0) {
                    ev.hitsTeammateEarly = true;
                }
            }
        }
        if (targetSeat >= 0 && ev.targetEta == 999 && t >= own[targetSeat].cooldown) {
            Vec2 tc = own[targetSeat].pos + own[targetSeat].vel * vScale[t];
            if ((b - tc).len() <= aReach[t] + kKickRange) {
                ev.targetEta = t;
            }
        }
        for (const auto& o : opp) {
            Vec2 oc = o.pos + o.vel * vScale[t];
            double reach = aReach[t] + (o.cooldown <= t ? kKickRange : (kPlayerR + kBallR));
            double c = (b - oc).len() - reach;
            if (c < ev.minOppClear) ev.minOppClear = c;
            if (t <= 5 && c < ev.earlyOppClear) ev.earlyOppClear = c;
            if (c <= 0.0 && ev.oppEta == 999) ev.oppEta = t;
        }
    }
    return ev;
}

}  // namespace

int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    std::string tag, styleStr;
    int ver = 0, W_i = 17000, H_i = 11300, GOAL_i = 2000, STEPS = 1200, SEAT = 0;
    if (!(std::cin >> tag >> ver >> W_i >> H_i >> GOAL_i >> STEPS >> SEAT >> styleStr)) {
        return 0;
    }

    const double W = static_cast<double>(W_i);
    const double H = static_cast<double>(H_i);
    const double GOAL = static_cast<double>(GOAL_i);
    const double gyMin = (H - GOAL) * 0.5;
    const double gyMax = (H + GOAL) * 0.5;

    Style style = STYLE_STANDARD;
    if (styleStr == "press") style = STYLE_PRESS;
    else if (styleStr == "possession") style = STYLE_POSSESSION;
    else if (styleStr == "counter") style = STYLE_COUNTER;

    std::array<double, kPredSteps + 1> vScale{};
    std::array<double, kPredSteps + 1> aReach{};
    double p09 = 1.0;
    for (int t = 1; t <= kPredSteps; ++t) {
        vScale[t] = vScale[t - 1] + p09;
        aReach[t] = aReach[t - 1] + kMaxAccel * vScale[t];
        p09 *= 0.9;
    }

    std::array<bool, 4> alive{true, true, true, true};
    std::array<int, 4> noBeat{0, 0, 0, 0};
    std::array<Player, 4> prevOwn{};
    bool hasPrev = false;
    int ourKickoffProtect = 0;

    std::string stepTag;
    while (std::cin >> stepTag) {
        int tStep = 0, ownScore = 0, oppScore = 0;
        Vec2 ballPos, ballVel;
        if (!(std::cin >> tStep >> ownScore >> oppScore >> ballPos.x >> ballPos.y >> ballVel.x >> ballVel.y)) {
            break;
        }

        std::array<Player, 4> own;
        std::array<Player, 4> opp;
        for (int i = 0; i < 4; ++i) {
            std::cin >> own[i].pos.x >> own[i].pos.y >> own[i].vel.x >> own[i].vel.y >> own[i].cooldown;
        }
        for (int i = 0; i < 4; ++i) {
            std::cin >> opp[i].pos.x >> opp[i].pos.y >> opp[i].vel.x >> opp[i].vel.y >> opp[i].cooldown;
        }
        std::array<int, 3> msgs{};
        std::cin >> msgs[0] >> msgs[1] >> msgs[2];

        if (tStep > 0) {
            std::array<int, 4> prevMsg{};
            int mIdx = 0;
            for (int i = 0; i < 4; ++i) {
                if (i == SEAT) continue;
                prevMsg[i] = msgs[mIdx++];
            }
            for (int i = 0; i < 4; ++i) {
                if (i == SEAT) {
                    alive[i] = true;
                    noBeat[i] = 0;
                    continue;
                }
                bool activeSign = false;
                if (hasPrev) {
                    double evx = trunc90(prevOwn[i].vel.x);
                    double evy = trunc90(prevOwn[i].vel.y);
                    if (std::hypot(own[i].vel.x - evx, own[i].vel.y - evy) > 2.0) {
                        activeSign = true;
                    }
                    if (prevOwn[i].cooldown == 0 && own[i].cooldown > 0) {
                        activeSign = true;
                    }
                }
                if (prevMsg[i] == 200 + i || activeSign) {
                    noBeat[i] = 0;
                    alive[i] = true;
                } else {
                    noBeat[i]++;
                    if (noBeat[i] >= 4) {
                        alive[i] = false;
                    }
                }
            }
        }
        prevOwn = own;
        hasPrev = true;

        BallPred bp = predictBall(ballPos, ballVel, W, H, gyMin, gyMax);

        std::array<int, 4> etaOwn{};
        std::array<int, 4> etaOpp{};
        std::array<double, 4> distBallOwn{};
        std::array<double, 4> distBallOpp{};
        std::array<bool, 4> canKickNow{};
        int minOwnEta = 999;
        int minOppEta = 999;

        for (int i = 0; i < 4; ++i) {
            Vec2 dOwn = own[i].pos - ballPos;
            distBallOwn[i] = dOwn.len();
            canKickNow[i] = (dOwn.len2() <= kKickRange * kKickRange + 1e-6 && own[i].cooldown == 0);
            etaOwn[i] = 999;
            for (int t = 0; t <= kPredSteps; ++t) {
                if (t < own[i].cooldown) continue;
                Vec2 c = own[i].pos + own[i].vel * vScale[t];
                double reach = aReach[t] + kKickRange;
                if ((bp.pos[t] - c).len() <= reach) {
                    etaOwn[i] = t;
                    break;
                }
            }
            if (alive[i]) minOwnEta = std::min(minOwnEta, etaOwn[i]);

            distBallOpp[i] = (opp[i].pos - ballPos).len();
            etaOpp[i] = 999;
            for (int t = 0; t <= kPredSteps; ++t) {
                if (t < opp[i].cooldown) continue;
                Vec2 c = opp[i].pos + opp[i].vel * vScale[t];
                double reach = aReach[t] + kKickRange;
                if ((bp.pos[t] - c).len() <= reach) {
                    etaOpp[i] = t;
                    break;
                }
            }
            minOppEta = std::min(minOppEta, etaOpp[i]);
        }

        bool weHaveControl = (minOwnEta <= minOppEta);

        int gkIdx = 3;
        if (!alive[3]) {
            if (alive[1]) gkIdx = 1;
            else if (alive[2]) gkIdx = 2;
            else gkIdx = 0;
        }

        std::array<Role, 4> roles{};
        roles[gkIdx] = ROLE_GK;

        int chaserIdx = -1;
        for (int pass = 0; pass < 2 && chaserIdx == -1; ++pass) {
            for (int i = 0; i < 4; ++i) {
                if (i == gkIdx) continue;
                if (pass == 0 && !alive[i]) continue;
                if (chaserIdx == -1 ||
                    etaOwn[i] < etaOwn[chaserIdx] ||
                    (etaOwn[i] == etaOwn[chaserIdx] && distBallOwn[i] < distBallOwn[chaserIdx] - 1e-6) ||
                    (etaOwn[i] == etaOwn[chaserIdx] && std::abs(distBallOwn[i] - distBallOwn[chaserIdx]) <= 1e-6 && i < chaserIdx)) {
                    chaserIdx = i;
                }
            }
        }
        roles[chaserIdx] = ROLE_CHASER;

        int remA = -1, remB = -1;
        for (int i = 0; i < 4; ++i) {
            if (i == gkIdx || i == chaserIdx) continue;
            if (remA == -1) remA = i;
            else remB = i;
        }
        auto midPriority = [](int s) {
            if (s == 1) return 3;
            if (s == 2) return 2;
            return 1;
        };
        if (midPriority(remA) >= midPriority(remB)) {
            roles[remA] = ROLE_MID;
            roles[remB] = ROLE_ATTACK;
        } else {
            roles[remB] = ROLE_MID;
            roles[remA] = ROLE_ATTACK;
        }

        const Player& me = own[SEAT];
        Role myRole = roles[SEAT];
        bool trailingLate = (ownScore < oppScore && tStep > 750);
        bool leadingLate = (ownScore > oppScore && tStep > 900);

        double minOppToBall = 1e18;
        double minOppToMe = 1e18;
        int nearestOppToBall = 0;
        int firstOppIdx = 0;
        int bestOppEta = 999;
        bool oppAboutToKick = false;
        for (int i = 0; i < 4; ++i) {
            if (distBallOpp[i] < minOppToBall) {
                minOppToBall = distBallOpp[i];
                nearestOppToBall = i;
            }
            if (etaOpp[i] < bestOppEta || (etaOpp[i] == bestOppEta && distBallOpp[i] < distBallOpp[firstOppIdx])) {
                bestOppEta = etaOpp[i];
                firstOppIdx = i;
            }
            if (distBallOpp[i] < 1100.0 && opp[i].cooldown <= 1) {
                oppAboutToKick = true;
            }
            minOppToMe = std::min(minOppToMe, (opp[i].pos - me.pos).len());
        }

        bool isRestart = (ballVel.len2() < 1e-6 && (ballPos - Vec2{W * 0.5, H * 0.5}).len() < 120.0);
        bool ourKickoff = isRestart && (distBallOwn[chaserIdx] <= minOppToBall + 50.0);
        bool oppKickoff = isRestart && !ourKickoff;

        if (isRestart) {
            ourKickoffProtect = ourKickoff ? 35 : 0;
        } else if (ourKickoffProtect > 0) {
            --ourKickoffProtect;
            bool teammateControlsSecond = false;
            for (int i = 0; i < 4; ++i) {
                if (i == gkIdx || !alive[i]) continue;
                if ((canKickNow[i] || etaOwn[i] <= 2) && minOppEta >= etaOwn[i] + 3 && ballPos.x > W * 0.5 + 500.0) {
                    teammateControlsSecond = true;
                    break;
                }
            }
            if (teammateControlsSecond || ballPos.x > W * 0.5 + 2800.0 || ballPos.x < 4500.0) {
                ourKickoffProtect = 0;
            }
        }

        bool dangerOwnGoal = (bp.goalSide == -1 && bp.goalStep <= 28);
        bool inDangerZone = (ballPos.x < 4500.0 || dangerOwnGoal);

        bool yieldKickToTeammate = false;
        if (canKickNow[SEAT] && !(ballPos.x < 3200.0 || dangerOwnGoal)) {
            for (int i = 0; i < 4; ++i) {
                if (i == SEAT || !alive[i] || !canKickNow[i]) continue;
                if (distBallOwn[i] < distBallOwn[SEAT] - 1e-6 ||
                    (std::abs(distBallOwn[i] - distBallOwn[SEAT]) <= 1e-6 && i < SEAT)) {
                    yieldKickToTeammate = true;
                    break;
                }
            }
        }

        Vec2 kickVec{0.0, 0.0};
        if (canKickNow[SEAT] && !yieldKickToTeammate) {
            double bestScore = -1e18;

            if (ballPos.x > 4500.0) {
                for (int k = 0; k < 7; ++k) {
                    double gy = gyMin + 220.0 + k * ((GOAL - 440.0) / 6.0);
                    Vec2 goalTarget{W + 100.0, gy};
                    Vec2 dir = (goalTarget - ballPos).norm();
                    if (dir.x < 0.12) continue;
                    Vec2 candVel = dir * kMaxKick;

                    KickEval ev = simulateKick(ballPos, candVel, SEAT, -1, own, opp, vScale, aReach, W, H, gyMin, gyMax, 35);
                    if (!ev.scores) continue;
                    if (ev.earlyOppClear < -60.0) continue;
                    if (ev.hitsTeammateEarly) continue;

                    double score = 160.0 + (ballPos.x - 5000.0) * 0.015;
                    if (ev.minOppClear > 0.0) {
                        score += 220.0 + std::min(400.0, ev.minOppClear) * 0.06;
                    } else {
                        score += std::max(-150.0, ev.minOppClear * 0.15);
                    }
                    if (ballPos.x > 12000.0) score += 80.0;
                    if (ev.goalStep <= 15 && ev.minOppClear > -80.0) score += 100.0;

                    if (score > bestScore) {
                        bestScore = score;
                        kickVec = candVel;
                    }
                }
            }

            if (ballPos.x > 13800.0 && (ballPos.y < gyMin - 150.0 || ballPos.y > gyMax + 150.0)) {
                Vec2 boxCenter{W - 1500.0, H * 0.5};
                Vec2 candVel = (boxCenter - ballPos).norm() * 620.0;
                KickEval ev = simulateKick(ballPos, candVel, SEAT, -1, own, opp, vScale, aReach, W, H, gyMin, gyMax, 16);
                double score = 110.0 + std::max(-100.0, ev.minOppClear * 0.12);
                if (score > bestScore) {
                    bestScore = score;
                    kickVec = candVel;
                }
            }

            for (int i = 0; i < 4; ++i) {
                if (i == SEAT || !alive[i]) continue;
                if (i == gkIdx && ballPos.x > 4000.0) continue;
                double rawDist = (own[i].pos - ballPos).len();
                if (rawDist < 850.0 || rawDist > 13000.0) continue;

                for (int spIdx = 0; spIdx < 2; ++spIdx) {
                    double speed = (spIdx == 0) ? std::max(420.0, std::min(760.0, rawDist * 0.09 + 180.0)) : 680.0;
                    if (inDangerZone) speed = std::max(speed, 680.0);
                    int estSteps = std::max(2, std::min(16, static_cast<int>(rawDist / speed)));
                    Vec2 lead = clampToField(own[i].pos + own[i].vel * vScale[estSteps] + Vec2{300.0, 0.0}, W, H, 400.0);
                    if ((lead - ballPos).len() < 800.0) continue;
                    if (inDangerZone && lead.x < ballPos.x + 1200.0) continue;

                    Vec2 candVel = (lead - ballPos).norm() * speed;
                    KickEval ev = simulateKick(ballPos, candVel, SEAT, i, own, opp, vScale, aReach, W, H, gyMin, gyMax, estSteps + 8);
                    if (ev.hitsTeammateEarly) continue;
                    if (ev.targetEta > 26 || ev.targetEta >= ev.oppEta) continue;
                    if (inDangerZone && ev.minOppClear < 100.0) continue;

                    int etaLead = ev.oppEta - ev.targetEta;
                    double score = (lead.x - ballPos.x) * 0.016 + std::min(6, etaLead) * 24.0 + std::min(600.0, ev.minOppClear) * 0.04;
                    if (etaLead >= 2) score += 25.0;
                    if (style == STYLE_POSSESSION && !inDangerZone) score += 30.0;
                    if (style == STYLE_COUNTER && lead.x > ballPos.x + 2200.0) score += 45.0;
                    if (minOppToMe < 1300.0) score += 35.0;
                    if (lead.x > 11000.0) score += 30.0;

                    if (score > bestScore) {
                        bestScore = score;
                        kickVec = candVel;
                    }
                }
            }

            Vec2 baseDir = (Vec2{W, H * 0.5} - ballPos).norm();
            double baseAngle = std::atan2(baseDir.y, baseDir.x);
            for (int a = -5; a <= 5; ++a) {
                double ang = baseAngle + a * 0.22;
                Vec2 dir{std::cos(ang), std::sin(ang)};
                if (dir.x < 0.05 && ballPos.x < 6500.0) continue;
                if (inDangerZone && dir.x < 0.35) continue;

                double kickSpd = 350.0;
                if (inDangerZone) {
                    kickSpd = kMaxKick;
                } else if (ourKickoff) {
                    kickSpd = (a == 0) ? kMaxKick : 620.0;
                } else {
                    Vec2 probe = clampToField(ballPos + dir * 2000.0, W, H, 380.0);
                    double minSegOpp = 1e18;
                    for (const auto& o : opp) {
                        minSegOpp = std::min(minSegOpp, distPointToSeg(o.pos, ballPos, probe));
                    }
                    if (minSegOpp > 1300.0) {
                        double fwdVel = std::max(0.0, me.vel.dot(dir));
                        kickSpd = std::min(430.0, std::max(250.0, fwdVel + 115.0));
                    } else {
                        kickSpd = 660.0;
                    }
                }

                Vec2 candVel = dir * kickSpd;
                KickEval ev = simulateKick(ballPos, candVel, SEAT, -1, own, opp, vScale, aReach, W, H, gyMin, gyMax, 12);
                if (ev.hitsTeammateEarly) continue;

                double score = dir.x * 50.0 + std::min(1200.0, std::max(-400.0, ev.minOppClear)) * 0.045 - std::abs(a) * 3.5;
                if (inDangerZone) {
                    bool outward = (ballPos.y >= H * 0.5) ? (dir.y > 0.12) : (dir.y < -0.12);
                    if (outward && dir.x > 0.40) score += 90.0;
                    if (ev.earlyOppClear > 80.0) score += 85.0;
                    if (ev.minOppClear > 100.0) score += 60.0;
                }
                if (ourKickoff && std::abs(a) >= 1 && ev.earlyOppClear > 40.0) score += 55.0;
                if (ev.earlyOppClear < -40.0) score -= 110.0;

                if (score > bestScore) {
                    bestScore = score;
                    kickVec = candVel;
                }
            }

            if (kickVec.len2() < 1e-6) {
                double outY = (ballPos.y >= H * 0.5) ? (H - 1000.0) : 1000.0;
                kickVec = (Vec2{W, outY} - ballPos).norm() * kMaxKick;
            }
        }

        Vec2 target = me.pos;
        double maxSpd = kMaxPlayerSpeed;
        bool brakeAtTarget = false;
        double brakeGain = 0.30;

        Vec2 savePoint{500.0, H * 0.5};
        if (dangerOwnGoal) {
            int bestT = std::max(1, bp.goalStep - 1);
            for (int t = 1; t <= bp.goalStep; ++t) {
                Vec2 c = own[gkIdx].pos + own[gkIdx].vel * vScale[t];
                double reach = aReach[t] + (own[gkIdx].cooldown <= t ? kKickRange : (kPlayerR + kBallR - 40.0));
                if ((bp.pos[t] - c).len() <= reach) {
                    bestT = t;
                    break;
                }
            }
            savePoint = {
                std::max(320.0, bp.pos[bestT].x + 60.0),
                std::max(gyMin + 120.0, std::min(gyMax - 120.0, bp.pos[bestT].y))
            };
        }

        bool canDisruptNow = canKickNow[SEAT] || (etaOwn[SEAT] <= minOppEta && etaOwn[SEAT] < 999) || (distBallOwn[SEAT] <= 600.0);
        bool oppKicksFirst = (minOppEta < etaOwn[SEAT]) && !canDisruptNow;
        Vec2 shooterPos = (minOppEta <= kPredSteps) ? bp.pos[minOppEta] : opp[firstOppIdx].pos;

        Vec2 ownGoal{0.0, H * 0.5};
        Vec2 toShooter = shooterPos - ownGoal;
        double distGoalShooter = toShooter.len();
        Vec2 dirShooter = (distGoalShooter > 1e-6) ? (toShooter / distGoalShooter) : Vec2{1.0, 0.0};
        double gkDepth = (own[gkIdx].pos - ownGoal).len();
        double screenDepth = std::min(std::max(1400.0, distGoalShooter - 650.0), gkDepth + 2400.0);
        screenDepth = std::max(gkDepth + 1500.0, screenDepth);
        if (distGoalShooter < gkDepth + 1500.0) {
            screenDepth = std::max(1100.0, distGoalShooter * 0.75);
        }
        Vec2 screenPoint = ownGoal + dirShooter * screenDepth;
        if (std::abs(shooterPos.y - H * 0.5) > 2000.0) {
            Vec2 centerGuard{std::min(screenPoint.x, own[gkIdx].pos.x + 2100.0), H * 0.5 + (shooterPos.y - H * 0.5) * 0.35};
            screenPoint = screenPoint * 0.7 + centerGuard * 0.3;
        }
        screenPoint.x = std::max(1800.0, std::min(4600.0, screenPoint.x));

        if (myRole == ROLE_GK) {
            if (dangerOwnGoal) {
                target = savePoint;
                brakeAtTarget = false;
            } else if (ballPos.x < 1700.0 && std::abs(ballPos.y - H * 0.5) < 1500.0 && etaOwn[SEAT] < etaOwn[chaserIdx]) {
                int tInt = std::min(kPredSteps, etaOwn[SEAT]);
                target = (tInt <= 1) ? (ballPos + ballVel) : bp.pos[tInt];
                brakeAtTarget = false;
            } else {
                double gkX = 650.0 + std::max(0.0, (ballPos.x - 2000.0) * (900.0 / 15000.0));
                if (style == STYLE_COUNTER || leadingLate) gkX = std::min(gkX, 1100.0);
                gkX = std::max(600.0, std::min(1600.0, gkX));

                Vec2 uTop = (Vec2{0.0, gyMin} - ballPos).norm();
                Vec2 uBot = (Vec2{0.0, gyMax} - ballPos).norm();
                Vec2 bis = (uTop + uBot).norm();
                double gkY = H * 0.5;
                if (bis.x < -1e-4) {
                    double s = (gkX - ballPos.x) / bis.x;
                    gkY = ballPos.y + s * bis.y;
                }
                gkY = std::max(gyMin + 140.0, std::min(gyMax - 140.0, gkY));
                target = {gkX, gkY};
                brakeAtTarget = true;
                if (oppAboutToKick && std::abs(me.pos.y - gkY) < 240.0) {
                    brakeGain = 0.18;
                }
            }
        } else if (myRole == ROLE_CHASER) {
            if (oppKickoff) {
                target = {W * 0.5 - 950.0, H * 0.5};
                brakeAtTarget = true;
            } else if (oppKicksFirst) {
                if (shooterPos.x > 6500.0) {
                    target = shooterPos + (ownGoal - shooterPos).norm() * 1400.0;
                } else {
                    target = screenPoint;
                }
                brakeAtTarget = ((target - me.pos).len() < 600.0);
            } else {
                int tInt = std::min(kPredSteps, etaOwn[SEAT]);
                target = (tInt <= 1) ? (ballPos + ballVel) : bp.pos[tInt];
                brakeAtTarget = false;
            }
        } else if (myRole == ROLE_MID) {
            if (canDisruptNow && (etaOwn[SEAT] <= 4 || distBallOwn[SEAT] <= 750.0)) {
                int tInt = std::min(kPredSteps, etaOwn[SEAT]);
                target = (tInt <= 1) ? (ballPos + ballVel) : bp.pos[tInt];
                brakeAtTarget = false;
            } else if (ourKickoffProtect > 0) {
                double tx = std::min(5000.0, std::max(2800.0, ballPos.x - 3500.0));
                double ty = 0.5 * (H * 0.5) + 0.5 * ballPos.y;
                target = {tx, ty};
                brakeAtTarget = true;
            } else if (oppKicksFirst || dangerOwnGoal) {
                target = screenPoint;
                brakeAtTarget = ((target - me.pos).len() < 700.0);
            } else if (!weHaveControl && (style == STYLE_PRESS || trailingLate) && ballPos.x < 12500.0) {
                Vec2 carrier = opp[nearestOppToBall].pos;
                target = carrier * 0.68 + Vec2{0.0, H * 0.5} * 0.32;
                target.x = std::max(2200.0, std::min(12500.0, target.x));
                brakeAtTarget = false;
            } else {
                double offset = 2200.0;
                if (style == STYLE_PRESS || trailingLate) offset = 1350.0;
                else if (style == STYLE_COUNTER || leadingLate) offset = 3200.0;
                else if (style == STYLE_POSSESSION && weHaveControl) offset = 1800.0;

                double tx = ballPos.x - offset;
                if ((style == STYLE_COUNTER && !weHaveControl) || leadingLate) {
                    tx = std::min(tx, 6400.0);
                }
                tx = std::max(2200.0, std::min(13000.0, tx));

                double ty = (ballPos.y < H * 0.5) ? std::min(H - 1200.0, ballPos.y + 1800.0) : std::max(1200.0, ballPos.y - 1800.0);
                ty = 0.65 * ty + 0.35 * (H * 0.5);
                target = {tx, ty};
                brakeAtTarget = true;
            }
        } else {
            double tx = ballPos.x + 2500.0;
            if (style == STYLE_POSSESSION) tx = ballPos.x + 2000.0;
            else if (style == STYLE_COUNTER) tx = std::max(ballPos.x + 3400.0, 9800.0);
            else if (style == STYLE_PRESS || trailingLate) tx = std::max(ballPos.x + 2400.0, 10200.0);
            tx = std::max(6000.0, std::min(W - 1250.0, tx));

            double ty = (ballPos.y < H * 0.5) ? (H * 0.5 + 2600.0) : (H * 0.5 - 2600.0);
            if (ballPos.x > 12500.0) {
                ty = (ballPos.y < H * 0.5) ? (gyMax - 250.0) : (gyMin + 250.0);
            }
            target = {tx, ty};
            brakeAtTarget = ((target - me.pos).len() < 800.0);
        }

        if (myRole != ROLE_CHASER && myRole != ROLE_GK && !dangerOwnGoal) {
            for (int i = 0; i < 4; ++i) {
                if (i == SEAT) continue;
                Vec2 diff = me.pos - own[i].pos;
                double d = diff.len();
                if (d > 1.0 && d < 850.0) {
                    target = target + diff.norm() * ((850.0 - d) * 1.2);
                }
            }
        }

        Vec2 accel = steerTo(me, target, maxSpd, W, H, brakeAtTarget, brakeGain);

        long long ax = std::llround(accel.x);
        long long ay = std::llround(accel.y);
        long long kx = std::llround(kickVec.x);
        long long ky = std::llround(kickVec.y);

        if (ax * ax + ay * ay > 1600) {
            Vec2 c = Vec2{static_cast<double>(ax), static_cast<double>(ay)}.clampLen(39.9);
            ax = std::llround(c.x);
            ay = std::llround(c.y);
        }
        if (kx * kx + ky * ky > 640000) {
            Vec2 c = Vec2{static_cast<double>(kx), static_cast<double>(ky)}.clampLen(799.9);
            kx = std::llround(c.x);
            ky = std::llround(c.y);
        }

        int msgOut = 200 + SEAT;
        std::cout << ax << ' ' << ay << ' ' << kx << ' ' << ky << ' ' << msgOut << '\n' << std::flush;
    }

    return 0;
}
