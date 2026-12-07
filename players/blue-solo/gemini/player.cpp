#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace {

constexpr double kPlayerR = 300.0;
constexpr double kBallR = 150.0;
constexpr double kKickRange = 500.0;
constexpr double kMaxAccel = 40.0;
constexpr double kMaxKick = 800.0;
constexpr double kMaxPlayerSpeed = 360.0;
constexpr double kCornerCut = 1000.0;
constexpr int kPredSteps = 45;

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

struct BallPred {
    std::array<Vec2, kPredSteps + 1> pos{};
    std::array<Vec2, kPredSteps + 1> vel{};
    int goalStep = -1;
    int goalSide = 0;
};

BallPred predictBall(Vec2 pos, Vec2 vel, double W, double H, double goalW) {
    BallPred res;
    res.pos[0] = pos;
    res.vel[0] = vel;
    double gyMin = (H - goalW) * 0.5;
    double gyMax = (H + goalW) * 0.5;
    double chamfer = kCornerCut + kBallR * 1.41421356;

    for (int t = 1; t <= kPredSteps; ++t) {
        pos = pos + vel;
        bool inGoalY = (pos.y >= gyMin && pos.y <= gyMax);
        if (inGoalY && res.goalSide == 0) {
            if (pos.x <= 0.0) {
                res.goalStep = t;
                res.goalSide = -1;
            } else if (pos.x >= W) {
                res.goalStep = t;
                res.goalSide = 1;
            }
        }
        if (!inGoalY) {
            if (pos.x < kBallR) {
                pos.x = kBallR + (kBallR - pos.x);
                vel.x = -vel.x;
            } else if (pos.x > W - kBallR) {
                pos.x = (W - kBallR) - (pos.x - (W - kBallR));
                vel.x = -vel.x;
            }
        }
        if (pos.y < kBallR) {
            pos.y = kBallR + (kBallR - pos.y);
            vel.y = -vel.y;
        } else if (pos.y > H - kBallR) {
            pos.y = (H - kBallR) - (pos.y - (H - kBallR));
            vel.y = -vel.y;
        }

        auto bounceCorner = [&](double cx, double cy, double sx, double sy) {
            double dx = (pos.x - cx) * sx;
            double dy = (pos.y - cy) * sy;
            if (dx + dy < chamfer) {
                double pen = (chamfer - (dx + dy)) * 0.5;
                pos.x += sx * pen;
                pos.y += sy * pen;
                double vn = vel.x * sx + vel.y * sy;
                if (vn < 0.0) {
                    vel.x -= sx * vn;
                    vel.y -= sy * vn;
                }
            }
        };
        bounceCorner(0.0, 0.0, 1.0, 1.0);
        bounceCorner(W, 0.0, -1.0, 1.0);
        bounceCorner(0.0, H, 1.0, -1.0);
        bounceCorner(W, H, -1.0, -1.0);

        vel.x = trunc97(vel.x);
        vel.y = trunc97(vel.y);
        res.pos[t] = pos;
        res.vel[t] = vel;
    }
    return res;
}

Vec2 steerTo(const Player& p, Vec2 target, double maxSpeed, double W, double H, bool brakeAtTarget) {
    target = clampToField(target, W, H, kPlayerR + 20.0);
    Vec2 d = target - p.pos;
    double dist = d.len();
    if (dist < 10.0) {
        return brakeAtTarget ? (p.vel * -1.0).clampLen(kMaxAccel) : Vec2{0.0, 0.0};
    }
    double desiredSpeed = maxSpeed;
    if (brakeAtTarget) {
        desiredSpeed = std::min(maxSpeed, dist * 0.30);
    }
    Vec2 vDes = d.norm() * desiredSpeed;
    return (vDes - p.vel).clampLen(kMaxAccel);
}

Vec2 interceptAccel(const Player& p, Vec2 targetPos, int steps, const std::array<double, kPredSteps + 1>& vScale, double W, double H) {
    targetPos = clampToField(targetPos, W, H, kPlayerR + 10.0);
    if (steps <= 1) {
        return ((targetPos - (p.pos + p.vel))).clampLen(kMaxAccel);
    }
    int idx = std::min(kPredSteps, steps);
    Vec2 drift = p.pos + p.vel * vScale[idx];
    Vec2 err = targetPos - drift;
    if (err.len() < 1e-6) {
        return (targetPos - p.pos).norm() * kMaxAccel;
    }
    return err.norm() * kMaxAccel;
}

struct KickEval {
    double clearance = -1e9;
    bool reachedTarget = false;
};

KickEval evalKickPath(Vec2 start, Vec2 vel, const std::array<Player, 4>& opps,
                      const std::array<double, kPredSteps + 1>& vScale,
                      const std::array<double, kPredSteps + 1>& aReach,
                      double W, double H, double gyMin, double gyMax,
                      bool checkGoal, Vec2 targetPoint, int maxSteps) {
    KickEval res;
    Vec2 b = start;
    Vec2 v = vel;
    double minClear = 1e9;
    for (int t = 1; t <= maxSteps; ++t) {
        b = b + v;
        if (checkGoal && b.x >= W) {
            if (b.y >= gyMin + 130.0 && b.y <= gyMax - 130.0) {
                res.reachedTarget = true;
            } else {
                minClear = std::min(minClear, -1200.0);
            }
            break;
        }
        if (b.y < kBallR || b.y > H - kBallR) {
            minClear = std::min(minClear, -1200.0);
            break;
        }
        if (!checkGoal && targetPoint.x > 0.0 && (b - targetPoint).dot(vel) > 0.0 && (b - targetPoint).len() < 360.0) {
            res.reachedTarget = true;
            break;
        }
        for (const auto& opp : opps) {
            Vec2 oppCenter = opp.pos + opp.vel * vScale[t];
            double reach = aReach[t] + (opp.cooldown <= t ? 480.0 : 450.0);
            double c = (b - oppCenter).len() - reach;
            if (c < minClear) minClear = c;
        }
        v.x = trunc97(v.x);
        v.y = trunc97(v.y);
    }
    res.clearance = minClear;
    return res;
}

bool isSafeFromOwnGoal(Vec2 start, Vec2 vel, double W, double H, double gyMin, double gyMax) {
    BallPred bp = predictBall(start, vel, W, H, gyMax - gyMin);
    if (bp.goalSide == -1 && bp.goalStep <= 30) return false;
    for (int t = 1; t <= 12; ++t) {
        if (bp.pos[t].x < 450.0 && bp.pos[t].y > gyMin - 300.0 && bp.pos[t].y < gyMax + 300.0) {
            return false;
        }
    }
    return true;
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

    std::string stepTag;
    while (std::cin >> stepTag) {
        int tStep = 0, ownScore = 0, oppScore = 0;
        Vec2 ballPos, ballVel;
        std::cin >> tStep >> ownScore >> oppScore >> ballPos.x >> ballPos.y >> ballVel.x >> ballVel.y;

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

        BallPred bp = predictBall(ballPos, ballVel, W, H, GOAL);

        std::array<int, 4> etaOwn{};
        std::array<int, 4> etaOpp{};
        std::array<double, 4> distBallOwn{};
        std::array<double, 4> distBallOpp{};
        int minOwnEta = kPredSteps + 10;
        int minOppEta = kPredSteps + 10;

        for (int i = 0; i < 4; ++i) {
            distBallOwn[i] = (own[i].pos - ballPos).len();
            etaOwn[i] = kPredSteps + 10;
            for (int t = 0; t <= kPredSteps; ++t) {
                if (t < own[i].cooldown) continue;
                Vec2 c = own[i].pos + own[i].vel * vScale[t];
                double reach = aReach[t] + (t == 0 ? kKickRange : 465.0);
                if ((bp.pos[t] - c).len() <= reach) {
                    etaOwn[i] = t;
                    break;
                }
            }
            minOwnEta = std::min(minOwnEta, etaOwn[i]);

            distBallOpp[i] = (opp[i].pos - ballPos).len();
            etaOpp[i] = kPredSteps + 10;
            for (int t = 0; t <= kPredSteps; ++t) {
                if (t < opp[i].cooldown) continue;
                Vec2 c = opp[i].pos + opp[i].vel * vScale[t];
                double reach = aReach[t] + (t == 0 ? kKickRange : 465.0);
                if ((bp.pos[t] - c).len() <= reach) {
                    etaOpp[i] = t;
                    break;
                }
            }
            minOppEta = std::min(minOppEta, etaOpp[i]);
        }

        bool weHaveControl = (minOwnEta <= minOppEta);

        // Single designated kicker to avoid simultaneous multi-kick cooldown waste
        int kickerIdx = -1;
        for (int i = 0; i < 4; ++i) {
            if (distBallOwn[i] <= kKickRange && own[i].cooldown == 0) {
                if (kickerIdx == -1 || distBallOwn[i] < distBallOwn[kickerIdx]) {
                    kickerIdx = i;
                }
            }
        }

        // Deterministic role assignment across all 4 seats
        std::array<Role, 4> roles{};
        std::array<bool, 4> used{};

        int chaserIdx = 0;
        for (int i = 1; i < 4; ++i) {
            if (etaOwn[i] < etaOwn[chaserIdx] ||
                (etaOwn[i] == etaOwn[chaserIdx] && distBallOwn[i] < distBallOwn[chaserIdx])) {
                chaserIdx = i;
            }
        }
        roles[chaserIdx] = ROLE_CHASER;
        used[chaserIdx] = true;

        int gkIdx = -1;
        double bestGkScore = 1e18;
        for (int i = 0; i < 4; ++i) {
            if (used[i]) continue;
            double sc = own[i].pos.x + 0.35 * std::abs(own[i].pos.y - H * 0.5);
            if (sc < bestGkScore) {
                bestGkScore = sc;
                gkIdx = i;
            }
        }
        roles[gkIdx] = ROLE_GK;
        used[gkIdx] = true;

        int remA = -1, remB = -1;
        for (int i = 0; i < 4; ++i) {
            if (!used[i]) {
                if (remA == -1) remA = i;
                else remB = i;
            }
        }
        if (own[remA].pos.x >= own[remB].pos.x) {
            roles[remA] = ROLE_ATTACK;
            roles[remB] = ROLE_MID;
        } else {
            roles[remB] = ROLE_ATTACK;
            roles[remA] = ROLE_MID;
        }

        const Player& me = own[SEAT];
        Role myRole = roles[SEAT];
        bool trailingLate = (ownScore < oppScore && tStep > 720);
        bool leadingLate = (ownScore > oppScore && tStep > 880);

        double minOppToBall = 1e18;
        double minOppToMe = 1e18;
        int nearestOppToBall = 0;
        for (int i = 0; i < 4; ++i) {
            if (distBallOpp[i] < minOppToBall) {
                minOppToBall = distBallOpp[i];
                nearestOppToBall = i;
            }
            minOppToMe = std::min(minOppToMe, (opp[i].pos - me.pos).len());
        }

        // ---------------- KICK DECISION ----------------
        Vec2 kickVec{0.0, 0.0};
        int kickIntent = 0;
        int passTargetSeat = 0;
        if (SEAT == kickerIdx) {
            double bestScore = -1e18;

            // A. Direct shot candidates
            if (ballPos.x > 6200.0) {
                for (int k = 0; k < 9; ++k) {
                    double gy = gyMin + 170.0 + k * ((GOAL - 340.0) / 8.0);
                    Vec2 goalTarget{W + 150.0, gy};
                    Vec2 dir = (goalTarget - ballPos).norm();
                    if (dir.x < 0.16) continue;
                    Vec2 candVel = dir * kMaxKick;
                    if ((goalTarget - ballPos).len() > 21000.0) continue;

                    KickEval ev = evalKickPath(ballPos, candVel, opp, vScale, aReach, W, H, gyMin, gyMax, true, Vec2{-1, -1}, 32);
                    if (!ev.reachedTarget) continue;

                    double minSegOpp = 1e18;
                    for (const auto& o : opp) {
                        minSegOpp = std::min(minSegOpp, distPointToSeg(o.pos, ballPos, goalTarget));
                    }

                    double score = (ballPos.x - 6200.0) * 0.015;
                    if (ev.clearance > 20.0) {
                        score += 600.0 + std::min(400.0, ev.clearance) * 0.10;
                    } else if (ev.clearance > -150.0) {
                        score += 180.0 + ev.clearance * 0.4;
                    } else {
                        score += std::max(-160.0, ev.clearance * 0.14);
                    }
                    score += std::min(900.0, minSegOpp) * 0.06;
                    if (ballPos.x > 13000.0) score += 90.0;

                    if (score > bestScore) {
                        bestScore = score;
                        kickVec = candVel;
                        kickIntent = 1;
                    }
                }
            }

            // B. Cross / Cutback from deep wide positions
            if (ballPos.x > 13800.0 && (ballPos.y < gyMin - 120.0 || ballPos.y > gyMax + 120.0)) {
                Vec2 boxCenter{W - 1600.0, H * 0.5};
                Vec2 candVel = (boxCenter - ballPos).norm() * 640.0;
                KickEval ev = evalKickPath(ballPos, candVel, opp, vScale, aReach, W, H, gyMin, gyMax, false, boxCenter, 15);
                double score = 115.0 + std::max(-90.0, ev.clearance * 0.12);
                if (score > bestScore) {
                    bestScore = score;
                    kickVec = candVel;
                    kickIntent = 2;
                }
            }

            // C. Pass to teammate candidates
            for (int i = 0; i < 4; ++i) {
                if (i == SEAT) continue;
                if (roles[i] == ROLE_GK && ballPos.x > 4500.0) continue;
                double rawDist = (own[i].pos - ballPos).len();
                if (rawDist < 900.0 || rawDist > 13500.0) continue;

                double speed = std::clamp(rawDist * 0.095 + 170.0, 380.0, 790.0);
                double estSteps = std::min(16.0, rawDist / speed);
                double fwdBias = (roles[i] == ROLE_ATTACK) ? 550.0 : 320.0;
                Vec2 lead = clampToField(own[i].pos + own[i].vel * (estSteps * 0.70) + Vec2{fwdBias, 0.0}, W, H, 420.0);
                double dPass = (lead - ballPos).len();
                if (dPass < 900.0) continue;

                Vec2 candVel = (lead - ballPos).norm() * speed;
                if (!isSafeFromOwnGoal(ballPos, candVel, W, H, gyMin, gyMax)) continue;

                double minSegOpp = 1e18;
                for (const auto& o : opp) {
                    minSegOpp = std::min(minSegOpp, distPointToSeg(o.pos, ballPos, lead));
                }
                if (minSegOpp < 470.0) continue;

                KickEval ev = evalKickPath(ballPos, candVel, opp, vScale, aReach, W, H, gyMin, gyMax, false, lead, static_cast<int>(estSteps) + 3);
                if (ev.clearance < -380.0) continue;

                double score = (lead.x - ballPos.x) * 0.016 + std::min(1500.0, minSegOpp) * 0.04 + std::max(-350.0, ev.clearance) * 0.08;
                if (own[i].cooldown > estSteps) score -= 45.0;
                if (style == STYLE_POSSESSION) score += 45.0;
                if (style == STYLE_COUNTER && lead.x > ballPos.x + 2500.0) score += 55.0;
                if (minOppToMe < 1350.0) score += 45.0;
                if (lead.x > 11000.0) score += 35.0;

                if (score > bestScore) {
                    bestScore = score;
                    kickVec = candVel;
                    kickIntent = 2;
                    passTargetSeat = i;
                }
            }

            // D. Dribble / Advance / Clearance
            Vec2 baseDir = (Vec2{W, H * 0.5} - ballPos).norm();
            double baseAngle = std::atan2(baseDir.y, baseDir.x);
            for (int a = -5; a <= 5; ++a) {
                double ang = baseAngle + a * 0.26;
                Vec2 dir{std::cos(ang), std::sin(ang)};
                if (dir.x < 0.05 && ballPos.x < 8000.0) continue;

                Vec2 probe = clampToField(ballPos + dir * 2000.0, W, H, 400.0);
                double minSegOpp = 1e18;
                for (const auto& o : opp) {
                    minSegOpp = std::min(minSegOpp, distPointToSeg(o.pos, ballPos, probe));
                }

                double kickSpd = 350.0;
                if (ballPos.x < 5500.0 && minOppToBall < 1800.0) {
                    kickSpd = 800.0;
                } else if (minSegOpp > 1250.0) {
                    double fwdVel = std::max(0.0, me.vel.dot(dir));
                    double spdAfter5 = std::min(360.0, fwdVel + 100.0);
                    kickSpd = std::clamp((spdAfter5 * 4.5 + 220.0) / 4.709, 250.0, 460.0);
                } else {
                    kickSpd = 680.0;
                }

                Vec2 candVel = dir * kickSpd;
                if (!isSafeFromOwnGoal(ballPos, candVel, W, H, gyMin, gyMax)) continue;

                double score = dir.x * 50.0 + std::min(1600.0, minSegOpp) * 0.045 - std::abs(a) * 4.0;
                if (ballPos.x < 5000.0 && minOppToBall < 1800.0) score += 60.0;
                if (score > bestScore) {
                    bestScore = score;
                    kickVec = candVel;
                    kickIntent = 3;
                }
            }
        }

        // ---------------- MOVEMENT TARGET ----------------
        Vec2 target = me.pos;
        double maxSpd = kMaxPlayerSpeed;
        bool brakeAtTarget = false;
        bool useIntercept = false;
        int interceptSteps = 1;

        bool dangerOwnGoal = (bp.goalSide == -1 && bp.goalStep <= 28);
        Vec2 savePoint{420.0, H * 0.5};
        if (dangerOwnGoal) {
            int s = std::max(1, bp.goalStep - 1);
            savePoint = {
                std::max(340.0, bp.pos[s].x + 80.0),
                std::max(gyMin + 120.0, std::min(gyMax - 120.0, bp.pos[s].y))
            };
        }

        if (myRole == ROLE_CHASER) {
            if (SEAT == kickerIdx && kickIntent != 0) {
                if (kickIntent == 3) {
                    target = ballPos + kickVec;
                } else {
                    target = ballPos + Vec2{400.0, 0.0};
                }
            } else {
                int tInt = std::min(kPredSteps, etaOwn[SEAT]);
                if (tInt <= 1) {
                    target = ballPos + ballVel;
                } else {
                    useIntercept = true;
                    interceptSteps = tInt;
                    target = bp.pos[tInt];
                }
            }
            brakeAtTarget = false;
        } else if (myRole == ROLE_GK) {
            if (dangerOwnGoal) {
                target = savePoint;
                brakeAtTarget = false;
            } else {
                double gkX = 520.0;
                if (style == STYLE_PRESS || trailingLate) {
                    gkX = 950.0 + std::max(0.0, (ballPos.x - 5000.0) * 0.16);
                } else if (style == STYLE_COUNTER || leadingLate) {
                    gkX = 460.0 + std::max(0.0, (ballPos.x - 7500.0) * 0.07);
                } else {
                    gkX = 540.0 + std::max(0.0, (ballPos.x - 6000.0) * 0.11);
                }
                gkX = std::min(gkX, 2700.0);

                Vec2 goalCenter{0.0, H * 0.5};
                Vec2 toBall = (ballPos - goalCenter);
                double gkY = H * 0.5;
                if (toBall.x > 10.0) {
                    gkY = H * 0.5 + (toBall.y / toBall.x) * gkX * 0.88;
                }
                gkY = std::clamp(gkY, gyMin + 120.0, gyMax - 120.0);
                target = {gkX, gkY};
                brakeAtTarget = true;
            }
        } else if (myRole == ROLE_MID) {
            if (dangerOwnGoal && (me.pos - savePoint).len() < 3200.0) {
                target = savePoint;
                brakeAtTarget = false;
            } else if (!weHaveControl && ballPos.x < 9200.0 && style != STYLE_PRESS && !trailingLate) {
                int oppT = std::min(10, minOppEta);
                Vec2 ballThreat = bp.pos[oppT];
                Vec2 goalCenter{0.0, H * 0.5};
                Vec2 toGoal = (goalCenter - ballThreat).norm();
                target = ballThreat + toGoal * 1900.0;
                target.x = std::clamp(target.x, 1600.0, 8800.0);
                target.y = std::clamp(target.y, 1200.0, H - 1200.0);
                brakeAtTarget = ((target - me.pos).len() < 500.0);
            } else if (!weHaveControl && (style == STYLE_PRESS || trailingLate) && ballPos.x < 12500.0) {
                Vec2 ballCarrier = opp[nearestOppToBall].pos;
                target = ballCarrier * 0.72 + Vec2{0.0, H * 0.5} * 0.28;
                target.x = std::clamp(target.x, 1800.0, 12500.0);
                brakeAtTarget = false;
            } else {
                double offset = 2200.0;
                if (style == STYLE_PRESS || trailingLate) offset = 1400.0;
                else if (style == STYLE_COUNTER || leadingLate) offset = 3400.0;
                else if (style == STYLE_POSSESSION && weHaveControl) offset = 1650.0;

                double tx = std::clamp(ballPos.x - offset, 2200.0, 13400.0);
                double ty = 0.60 * ballPos.y + 0.40 * (H * 0.5);
                if (weHaveControl && std::abs(ballPos.y - H * 0.5) < 1600.0) {
                    ty = (ballPos.y < H * 0.5) ? (H * 0.5 + 1850.0) : (H * 0.5 - 1850.0);
                }
                target = {tx, ty};
                brakeAtTarget = true;
            }
        } else {
            double tx = ballPos.x + 2600.0;
            if (style == STYLE_POSSESSION) tx = ballPos.x + 1900.0;
            else if (style == STYLE_COUNTER) tx = std::max(ballPos.x + 3600.0, 9800.0);
            else if (style == STYLE_PRESS || trailingLate) tx = std::max(ballPos.x + 2400.0, 10200.0);
            tx = std::clamp(tx, 6000.0, W - 1200.0);

            double ty = (ballPos.y < H * 0.5) ? (H * 0.5 + 2600.0) : (H * 0.5 - 2600.0);
            if (ballPos.x > 12500.0) {
                ty = (ballPos.y < H * 0.5) ? (gyMax - 250.0) : (gyMin + 250.0);
            }
            target = {tx, ty};
            brakeAtTarget = ((target - me.pos).len() < 750.0);
        }

        if (myRole != ROLE_CHASER && !dangerOwnGoal) {
            for (int i = 0; i < 4; ++i) {
                if (i == SEAT) continue;
                Vec2 diff = me.pos - own[i].pos;
                double d = diff.len();
                if (d > 1.0 && d < 850.0) {
                    target = target + diff.norm() * ((850.0 - d) * 1.25);
                }
            }
        }

        Vec2 accel = useIntercept
            ? interceptAccel(me, target, interceptSteps, vScale, W, H)
            : steerTo(me, target, maxSpd, W, H, brakeAtTarget);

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

        int msgOut = static_cast<int>(myRole) & 3;
        if (SEAT == kickerIdx) msgOut |= 4;
        msgOut |= (kickIntent & 3) << 3;
        msgOut |= (passTargetSeat & 3) << 5;
        if (me.pos.x > 8500.0 && minOppToMe > 1500.0) msgOut |= 128;

        std::cout << ax << ' ' << ay << ' ' << kx << ' ' << ky << ' ' << msgOut << '\n' << std::flush;
    }

    return 0;
}
