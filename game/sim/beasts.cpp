// 動物と魔物: 群れで歩く・食べる・逃げる・狩る・ふえる・街をおそう・巨大ボスの技
// 動く計算は並列、考える計算 (ほかの者に触れる) は番号順に 1 体ずつ
#include "game/sim/sim.h"

namespace gb::sim {
using art::Prop;

namespace {
constexpr int K(Beast b) { return (int)b; }
bool nocturnal(int k) {
    return k == K(Beast::Owl) || k == K(Beast::Hyena) || k == K(Beast::Fox) || k == K(Beast::Wolf) || (beastDef(k).flags & BF_UNDEAD);
}
bool fiery(int k) { return k == K(Beast::Imp) || k == K(Beast::Dragon) || k == K(Beast::Phoenix); }
f32 weight(int k) { return std::pow(beastDef(k).size, 1.2f); }
vec2 turn(vec2 v, f32 a) {
    const f32 c = std::cos(a), s = std::sin(a);
    return {v.x * c - v.y * s, v.x * s + v.y * c};
}

// 何をこわせるか: 0 なし 1 草木と畑 2 木の物 3 家と石 4 すべて
int breakRank(int k) {
    const BeastDef& d = beastDef(k);
    if (d.flags & BF_BOSS) return 4;
    if ((d.flags & BF_GENTLE) && (d.flags & BF_MONSTER)) return 0;
    if (d.flags & BF_MONSTER) return d.size >= 1.5f ? 3 : 2;
    switch ((Beast)k) {
        case Beast::Elephant:
        case Beast::Rhino:
        case Beast::Bear:
        case Beast::Monkey: return 2;
        case Beast::Boar:
        case Beast::Pig:
        case Beast::Deer:
        case Beast::Rabbit:
        case Beast::Goat:
        case Beast::Sheep:
        case Beast::Cow:
        case Beast::Crow:
        case Beast::Parrot: return 1;
        default: return 0;
    }
}
bool cropEater(int k) { return breakRank(k) >= 1 && !(beastDef(k).flags & BF_MONSTER) && k != K(Beast::Bear); }
}  // namespace

// ------------------------------------------------------------ 生まれる・傷つく・死ぬ
int Sim::spawnAnimal(int kind, vec2 at, f32 ageY, int owner) {
    if (kind < 0 || kind >= art::BEASTS || !w.in((int)at.x, (int)at.y)) return -1;
    int i;
    if (!freeA.empty()) {
        i = freeA.back();
        freeA.pop_back();
    } else {
        if (A.size() >= A.capacity()) return -1;
        i = (int)A.size();
        A.emplace_back();
    }
    const BeastDef& d = beastDef(kind);
    Animal& a = A[(size_t)i];
    a = {};
    a.kind = (u8)kind;
    a.uid = uidNext++;
    a.flags = PF_ALIVE;
    a.pos = a.prev = a.goal = at;
    a.owner = owner;
    a.born = month() - (d.flags & BF_BOSS ? 0 : (i32)(ageY * YM));
    a.hp = a.hpMax = (i16)tmin<int>(32000, d.hp);
    a.timer = (i16)rng.irange(2, 50);
    a.dir = (u8)rng.below(4);
    beasts++;
    if (owner < 0) kindN_[kind]++;
    if (d.flags & BF_BOSS) note(LK_BOSS, 4, at, -1, -1, cityNear(at, 120), -1, -1, kind);
    return i;
}

void Sim::damageAnimal(int i, f32 dmg, int byPerson, int byNation) {
    Animal& a = A[(size_t)i];
    if (!a.alive()) return;
    const BeastDef& d = beastDef(a.kind);
    if (a.flags & PF_GIFT) {
        if (beastStatus(a, ST_GUARD)) return;
        if (const Gift* g = gift(a.uid)) {
            dmg /= g->def;
            if (g->shield) dmg *= .5f;
            if (g->powers >> 13 & 1) dmg *= .4f;
        }  // 盾, 硬い殻
    }
    a.hp = (i16)tmax(-1, (int)a.hp - (int)tmax(1.f, dmg));
    if (dmg > 3) emit(Ev::Hit, a.pos, d.size * .5f);
    if (a.hp <= 0) {
        killAnimal(i, byPerson);
        return;
    }
    if (byPerson < 0 || !P[(size_t)byPerson].alive() || a.state == BS_POSSESS) return;
    if (a.state == BS_CHASE || a.state == BS_STRIKE) {
        if (a.tk != 0 && rng.chance(.5f)) {
            a.tk = 0;
            a.target = byPerson;
            a.run = 0;
        }
        return;
    }
    const bool mean = (!(d.flags & BF_GENTLE) && ((d.flags & (BF_MONSTER | BF_CARN)) || d.dmg >= 10)) || beastStatus(a, ST_BRAVE)
        || ((a.flags & PF_GIFT) && gift(a.uid) && gift(a.uid)->armed());
    if (!mean) {
        fleeFrom(i, P[(size_t)byPerson].pos);
        return;
    }
    chaseStart(i, 0, byPerson);
    if (d.flags & BF_HERD)
        nearAnimals(a.pos, 7, [&](int j) {
            Animal& q = A[(size_t)j];
            if (j != i && q.kind == a.kind && q.owner == a.owner && q.state <= BS_FLEE) chaseStart(j, 0, byPerson);
        });
    (void)byNation;
}

void Sim::killAnimal(int i, int byPerson) {
    Animal& a = A[(size_t)i];
    if (!a.alive()) return;
    const BeastDef& d = beastDef(a.kind);
    const int kind = a.kind;
    const vec2 at = a.pos;
    if ((kind == K(Beast::Phoenix) || beastPower(a, 12)) && !(a.flags & PF_REBORN)) {  // 一度だけよみがえる
        a.flags |= PF_REBORN;
        a.hp = (i16)(a.hpMax * 6 / 10);
        a.state = BS_IDLE;
        a.timer = 40;
        emit(Ev::Fire, at, 1.5f, 3);
        emit(Ev::Ring, at, .2f, 2, 0xffb040);
        return;
    }
    if ((a.flags & PF_GIFT) && a.hunger <= 11 && splitBeast(i)) return;  // 「分かれる」
    a.flags &= (u16)~PF_ALIVE;
    beasts--;
    if (a.owner < 0) kindN_[kind]--;
    emit(Ev::Death, at, .4f, d.size, 0xb0a898);
    const int t = w.clampAt((int)at.x, (int)at.y);
    if (d.size >= .85f && !(d.flags & (BF_AIR | BF_WATER | BF_UNDEAD)) && w.land(t) && !w.water(t) && !w.obj[(size_t)t] && !w.occ[(size_t)t]
        && !w.flags[(size_t)t] && rng.chance(.35f))
        remain(Rm::Bone, t % w.w, t / w.w, 1, 1, nullptr, false, -1);
    if (d.flags & BF_BOSS) {
        note(LK_BOSS_DEAD, 4, at, byPerson >= 0 ? P[(size_t)byPerson].nation : -1, -1, cityNear(at, 120), byPerson, -1, kind);
        emit(Ev::Firework, at, 6, 3);
        nearPeople(at, 30, [&](int j) {
            X[(size_t)j].renown = (u16)tmin(60000, X[(size_t)j].renown + 25);
            remember(j, Mem::Won, 60);
        });
    }
    if (byPerson >= 0 && P[(size_t)byPerson].alive()) {
        Person& p = P[(size_t)byPerson];
        PersonX& x = X[(size_t)byPerson];
        if (p.job == (u8)Job::Hunter && d.meat) p.carry = 1 + R_MEAT;
        if (d.flags & BF_MONSTER) {
            if (x.kills < 60000) x.kills++;
            x.renown = (u16)tmin(60000, x.renown + (d.flags & BF_BOSS ? 400 : 2 + (int)(d.size * 4)));
            if (d.size >= 1) remember(byPerson, Mem::Slew, d.flags & BF_BOSS ? 100 : 20);
            if (d.flags & BF_BOSS && rule(RU_HERO) != 2) crownHero(byPerson);
        }
    }
    Gift left;
    if (a.flags & PF_GIFT)
        if (const Gift* g = gift(a.uid)) left = *g;
    gifts.erase(a.uid);
    const u8 scale = a.scale;
    const i32 owner = a.owner;
    a.flags = 0;
    freeA.push_back(i);
    if (left.armed()) dropArms(at, left, cityNear(at, 30));
    if (kind == K(Beast::Slime) && scale > 32)
        for (int k = 0; k < 2; k++) {  // 分かれて増える
            const int q = spawnAnimal(kind, at + vec2{rng.range(-.8f, .8f), rng.range(-.6f, .6f)}, 1, owner);
            if (q < 0) break;
            Animal& b = A[(size_t)q];
            b.scale = (u8)(scale * 7 / 10);
            b.hp = b.hpMax = (i16)tmax(8, d.hp * b.scale / 100);
            b.timer = 12;
        }
}

int Sim::pickAnimal(vec2 at, f32 r) const {
    int best = -1;
    f32 bd = 1e9f;
    for (int i = 0; i < (int)A.size(); i++) {
        const Animal& a = A[(size_t)i];
        if (!a.alive()) continue;
        const f32 e = r + beastDef(a.kind).size * .5f, q = dist2(a.pos + vec2{0, beastDef(a.kind).size * .4f}, at);
        if (q < e * e && q < bd) {
            bd = q;
            best = i;
        }
    }
    return best;
}

// ------------------------------------------------------------ 動く (並列)
bool Sim::beastCan(const Animal& a, const BeastDef& d, vec2 q) const {
    const int x = (int)q.x, y = (int)q.y;
    if (q.x < 1 || q.y < 1 || x >= w.w - 1 || y >= w.h - 1) return false;
    if ((d.flags & BF_AIR) || beastPower(a, 0)) return true;
    const int t = w.at(x, y);
    const size_t k = (size_t)t;
    if ((d.flags & BF_WATER) && w.water(t)) return !(w.flags[k] & TF_ICE);
    if ((d.flags & BF_WATER) && !beastPower(a, 6)) return false;
    if (!fiery(a.kind) && ((w.flags[k] & TF_LAVA) || w.fire[k])) return false;
    const bool swims = (d.flags & BF_AMPHI) || a.kind == K(Beast::Hydra) || beastPower(a, 1), dig = beastPower(a, 6);  // 水中で息をする, 地中を進む
    if (d.flags & BF_BOSS) return swims || !w.deep(t);
    if (w.occ[k] && !dig) return false;
    return w.land(t) || (swims && w.water(t)) || (dig && !w.water(t) && !(w.flags[k] & TF_LAVA));
}

bool Sim::stepAnimal(int i) {  // 自分だけを動かす。次に考える番なら true
    Animal& a = A[(size_t)i];
    a.prev = a.pos;
    if (!a.alive()) return false;
    if (a.stun) {
        a.stun--;
        return false;
    }
    if (a.cool) a.cool--;
    if (a.timer > 0) a.timer--;
    if (a.state == BS_IDLE || a.state == BS_EAT || a.state == BS_STRIKE || a.state == BS_SLEEP) return a.timer <= 0;
    const BeastDef& d = beastDef(a.kind);
    if ((a.flags & PF_GIFT) && beastStatus(a, ST_SLEEP)) return false;
    f32 s =
        d.speed * gspd(a) * (a.state == BS_FLEE ? 1.12f : (a.state == BS_CHASE || a.state == BS_POSSESS ? 1.f : (a.state == BS_RAID ? .7f : .42f)));
    const int here = w.clampAt((int)a.pos.x, (int)a.pos.y);
    if (!(d.flags & (BF_AIR | BF_WATER | BF_AMPHI)) && w.water(here) && !beastPower(a, 0) && !beastPower(a, 1)) s *= .55f;
    const vec2 v = a.goal - a.pos;
    const f32 l = length(v);
    if (l <= s + .02f) {
        a.timer = 0;
        return true;
    }
    const vec2 u = v / l;
    vec2 q = a.pos + u * s;
    if (!beastCan(a, d, q)) {  // 左右によける
        const f32 side = a.uid & 1 ? 1.f : -1.f;
        q = a.pos + turn(u, side) * s;
        if (!beastCan(a, d, q)) {
            q = a.pos + turn(u, -side) * s;
            if (!beastCan(a, d, q)) {
                a.timer = 0;
                return true;
            }
        }
    }
    const vec2 m = q - a.pos;
    a.pos = q;
    a.anim++;
    a.dir = std::fabs(m.x) > std::fabs(m.y) * .8f ? (m.x > 0 ? 2 : 3) : (m.y > 0 ? 1 : 0);
    return a.timer <= 0;
}

void Sim::updateAnimals() {
    const int n = (int)A.size();
    if (!n) return;
    need_.resize((size_t)n);
    js->parallelFor(n, 1024, [&](int a, int b, int) {
        for (int i = a; i < b; i++) need_[(size_t)i] = stepAnimal(i);
    });
    for (int i = 0; i < n; i++)
        if (need_[(size_t)i] && A[(size_t)i].alive()) animalThink(i);
    for (int i = (int)(tick % MONTH); i < n; i += MONTH)
        if (A[(size_t)i].alive()) animalMonth(i);
    if (tick % MONTH == 60) wildMonth();
}

// ------------------------------------------------------------ まわりを見る
int Sim::cityNear(vec2 at, f32 r) const {
    int best = -1;
    f32 bd = r * r;
    for (size_t k = 0; k < C.size(); k++)
        if (C[k].alive) {
            const f32 d = dist2(at, {(f32)C[k].cx, (f32)C[k].cy});
            if (d < bd) {
                bd = d;
                best = (int)k;
            }
        }
    return best;
}
int Sim::buildNear(vec2 at, int r, int maxLv) const {  // いちばん近い建物。maxLv より丈夫な物は見ない
    const int x0 = (int)at.x, y0 = (int)at.y;
    int best = -1;
    f32 bd = 1e9f;
    for (int y = y0 - r; y <= y0 + r; y += 2)
        for (int x = x0 - r; x <= x0 + r; x += 2) {
            if (!w.in(x, y)) continue;
            const u32 o = w.occ[(size_t)w.at(x, y)];
            if (!o) continue;
            const Building& b = B[(size_t)o - 1];
            if (!b.type || b.lv() > maxLv) continue;
            const f32 d = dist2(at, b.mid());
            if (d < bd) {
                bd = d;
                best = (int)o - 1;
            }
        }
    return best;
}
int Sim::manNear(const Animal& a, f32 r) const {  // おそえる人。飼われた魔物は戦争の相手だけをねらう
    int best = -1;
    f32 bd = r * r;
    if ((a.flags & PF_GIFT) && a.owner < 0 && !(beastDef(a.kind).flags & BF_GENTLE))
        if (const Gift* g = gift(a.uid); g && g->view == 1) return -1;  // 守り神は人をおそわない
    const_cast<Sim*>(this)->nearPeople(a.pos, r, [&](int j) {
        const Person& p = P[(size_t)j];
        if (p.flags & PF_ABOARD) return;
        if (a.owner >= 0 && !atWar(a.owner, p.nation)) return;
        if ((p.flags & PF_GIFT) && (unseen(p) || status(p, ST_GUARD))) return;
        const f32 d = dist2(a.pos, p.pos);
        if (d < bd) {
            bd = d;
            best = j;
        }
    });
    return best;
}
int Sim::preyNear(int i, f32 r) const {
    const Animal& a = A[(size_t)i];
    const BeastDef& d = beastDef(a.kind);
    int best = -1;
    f32 bd = 1e9f;
    const_cast<Sim*>(this)->nearAnimals(a.pos, r, [&](int j) {
        const Animal& q = A[(size_t)j];
        if (j == i || q.kind == a.kind || (a.owner >= 0 && q.owner == a.owner)) return;
        const BeastDef& e = beastDef(q.kind);
        if ((e.flags & (BF_MONSTER | BF_BOSS)) || !e.meat || e.size > d.size * (d.flags & BF_HERD ? 1.8f : 1.35f)) return;
        if ((e.flags & BF_CARN) && e.size > d.size * .75f) return;
        if ((e.flags & BF_AIR) && !(d.flags & BF_AIR)) return;
        if (((e.flags & BF_WATER) != 0) != ((d.flags & BF_WATER) != 0) && !(d.flags & (BF_AMPHI | BF_AIR))) return;
        if (unseen(q) || beastStatus(q, ST_GUARD)) return;
        const f32 k = dist2(a.pos, q.pos) * ((e.flags & BF_GENTLE) ? 3.f : 1.f);
        if (k < bd) {
            bd = k;
            best = j;
        }
    });
    return best;
}

// ------------------------------------------------------------ 逃げる・追う・おそう
void Sim::fleeFrom(int i, vec2 from) {
    Animal& a = A[(size_t)i];
    if (a.state == BS_POSSESS || beastStatus(a, ST_BRAVE)) return;  // 勇気をもらった者は逃げない
    const BeastDef& d = beastDef(a.kind);
    vec2 u = normalize(a.pos - from + vec2{.01f, .02f});
    a.state = BS_FLEE;
    a.target = -1;
    a.timer = 26;
    for (int k = 0; k < 5; k++) {
        const vec2 g = a.pos + turn(u, (f32)((k + 1) / 2) * (k & 1 ? .7f : -.7f) + rng.range(-.25f, .25f)) * 9.f;
        if (beastCan(a, d, g)) {
            a.goal = g;
            return;
        }
    }
    a.goal = a.pos + u * 3.f;
}
void Sim::chaseStart(int i, int tk, int target) {
    Animal& a = A[(size_t)i];
    a.state = BS_CHASE;
    a.tk = (u8)tk;
    a.target = target;
    a.run = 0;
    a.timer = 1;
    a.goal = tk == 0 ? P[(size_t)target].pos : (tk == 1 ? A[(size_t)target].pos : B[(size_t)target].mid());
    if (tk == 1) {  // ねらわれた者と、その仲間が気づく
        const Animal& q = A[(size_t)target];
        const u8 kind = q.kind;
        const vec2 at = a.pos;
        if (!(beastDef(kind).flags & BF_MONSTER)) fleeFrom(target, at);
        if (beastDef(kind).flags & BF_HERD)
            nearAnimals(q.pos, 6, [&](int j) {
                if (j != i && A[(size_t)j].kind == kind && A[(size_t)j].state != BS_FLEE) fleeFrom(j, at);
            });
    }
}
void Sim::scare(int j, int beast) {  // おそわれた人は、戦うか逃げるかを決める
    Person& p = P[(size_t)j];
    if (!p.alive() || p.at >= 0 || p.act == (u8)Act::Fight || p.act == (u8)Act::Possessed) return;
    const bool arm = p.job == (u8)Job::Soldier || p.job == (u8)Job::Guard || p.job == (u8)Job::Hunter || (p.flags & PF_MILITIA),
               brave = p.adult() && (arm || axisOf(j, X_AGGR) > 30) && canWin(j, beast);
    if (brave) {
        stop(p);
        p.tk = 1;
        p.target = beast;
        p.act = (u8)Act::Fight;
        p.phase = 0;
        p.timer = 200;
        X[(size_t)j].why = W_BRAVE;
        return;
    }
    if (p.act == (u8)Act::Flee && p.pathI < p.pathN) return;
    stop(p);
    p.act = (u8)Act::Flee;
    p.phase = 1;
    p.timer = 12;
    X[(size_t)j].why = W_DANGER;
    p.goal = -1;
    const vec2 to = p.pos + normalize(p.pos - A[(size_t)beast].pos + vec2{.01f, 0}) * 11.f;
    if (passable(j, (int)to.x, (int)to.y)) go(j, to);
}

void Sim::beastShot(const Animal& a, vec2 to, Sk k, f32 dmg, f32 rad) {
    if (shots.size() > 3000) return;
    const f32 z = beastDef(a.kind).size * .6f + (beastDef(a.kind).flags & BF_AIR ? 1.4f : 0.f), v = k == Sk::Laser ? 5.f : .9f;
    const vec2 d = to - a.pos;
    const f32 T = tmax(.3f, length(d)) / v;
    Shot s;
    s.pos = {a.pos.x, a.pos.y, z};
    s.vel = {d.x / T, d.y / T, (.5f - z) / T};
    s.kind = (u8)k;
    s.dmg = dmg;
    s.nation = a.owner;
    s.life = T;
    s.rad = rad;
    shots.push_back(s);
}

void Sim::strike(int i, vec2 to) {
    Animal& a = A[(size_t)i];
    const BeastDef& d = beastDef(a.kind);
    const bool gun = d.flags & BF_SHOOT;
    const int t = a.target;
    f32 dm = (f32)d.dmg * (f32)a.scale / 64.f * rng.range(.75f, 1.25f);
    bool venom = false;
    if (a.flags & PF_GIFT)
        if (const Gift* g = gift(a.uid)) {
            dm = dm * g->atk + (g->all ? g->sum : (g->weapon.has() ? itemPower(E_WEAPON, g->weapon) : 0.f)) * 2;
            venom = g->powers >> 5 & 1;
        }  // 遠くへ届く武器は giftTick が自動で撃つ
    if (a.tk < 2) {  // 「毒の体」と「雷をまとう」: おそった側にも、おそわれた側にも効く
        const bool gifted = t >= 0 && ((a.tk == 0 ? P[(size_t)t].flags : A[(size_t)t].flags) & PF_GIFT);
        const Gift* g = gifted ? gift(a.tk == 0 ? P[(size_t)t].uid : A[(size_t)t].uid) : nullptr;
        if (g && (g->powers >> 5 & 1) && !beastStatus(a, ST_GUARD)) {
            a.stun = (u8)tmax<int>(a.stun, d.flags & BF_BOSS ? 6 : 24);
            a.hp = (i16)tmax(1, (int)a.hp - a.hpMax / 8 - 3);
            emit(Ev::Curse, a.pos, .5f, .8f, 0x90e060);
        }
        if (venom) {
            dm += 3;
            if (a.tk == 0) {
                if (!status(P[(size_t)t], ST_GUARD)) P[(size_t)t].stun = (u8)tmax<int>(P[(size_t)t].stun, 14);
            } else if (!beastStatus(A[(size_t)t], ST_GUARD))
                A[(size_t)t].stun = (u8)tmax<int>(A[(size_t)t].stun, beastDef(A[(size_t)t].kind).flags & BF_BOSS ? 4 : 18);
        }
    }
    a.cool = (u8)(gun ? 28 : 17);
    a.state = BS_STRIKE;
    a.timer = 6;
    a.dir = std::fabs(to.x - a.pos.x) > std::fabs(to.y - a.pos.y) ? (to.x > a.pos.x ? 2 : 3) : (to.y > a.pos.y ? 1 : 0);
    if (gun)
        beastShot(a, to,
            a.kind == K(Beast::Imp) ? Sk::Fireball : (a.kind == K(Beast::Lich) ? Sk::Ice : (a.kind == K(Beast::Seraph) ? Sk::Holy : Sk::Laser)), 0,
            0);
    if (a.tk == 0) {
        damage(t, dm * 12.f / (12.f + armorOf(t)), CA_BEAST);
        if (!P[(size_t)t].alive()) perf.slain[a.kind]++;
        if (P[(size_t)t].alive() && P[(size_t)t].at < 0) {
            scare(t, i);
            if (a.kind == K(Beast::Snake) && rng.chance(.25f)) infect(t, 2);
            return;
        }
        a.hunger = 0;
        a.state = BS_IDLE;
        a.timer = (i16)rng.irange(30, 70);
        a.target = -1;
        if (a.kind == K(Beast::Zombie) && rng.chance(.55f)) {
            const i32 own = a.owner;
            if (beasts < beastCap) spawnAnimal(K(Beast::Zombie), to, 0, own);
        }  // かまれると仲間になる
    } else if (a.tk == 1) {
        const bool meat = beastDef(A[(size_t)t].kind).meat > 0;
        damageAnimal(t, dm);
        if (A[(size_t)t].alive()) return;
        a.target = -1;
        const u8 kind = a.kind;
        const vec2 at = a.pos;
        auto eat = [&](Animal& q) {
            q.hunger = 0;
            q.state = BS_EAT;
            q.timer = (i16)rng.irange(60, 130);
            q.target = -1;
        };
        if (meat) {
            eat(a);
            if (d.flags & BF_HERD)
                nearAnimals(at, 7, [&](int j) {
                    if (A[(size_t)j].kind == kind) eat(A[(size_t)j]);
                });
        } else {
            a.state = BS_IDLE;
            a.timer = 20;
        }
    } else {
        const f32 k = d.flags & BF_BOSS ? 1500.f * rng.range(.8f, 1.2f) : dm * (breakRank(a.kind) >= 3 ? 1.6f : .8f);
        damageBuilding(t, k, fiery(a.kind), true, a.owner);
        if (a.owner < 0 && !(d.flags & BF_BOSS) && a.hunger && rng.chance(.3f)) a.hunger--;  // ひとしきりあばれると気がすむ
        if (!B[(size_t)t].type) {
            a.state = BS_IDLE;
            a.timer = 12;
            a.target = -1;
        }
    }
}

void Sim::chaseStep(int i) {
    Animal& a = A[(size_t)i];
    const BeastDef& d = beastDef(a.kind);
    vec2 tp;
    f32 rad = .3f;
    bool ok = false;
    const int t = a.target;
    if (a.tk == 0) {
        ok = t >= 0 && t < (int)P.size() && P[(size_t)t].alive() && P[(size_t)t].at < 0 && !(P[(size_t)t].flags & PF_ABOARD);
        if (ok) tp = P[(size_t)t].pos;
    } else if (a.tk == 1) {
        ok = t >= 0 && t < (int)A.size() && A[(size_t)t].alive();
        if (ok) {
            tp = A[(size_t)t].pos;
            rad = beastDef(A[(size_t)t].kind).size * .4f;
        }
    } else {
        ok = t >= 0 && t < (int)B.size() && B[(size_t)t].type;
        if (ok) {
            tp = B[(size_t)t].mid();
            rad = (f32)B[(size_t)t].size * .72f;
        }
    }
    const f32 reach = (d.flags & BF_SHOOT ? 7.f : .5f + d.size * .45f) + rad, d2 = ok ? dist2(tp, a.pos) : 1e9f;
    if (ok && a.tk == 0 && (P[(size_t)t].flags & PF_GIFT) && unseen(P[(size_t)t])) ok = false;
    if (ok && a.tk == 1 && (A[(size_t)t].flags & PF_GIFT) && unseen(A[(size_t)t])) ok = false;  // 見えなくなった
    if (!ok || d2 > 25 * 25 || ++a.run > (d.flags & BF_MONSTER ? 220 : 70)) {
        a.state = BS_IDLE;
        a.target = -1;
        a.timer = (i16)rng.irange(20, 60);
        return;
    }
    if (d2 > reach * reach) {
        a.state = BS_CHASE;
        a.goal = tp;
        a.timer = 4;
        if (a.tk == 1 && (a.run & 3) == 0 && !(beastDef(A[(size_t)t].kind).flags & BF_MONSTER) && A[(size_t)t].state != BS_CHASE
            && A[(size_t)t].state != BS_STRIKE)
            fleeFrom(t, a.pos);
        return;
    }
    if (a.cool) {
        a.state = BS_STRIKE;
        a.timer = (i16)tmax<int>(1, tmin<int>(a.cool, 5));
        return;
    }
    strike(i, tp);
}

// ------------------------------------------------------------ 考える
void Sim::wander(int i, vec2 mid, f32 r) {
    Animal& a = A[(size_t)i];
    const BeastDef& d = beastDef(a.kind);
    a.tk = 0;
    a.target = -1;
    for (int k = 0; k < 4; k++) {
        const vec2 g = mid + vec2{rng.range(-r, r), rng.range(-r, r)};
        if (!beastCan(a, d, g)) continue;
        if (!(d.flags & (BF_WATER | BF_AIR | BF_AMPHI)) && w.water(w.at((int)g.x, (int)g.y))) continue;
        a.goal = g;
        a.state = BS_WALK;
        a.timer = (i16)tmin(600.f, length(g - a.pos) / (d.speed * .42f) + 20);
        return;
    }
    a.state = BS_IDLE;
    a.timer = (i16)rng.irange(30, 90);
}

void Sim::breakTile(int i, int t) {  // 畑や低い木を食べる・木の小物をこわす
    const Animal& a = A[(size_t)i];
    const size_t k = (size_t)t;
    const u16 o = w.obj[k];
    if (!o) return;
    const int most = rule(RU_BEASTBREAK) == 2 ? 0 : (rule(RU_BEASTBREAK) == 1 ? 1 : 4);
    const int rank = tmin(most, breakRank(a.kind));
    if (!rank) return;
    if (isCrop(o)) {
        w.obj[k] = 0;
        w.markI(t, 2);
        emit(Ev::Harvest, a.pos, .3f, .5f, 0x9ab060);
        if (const int c = cityAt(t % w.w, t / w.w); c >= 0) C[(size_t)c].res[R_GRAIN] = tmax(0.f, C[(size_t)c].res[R_GRAIN] - .6f);
        return;
    }
    if (isTree(o)) {
        if (treeGrow(o) == 0 || rank >= 3) {
            w.obj[k] = 0;
            w.markI(t, 2);
            emit(Ev::Dust, a.pos, .3f, .6f);
        }
        return;
    }
    const Prop p = propOf(o);
    if (p == Prop::GrassTuft || p == Prop::TallGrass) {
        if (rng.chance(.3f)) {
            w.obj[k] = 0;
            w.markI(t, 2);
        }
        return;
    }
    if (p == Prop::BerryBushRipe) {
        w.obj[k] = objProp(Prop::BerryBush);
        w.markI(t, 2);
        return;
    }
    if (rank < 2) return;
    switch (p) {
        case Prop::Crate:
        case Prop::Barrel:
        case Prop::HayBale:
        case Prop::Scarecrow:
        case Prop::Bench:
        case Prop::Stall:
        case Prop::Cart:
        case Prop::Signpost:
        case Prop::Banner:
        case Prop::Woodpile:
        case Prop::Laundry:
        case Prop::CampTent:
        case Prop::Dummy:
            w.obj[k] = 0;
            w.markI(t, 2);
            emit(Ev::Crumble, a.pos, .4f, .5f);
            break;
        default: break;
    }
}

void Sim::tameThink(int i) {  // ふつうの動物
    Animal& a = A[(size_t)i];
    const BeastDef& d = beastDef(a.kind);
    const bool hunts = (d.flags & BF_CARN) && !(d.flags & BF_GENTLE), dark = dayF() < .2f || dayF() > .84f;
    if (a.state == BS_WALK && a.tk == 3 && a.target >= 0) {  // ねらった畑に着いた
        const int t = a.target;
        a.target = -1;
        a.tk = 0;
        if (dist2(a.pos, {(f32)(t % w.w) + .5f, (f32)(t / w.w) + .5f}) < 2.f) {
            breakTile(i, t);
            a.state = BS_EAT;
            a.timer = (i16)rng.irange(40, 90);
            return;
        }
    }
    if (hunts && a.hunger >= 4 && rule(RU_PREY) == 0) {
        const int q = preyNear(i, 14);
        if (q >= 0) {
            const u8 kind = a.kind;
            chaseStart(i, 1, q);
            if (d.flags & BF_HERD)
                nearAnimals(a.pos, 9, [&](int j) {
                    Animal& m = A[(size_t)j];
                    if (j != i && m.kind == kind && m.state <= BS_EAT && m.hunger) chaseStart(j, 1, q);
                });
            return;
        }
        if (a.hunger >= 8 && d.dmg >= 12 && !(d.flags & BF_AIR))
            if (const int m = manNear(a, 7); m >= 0 && cityAt((int)P[(size_t)m].pos.x, (int)P[(size_t)m].pos.y) < 0) {
                chaseStart(i, 0, m);
                return;
            }  // とても空腹なら、街の外の人をねらう
        wander(i, a.pos, 16);
        return;  // 獲物をさがして遠くへ
    }
    if ((d.flags & BF_GENTLE) && (d.flags & BF_CARN)) {  // イヌとネコは人について行く
        if (const int m = manNear(a, 9); m >= 0 && rng.chance(.7f)) {
            a.state = BS_FOLLOW;
            a.goal = P[(size_t)m].pos + vec2{rng.range(-1.2f, 1.2f), rng.range(-1, 1)};
            a.timer = 24;
            if (a.kind == K(Beast::Dog))
                nearAnimals(a.pos, 7, [&](int j) {
                    const int f = A[(size_t)j].kind;
                    if ((f == K(Beast::Boar) || f == K(Beast::Deer) || f == K(Beast::Rabbit)) && A[(size_t)j].owner < 0
                        && A[(size_t)j].state != BS_FLEE)
                        fleeFrom(j, a.pos);
                });
            return;
        }
    }
    if (a.kind == K(Beast::Unicorn) || a.kind == K(Beast::Kirin))
        nearPeople(a.pos, 6, [&](int j) {
            Person& p = P[(size_t)j];
            if (p.hp < p.hpMax) {
                p.hp = (i16)tmin<int>(p.hpMax, p.hp + 8);
                emit(Ev::Heal, p.pos, .8f, .5f);
            }
            p.mood = (u8)tmin(255, p.mood + 4);
        });
    if (dark != nocturnal(a.kind) && rng.chance(.8f)) {
        a.state = BS_IDLE;
        a.timer = (i16)rng.irange(90, 200);
        return;
    }  // 寝る時間
    if (cropEater(a.kind) && a.owner < 0 && rule(RU_BEASTBREAK) != 2 && rng.chance(a.hunger ? .5f : .08f))
        for (int k = 0; k < 10; k++) {
            const int x = (int)a.pos.x + rng.irange(-7, 7), y = (int)a.pos.y + rng.irange(-7, 7);
            if (!w.in(x, y)) continue;
            const int t = w.at(x, y);
            if (!isCrop(w.obj[(size_t)t])) continue;
            bool guard = false;
            for (int e = 0; e < 25 && !guard; e++) {
                const int X = x + e % 5 - 2, Y = y + e / 5 - 2;
                guard = w.in(X, Y) && w.obj[(size_t)w.at(X, Y)] == objProp(Prop::Scarecrow);
            }
            if (guard) {
                wander(i, a.pos + normalize(a.pos - vec2{(f32)x, (f32)y} + vec2{.01f, 0}) * 8.f, 4);
                return;
            }  // かかしがこわい
            a.goal = {(f32)x + .5f, (f32)y + .5f};
            a.state = BS_WALK;
            a.tk = 3;
            a.target = t;
            a.timer = 200;
            return;
        }
    if (a.owner >= 0) {
        const int c = cityNear(a.pos, 70);
        if (c >= 0 && dist2(a.pos, {(f32)C[(size_t)c].cx, (f32)C[(size_t)c].cy}) > sq(14.f + (f32)C[(size_t)c].size * 5.f)) {
            wander(i, a.pos + normalize(vec2{(f32)C[(size_t)c].cx, (f32)C[(size_t)c].cy} - a.pos) * 7.f, 3);
            return;
        }
    }  // 家畜は街からはなれない
    const f32 q = rng.f();
    if (q < .45f) {
        a.state = d.flags & BF_HERB && !(d.flags & (BF_WATER | BF_AIR)) ? BS_EAT : BS_IDLE;
        a.timer = (i16)rng.irange(50, 130);
        if (a.state == BS_EAT && rng.chance(.15f)) breakTile(i, w.clampAt((int)a.pos.x, (int)a.pos.y));
        return;
    }
    vec2 mid = a.pos;
    const f32 r = d.flags & BF_AIR ? 13.f : (d.flags & BF_WATER ? 9.f : 5.f + d.size);
    if (d.flags & BF_HERD && q < .8f) {
        vec2 s{0, 0};
        int n = 0;
        nearAnimals(a.pos, 10, [&](int j) {
            if (A[(size_t)j].kind == a.kind) {
                s += A[(size_t)j].pos;
                n++;
            }
        });
        if (n > 1) mid = s / (f32)n;
    }  // 仲間の方へ
    wander(i, mid, r);
}

void Sim::monsterThink(int i) {
    Animal& a = A[(size_t)i];
    const BeastDef& d = beastDef(a.kind);
    if (d.flags & BF_GENTLE) {  // 精霊の灯は人をいやし、光の守護者は魔物だけを討つ
        if (d.dmg >= 20) {
            int best = -1;
            f32 bd = 18 * 18;
            nearAnimals(a.pos, 18, [&](int j) {
                if (!hostile(A[(size_t)j], -1)) return;
                const f32 q = dist2(a.pos, A[(size_t)j].pos);
                if (q < bd) {
                    bd = q;
                    best = j;
                }
            });
            if (best >= 0) {
                chaseStart(i, 1, best);
                return;
            }
        }
        nearPeople(a.pos, 5, [&](int j) {
            Person& p = P[(size_t)j];
            p.hp = (i16)tmin<int>(p.hpMax, p.hp + 4);
            p.mood = (u8)tmin(255, p.mood + 2);
        });
        wander(i, a.pos, 12);
        return;
    }
    if (a.kind == K(Beast::Lich) && a.owner < 0 && rng.chance(.12f)) {  // 死者を起こす
        int n = 0;
        nearAnimals(a.pos, 12, [&](int j) {
            if (beastDef(A[(size_t)j].kind).flags & BF_UNDEAD) n++;
        });
        if (n < 7 && beasts < beastCap && foes_ < w.w * w.h / 9000) {
            spawnAnimal(K(Beast::Skeleton), a.pos + vec2{rng.range(-2, 2), rng.range(-1.5f, 1.5f)}, 0, a.owner);
            emit(Ev::Curse, a.pos, 1, 1.2f);
        }
    }
    const f32 aggr = AGE_DEF[(int)age].aggr,
              sight = (d.flags & BF_SHOOT ? 9.f : 7.f) * (a.kind == K(Beast::Golem) || a.kind == K(Beast::IceGolem) ? .6f : 1.f);
    const bool raid = a.state == BS_RAID || a.owner >= 0, dark = dayF() < .2f || dayF() > .84f;
    int m = raid || a.hunger >= 5 ? manNear(a, sight * tmin(1.3f, aggr)) : -1;  // 1 人おそうと、しばらくは満ち足りている
    if (m >= 0 && !raid && !dark && cityAt((int)P[(size_t)m].pos.x, (int)P[(size_t)m].pos.y) >= 0) m = -1;      // 昼は街に近づかない
    if (m >= 0 && a.kind == K(Beast::Treant) && P[(size_t)m].act != (u8)Act::Chop && !rng.chance(.1f)) m = -1;  // 古木は木を切る人だけを追う
    if (m >= 0) {
        chaseStart(i, 0, m);
        return;
    }
    if ((d.flags & BF_CARN) && a.hunger >= 2 && rule(RU_PREY) == 0)
        if (const int q = preyNear(i, 9); q >= 0) {
            chaseStart(i, 1, q);
            return;
        }
    const int rank = tmin(breakRank(a.kind), rule(RU_BEASTBREAK) == 2 ? 0 : (rule(RU_BEASTBREAK) == 1 ? 1 : 4)),
              here = cityAt((int)a.pos.x, (int)a.pos.y);
    const bool foe = here >= 0 && (a.owner < 0 || atWar(a.owner, C[(size_t)here].nation));
    if (foe && rule(RU_RAID) == 0) {
        if (rank)
            for (int k = 0; k < 5; k++) breakTile(i, w.clampAt((int)a.pos.x + rng.irange(-2, 2), (int)a.pos.y + rng.irange(-2, 2)));
        if (rank >= 3 && (a.owner >= 0 || a.hunger >= 4))
            if (const int b = buildNear(a.pos, 7, 99); b >= 0) {
                chaseStart(i, 2, b);
                return;
            }  // 家をこわすのは大きな魔物だけ。小さな魔物は畑と木の物まで
        if (a.state == BS_RAID && dist2(a.pos, {(f32)C[(size_t)here].cx, (f32)C[(size_t)here].cy}) > 36) {
            a.timer = 24;
            a.goal = vec2{(f32)C[(size_t)here].cx, (f32)C[(size_t)here].cy} + vec2{rng.range(-5, 5), rng.range(-5, 5)};
            return;
        }
    }
    if (a.state == BS_RAID && a.run >= 40 && a.owner < 0) {
        a.hunger = 0;
        a.state = BS_IDLE;
    }  // ひとしきりあばれると帰る
    if (rule(RU_RAID) == 0 && (a.state == BS_RAID ? a.run < 60 : (a.owner >= 0 || a.hunger >= 9) && rng.chance(.02f * aggr))) {  // 近くの街へ向かう
        const int c = cityNear(a.pos, a.state == BS_RAID ? 110.f : 70.f);
        if (c >= 0
            && (a.owner < 0 ? a.state == BS_RAID || d.size < 1.5f || C[(size_t)c].level >= 3
                            : atWar(a.owner, C[(size_t)c].nation))) {  // 大きな魔物は、生まれたばかりの村をねらわない
            const vec2 to{(f32)C[(size_t)c].cx, (f32)C[(size_t)c].cy};
            const u8 kind = a.kind;
            if (a.state != BS_RAID) a.run = 0;
            a.run++;
            a.state = BS_RAID;
            a.goal = to;
            a.timer = 40;
            int n = 1;
            nearAnimals(a.pos, 12, [&](int j) {
                Animal& q = A[(size_t)j];
                if (j != i && q.kind == kind && q.state <= BS_EAT) {
                    q.state = BS_RAID;
                    q.goal = to;
                    q.timer = 40;
                    q.run = 1;
                    n++;
                }
            });
            if (a.run == 1 && n >= 4) {
                bool told = false;
                for (size_t k = log.rec.size(); k-- > 0 && log.rec.size() - k < 300;) {
                    const LogRec& r = log.rec[k];
                    if (r.kind == LK_RAID && month() - r.month < 24 && sq(r.x - (int)to.x) + sq(r.y - (int)to.y) < 9) {
                        told = true;
                        break;
                    }
                }
                if (!told) note(LK_RAID, 2, to, C[(size_t)c].nation, -1, c, -1, -1, kind);
            }
            return;
        }
    }
    if (here >= 0 && a.owner < 0 && !dark) {
        const City& c = C[(size_t)here];
        wander(i, a.pos + normalize(a.pos - vec2{(f32)c.cx, (f32)c.cy} + vec2{.01f, 0}) * 10.f, 4);
        return;
    }  // 朝になると街をはなれる
    if (rng.chance(.4f)) {
        a.state = BS_IDLE;
        a.timer = (i16)rng.irange(40, 120);
        return;
    }
    wander(i, a.pos, 9);
}

// ------------------------------------------------------------ 巨大ボス。1 年半あばれて 10 年眠る
void Sim::bossTrick(int i, vec2 to) {
    Animal& a = A[(size_t)i];
    const vec2 u = normalize(to - a.pos + vec2{.01f, 0});
    switch ((Beast)a.kind) {
        case Beast::Dragon:
            for (int k = 0; k < 7; k++) beastShot(a, a.pos + turn(u, rng.range(-.35f, .35f)) * rng.range(5, 12), Sk::Fireball, 120, 1.6f);
            break;
        case Beast::Kraken:
            hazard(Hz::Tsunami, a.pos, 40, 7, .5f, u * .25f);
            emit(Ev::Splash, a.pos, 1, 4);
            break;
        case Beast::Phoenix:
            for (int k = 0; k < 9; k++) {
                const vec2 q = a.pos + vec2{rng.range(-7, 7), rng.range(-5, 5)};
                ignite(w.clampAt((int)q.x, (int)q.y), 40);
                emit(Ev::Fire, q, .4f, 1);
            }
            break;
        case Beast::Colossus: hazard(Hz::Quake, a.pos, 50, 11, .5f); break;
        case Beast::Hydra:
            hazard(Hz::Acid, to, 160, 5, .6f);
            a.hp = (i16)tmin<int>(a.hpMax, a.hp + a.hpMax / 40);
            break;
        default: break;
    }
}
void Sim::bossThink(int i) {
    Animal& a = A[(size_t)i];
    const BeastDef& d = beastDef(a.kind);
    constexpr int WAKE = 18, REST = 120;
    const int age0 = (month() - a.born) % (WAKE + REST);
    if (age0 >= WAKE && a.owner < 0) {
        if (a.state != BS_SLEEP) noteW(LK_CUSTOM, 3, a.pos, -1, cityNear(a.pos, 120), std::string("巨大な") + d.name + "が深い眠りについた");
        a.state = BS_SLEEP;
        a.timer = 200;
        a.target = -1;
        a.hp = (i16)tmin<int>(a.hpMax, a.hp + a.hpMax / 60 + 1);
        return;
    }
    if (a.state == BS_SLEEP) {
        a.state = BS_IDLE;
        note(LK_BOSS, 4, a.pos, -1, -1, cityNear(a.pos, 120), -1, -1, a.kind);
    }
    f32 mighty = 1;
    if (a.flags & PF_GIFT)
        if (const Gift* g = gift(a.uid)) {
            if (on(*g, ST_SLEEP)) {
                a.timer = 60;
                return;
            }
            mighty = g->atk * (1.f + (g->all ? g->sum : (g->weapon.has() ? itemPower(E_WEAPON, g->weapon) : 0.f)) * .01f);
        }
    a.timer = 8;
    const f32 r = d.size * .5f + 1.6f;
    const vec2 front = a.pos;
    vec2 to = a.goal;
    bool hit = false;
    if (!a.cool) {  // まわりをまとめてなぎはらう
        nearPeople(front, r + 1.4f, [&](int j) {
            if (a.owner >= 0 && !atWar(a.owner, P[(size_t)j].nation)) return;
            to = P[(size_t)j].pos;
            hit = true;
            damage(j, (f32)d.dmg * mighty * rng.range(.6f, 1.2f) * 12.f / (12.f + armorOf(j)), CA_BEAST);
            if (P[(size_t)j].alive()) scare(j, i);
        });
        nearAnimals(front, r + .6f, [&](int j) {
            if (j != i && !(beastDef(A[(size_t)j].kind).flags & BF_BOSS)) damageAnimal(j, (f32)d.dmg * mighty);
        });
        int done[4] = {-1, -1, -1, -1}, n = 0;
        const int most = rule(RU_RAID) == 0 && rule(RU_BEASTBREAK) == 0 ? 4 : 0;
        for (int g = 0; g < 14 && n < most; g++) {
            const vec2 q = front + vec2{rng.range(-r, r), rng.range(-r * .7f, r * .7f)};
            if (!w.in((int)q.x, (int)q.y)) continue;
            const u32 o = w.occ[(size_t)w.at((int)q.x, (int)q.y)];
            if (!o) continue;
            const int b = (int)o - 1;
            if (std::find(done, done + n, b) != done + n || (a.owner >= 0 && !atWar(a.owner, C[(size_t)B[(size_t)b].city].nation))) continue;
            done[n++] = b;
            to = B[(size_t)b].mid();
            hit = true;
        }
        for (int k = 0; k < n; k++)
            if (B[(size_t)done[k]].type) damageBuilding(done[k], 1500.f * tmin(4.f, mighty) * rng.range(.8f, 1.2f), fiery(a.kind), true, a.owner);
        if (!(d.flags & BF_WATER))
            for (int g = 0; g < 6; g++) {
                const int t = w.clampAt((int)(front.x + rng.range(-r, r)), (int)(front.y + rng.range(-r, r) * .6f));
                if (!w.occ[(size_t)t]) breakTile(i, t);
            }
        if (hit) {
            a.cool = 34;
            a.state = BS_STRIKE;
            a.timer = 14;
            a.dir = std::fabs(to.x - a.pos.x) > std::fabs(to.y - a.pos.y) ? (to.x > a.pos.x ? 2 : 3) : (to.y > a.pos.y ? 1 : 0);
            emit(Ev::Dust, front, .2f, 2.4f);
        }
    }
    if (((u32)tick / 8 + a.uid) % 40 == 0) {
        int c = cityNear(a.pos, 40);
        if (c >= 0 || hit) bossTrick(i, hit || c < 0 ? to : vec2{(f32)C[(size_t)c].cx, (f32)C[(size_t)c].cy});
    }
    if (hit) return;
    if (a.state != BS_RAID || dist2(a.pos, a.goal) < 25 || a.run++ > 200) {  // 次にねらう場所
        a.run = 0;
        a.state = BS_RAID;
        const int c = rule(RU_RAID) == 0 && !C.empty() ? cityNear(a.pos + vec2{rng.range(-60, 60), rng.range(-60, 60)}, 260) : -1;
        vec2 g = c >= 0 ? vec2{(f32)C[(size_t)c].cx, (f32)C[(size_t)c].cy} + vec2{rng.range(-9, 9), rng.range(-9, 9)}
                        : a.pos + vec2{rng.range(-30, 30), rng.range(-30, 30)};
        if (d.flags & BF_WATER) {
            const ivec2 s = shoreNear(g, 40, false);
            g = s.x >= 0 ? vec2{(f32)s.x + .5f, (f32)s.y + .5f} : a.pos + vec2{rng.range(-25, 25), rng.range(-25, 25)};
        }
        a.goal = g;
    }
}

void Sim::animalThink(int i) {
    Animal& a = A[(size_t)i];
    const BeastDef& d = beastDef(a.kind);
    if (a.flags & PF_GIFT)
        if (const Gift* g = gift(a.uid)) {
            if (on(*g, ST_SLEEP)) {
                a.state = BS_IDLE;
                a.timer = 60;
                return;
            }
            if (g->powers >> 11 & 1) a.hp = (i16)tmin<int>(a.hpMax, a.hp + a.hpMax / 12 + 1);
            if (on(*g, ST_FEAR) && a.state != BS_POSSESS && !(d.flags & BF_BOSS)) {  // 恐れ: 近くの人や動物から逃げる
                f32 bd = 49;
                vec2 from;
                bool any = false;
                nearPeople(a.pos, 7, [&](int j) {
                    const f32 q = dist2(P[(size_t)j].pos, a.pos);
                    if (q < bd) {
                        bd = q;
                        from = P[(size_t)j].pos;
                        any = true;
                    }
                });
                nearAnimals(a.pos, 7, [&](int j) {
                    const f32 q = dist2(A[(size_t)j].pos, a.pos);
                    if (j != i && A[(size_t)j].kind != a.kind && q < bd) {
                        bd = q;
                        from = A[(size_t)j].pos;
                        any = true;
                    }
                });
                if (any) {
                    fleeFrom(i, from);
                    return;
                }
                if (a.state == BS_CHASE || a.state == BS_STRIKE || a.state == BS_RAID) {
                    a.state = BS_IDLE;
                    a.target = -1;
                    a.timer = 20;
                    return;
                }
            } else if ((g->armed() || on(*g, ST_BRAVE) || g->view == 1) && a.state <= BS_EAT
                && !(d.flags & BF_BOSS)) {  // 武器や勇気をもらった者と守り神は、敵に立ち向かう
                int best = -1, tk = 1;
                f32 bd = 90;
                if (g->view != 2 && !((d.flags & BF_MONSTER) && a.owner < 0 && g->view != 1))
                    nearAnimals(a.pos, 9.5f, [&](int j) {
                        if (j == i || !hostile(A[(size_t)j], a.owner) || unseen(A[(size_t)j]) || (beastDef(A[(size_t)j].kind).flags & BF_BOSS))
                            return;
                        const f32 q = dist2(A[(size_t)j].pos, a.pos);
                        if (q < bd) {
                            bd = q;
                            best = j;
                        }
                    });
                if (a.owner >= 0)
                    nearPeople(a.pos, 9.5f, [&](int j) {
                        const Person& p = P[(size_t)j];
                        if (!atWar(a.owner, p.nation) || (p.flags & PF_ABOARD) || unseen(p) || (p.job != (u8)Job::Soldier && p.act != (u8)Act::Fight))
                            return;
                        const f32 q = dist2(p.pos, a.pos);
                        if (q < bd) {
                            bd = q;
                            best = j;
                            tk = 0;
                        }
                    });
                if (best >= 0) {
                    chaseStart(i, tk, best);
                    return;
                }
            }
        }
    if (a.state == BS_POSSESS) {
        a.timer = 4;
        return;
    }
    if (!(d.flags & BF_BOSS) && !beastCan(a, d, a.pos)) {  // 埋まった・おぼれた・打ち上げられた
        const int t = w.clampAt((int)a.pos.x, (int)a.pos.y);
        const bool burn = w.flags[(size_t)t] & TF_LAVA || w.fire[(size_t)t];
        a.hp = (i16)(a.hp - (burn ? a.hpMax / 4 + 1 : (w.occ[(size_t)t] ? 0 : a.hpMax / 14 + 1)));
        if (a.hp <= 0) {
            killAnimal(i);
            return;
        }
        const ivec2 s = shoreNear(a.pos, 12, !(d.flags & BF_WATER));
        vec2 g = s.x >= 0 ? vec2{(f32)s.x + .5f, (f32)s.y + .5f} : a.pos + vec2{rng.range(-4, 4), rng.range(-4, 4)};
        const f32 step = tmin(1.2f, length(g - a.pos));
        a.pos += normalize(g - a.pos + vec2{.001f, 0}) * step;
        a.state = BS_IDLE;
        a.timer = 6;
        return;
    }
    if (a.state == BS_CHASE || a.state == BS_STRIKE)
        if (!(d.flags & BF_BOSS)) {
            chaseStep(i);
            return;
        }
    if (d.flags & BF_BOSS)
        bossThink(i);
    else if (d.flags & BF_MONSTER)
        monsterThink(i);
    else
        tameThink(i);
}

// ------------------------------------------------------------ 月に 1 回: 年を取る・ふえる・飢える
void Sim::animalMonth(int i) {
    Animal& a = A[(size_t)i];
    const BeastDef& d = beastDef(a.kind);
    if (d.flags & BF_BOSS) return;
    if (a.owner >= 0 && !N[(size_t)a.owner].alive) a.owner = -1;
    const f32 y = (f32)(month() - a.born) / YM;
    const bool gifted = a.flags & PF_GIFT;
    if (d.life < 255 && !gifted && y > (f32)d.life * (.8f + .4f * h01(hash32(a.uid))) && rng.chance(.25f)) {
        killAnimal(i);
        return;
    }
    if (a.hp < a.hpMax) a.hp = (i16)tmin<int>(a.hpMax, a.hp + a.hpMax / 8 + 1);
    if (d.flags & BF_MONSTER) {
        if (rule(RU_MONSTER) == 1 && !gifted && a.owner < 0 && !(d.flags & BF_GENTLE) && dayF() > .3f && dayF() < .7f && rng.chance(.5f)) {
            emit(Ev::Smoke, a.pos, .5f, 1);
            a.flags &= (u16)~PF_REBORN;
            killAnimal(i);
            return;
        }  // 夜だけの魔物は朝に消える
        if (a.hunger < 250) a.hunger++;
        if (a.owner < 0 && !gifted && foes_ > w.w * w.h / 12000 && !(d.flags & BF_GENTLE) && rng.chance(.04f)) {
            emit(Ev::Smoke, a.pos, .5f, 1);
            a.flags |= PF_REBORN;
            killAnimal(i);
            return;
        }  // ふえすぎると、いつのまにか姿を消す
        if (d.breed > 0 && rule(RU_BREED) == 0 && a.owner < 0 && y > 2 && beasts < beastCap * 9 / 10) {
            int near = 0;
            nearAnimals(a.pos, 16, [&](int j) { near += A[(size_t)j].kind == a.kind; });
            if (near < 5 && foes_ < w.w * w.h / 12000 && rng.chance(d.breed / 24.f * AGE_DEF[(int)age].aggr))
                spawnAnimal(a.kind, a.pos + vec2{rng.range(-1, 1), rng.range(-1, 1)}, 0);
        }
        return;
    }
    const bool hunts = (d.flags & BF_CARN) && !(d.flags & BF_GENTLE), sea = d.flags & BF_WATER, kept = a.owner >= 0;
    f32 mine = 0;
    int same = 0;
    nearAnimals(a.pos, 14.f, [&](int j) {
        const Animal& q = A[(size_t)j];
        const BeastDef& e = beastDef(q.kind);
        if (e.flags & BF_MONSTER) return;
        same += q.kind == a.kind;
        if (((e.flags ^ d.flags) & (BF_CARN | BF_WATER | BF_AIR)) == 0) mine += weight(q.kind) * (q.kind == a.kind ? 1.f : .5f);
    });
    const int t = w.clampAt((int)a.pos.x, (int)a.pos.y);
    const f32 room = hunts ? 6.f : (sea || (d.flags & BF_AIR) ? 9.f : 5.f + 11.f * biomeDef(w.biome[(size_t)t]).fertility),
              crowd = mine / room;  // 群れが集まりすぎた土地では、ふえにくい
    if (hunts && rule(RU_PREY) == 0) {
        if (a.hunger < 250) a.hunger++;
        if (a.hunger >= 4 && rng.chance(.35f)) a.hunger = 0;
    }  // 小さな獲物は自分で見つける
    else
        a.hunger = crowd > 2.2f && !kept ? (u8)tmin(250, a.hunger + 1) : 0;
    if (a.hunger > 11) {
        a.hp = (i16)(a.hp - a.hpMax / 4 - 1);
        if (a.hp <= 0) {
            killAnimal(i);
            return;
        }
    }
    if ((d.flags & BF_LIVESTOCK) && a.owner < 0 && rule(RU_TAME) != 2 && rng.chance(.05f))
        if (const int c = cityAt((int)a.pos.x, (int)a.pos.y); c >= 0 && C[(size_t)c].level >= 2) {
            a.owner = C[(size_t)c].nation;
            kindN_[a.kind]--;
        }
    if (kept) return;  // 家畜の数は、街の世話 (cityHerd) が決める
    static const f32 SEASON[4] = {2.1f, 1.1f, .6f, .2f};
    const f32 grown = tmax(.5f, (f32)d.life * .1f), fill = (f32)kindN_[a.kind] / tmax(1.f, kindGoal_[a.kind]);
    if (rule(RU_BREED) || !d.breed || y < grown || y > (f32)d.life * .85f || fill >= 1.4f || a.hunger > 5 || beasts >= beastCap
        || (same < 2 && !rng.chance(.3f)))
        return;
    if (!rng.chance(d.breed / 24.f * SEASON[season()] * tmin(1.f, 1.4f - fill) * clamp(1.7f - crowd, .1f, 1.f) * AGE_DEF[(int)age].birth * 1.7f))
        return;
    if (spawnAnimal(a.kind, a.pos + vec2{rng.range(-.7f, .7f), rng.range(-.5f, .5f)}, 0, a.owner) >= 0 && rng.chance(.3f))
        emit(Ev::Heart, a.pos, d.size, .5f);
}

// ------------------------------------------------------------ 野生の群れと家畜
static f32 wildWeight(int k, u32 bio, bool sea, bool deep, bool shore) {  // その土地での見つかりやすさ
    const BeastDef& d = beastDef(k);
    if ((d.flags & (BF_MONSTER | BF_BOSS)) || ((d.flags & BF_WATER) != 0) != sea || (d.size > 1.2f && sea && !deep) || !(d.biomes & bio)) return 0;
    if (k == K(Beast::Crab) && !shore) return 0;
    if (k >= K(Beast::Unicorn)) return .012f;
    if (sea) return k == K(Beast::Fish) ? 4.f : (k == K(Beast::Jelly) ? 1.f : .4f);
    f32 q = d.flags & BF_CARN ? .17f : 1.f;
    if (d.flags & BF_AIR) q *= .5f;
    if (d.flags & BF_LIVESTOCK) q *= .6f;
    if (d.flags & BF_HERD && !(d.flags & BF_CARN)) q *= 1.3f;
    if (d.size >= 1.6f) q *= .45f;
    if (d.biomes == ~0u) q *= .6f;
    return q;
}
int Sim::wildKind(int t, Rng& r) const {  // その土地にすむ動物を 1 種えらぶ
    const bool sea = w.water(t), deep = w.deep(t), shore = !sea && w.height[(size_t)t] < w.sea + 5;
    const u32 bio = 1u << w.biome[(size_t)t];
    f32 wt[art::BEASTS], sum = 0;
    for (int k = 0; k < art::BEASTS; k++) sum += wt[k] = wildWeight(k, bio, sea, deep, shore);
    if (sum <= 0) return -1;
    f32 q = r.f() * sum;
    for (int k = 0; k < art::BEASTS; k++)
        if (wt[k] > 0 && (q -= wt[k]) <= 0) return k;
    return -1;
}
void Sim::wildGoals() {  // 種類ごとに、この世界の土地に合う数を決める (年 1 回)
    static constexpr int BIO = 32;
    f64 area[BIO][4] = {};
    const int s = 3;  // 3 マスおきに数える
    for (int y = 1; y < w.h; y += s)
        for (int x = 1; x < w.w; x += s) {
            const int t = w.at(x, y);
            if (w.occ[(size_t)t]) continue;
            if (w.water(t))
                area[w.biome[(size_t)t]][w.deep(t) ? 3 : 2]++;
            else if (w.land(t))
                area[w.biome[(size_t)t]][w.height[(size_t)t] < w.sea + 5 ? 1 : 0]++;
        }
    f64 goal[art::BEASTS] = {}, all = 0;
    for (int b = 0; b < BIO; b++)
        for (int c = 0; c < 4; c++) {
            if (area[b][c] <= 0) continue;
            f32 wt[art::BEASTS], sum = 0;
            for (int k = 0; k < art::BEASTS; k++) sum += wt[k] = wildWeight(k, 1u << b, c >= 2, c == 3, c == 1);
            if (sum <= 0) continue;
            const f64 many = area[b][c] * s * s
                * (c >= 2 ? .0024 : (.0045 + .009 * biomeDef((u8)b).fertility) * clamp(sum / 2.4f, .15f, 1.f));  // すむ種類の少ない土地は、数も少ない
            for (int k = 0; k < art::BEASTS; k++) goal[k] += many * wt[k] / sum;
        }
    for (f64 g : goal) all += g;
    const f64 fit = all > beastCap * .7 ? beastCap * .7 / all : 1;
    for (int k = 0; k < art::BEASTS; k++) kindGoal_[k] = (f32)(goal[k] * fit);
}
void Sim::wildCount() {
    std::fill(std::begin(kindN_), std::end(kindN_), 0);
    foes_ = 0;
    for (const Animal& a : A)
        if (a.alive() && a.owner < 0) {
            kindN_[a.kind]++;
            foes_ += hostile(a, -1);
        }
}
int Sim::herdAt(int kind, vec2 at, int n) {
    int made = 0;
    const BeastDef& d = beastDef(kind);
    Animal probe;
    probe.kind = (u8)kind;
    for (int g = 0; g < n * 3 && made < n; g++) {
        const vec2 q = at + vec2{rng.range(-2.5f, 2.5f), rng.range(-2, 2)};
        if (!beastCan(probe, d, q)) continue;
        if (spawnAnimal(kind, q, rng.range(.2f, .6f) * (f32)tmin<int>(d.life, 60)) < 0) break;
        made++;
    }
    return made;
}
void Sim::stockWorld() {  // はじめの動物たち
    wildGoals();
    wildCount();
    f32 goal = 0;
    for (f32 g : kindGoal_) goal += g;
    for (int g = 0; g < (int)goal * 8 && (f32)beasts < goal * .95f; g++) {
        const int x = rng.irange(4, w.w - 5), y = rng.irange(4, w.h - 5), t = w.at(x, y);
        if (!w.water(t) && !w.land(t)) continue;
        const int k = wildKind(t, rng);
        if (k < 0) continue;
        const f32 room = kindGoal_[k] - (f32)kindN_[k];
        if (room < 1 && !rng.chance(room)) continue;
        herdAt(k, {(f32)x + .5f, (f32)y + .5f}, beastDef(k).flags & BF_HERD ? rng.irange(3, 6) : rng.irange(1, 2));
    }
}
void Sim::wildMonth() {  // 数が少なくなった種類は、よその土地から群れが移ってくる
    if (moy() == 0) wildGoals();
    wildCount();
    if (rule(RU_BREED) || !gen.animals || beasts >= beastCap * 9 / 10) return;
    for (int k = 0; k < art::BEASTS; k++) {
        const f32 goal = kindGoal_[k], n = (f32)kindN_[k];
        if (goal < .2f || n > goal * .4f || !rng.chance(goal < 1 ? goal * .02f : .10f * (1.f - n / (goal * .4f)) + .02f)) continue;
        for (int g = 0; g < 60; g++) {
            const int x = rng.irange(4, w.w - 5), y = rng.irange(4, w.h - 5), t = w.at(x, y);
            if (w.occ[(size_t)t] || (!w.water(t) && !w.land(t)) || cityAt(x, y) >= 0) continue;
            if (wildWeight(k, 1u << w.biome[(size_t)t], w.water(t), w.deep(t), !w.water(t) && w.height[(size_t)t] < w.sea + 5) <= 0) continue;
            herdAt(k, {(f32)x + .5f, (f32)y + .5f}, beastDef(k).flags & BF_HERD ? 4 : 2);
            break;
        }
    }
}
void Sim::cityHerd(int ci) {  // 牧場の動物。農場 1 軒に 3 頭くらい
    const City& c = C[(size_t)ci];
    if (c.level < 2 || c.level > 8 || !c.fac[F_FARM] || rule(RU_TAME) == 2 || beasts >= beastCap) return;
    const int want = tmin(24, c.fac[F_FARM] * 3);
    int have = 0;
    nearAnimals(
        {(f32)c.cx, (f32)c.cy}, 40, [&](int j) { have += A[(size_t)j].owner == c.nation && (beastDef(A[(size_t)j].kind).flags & BF_LIVESTOCK); });
    if (have >= want || !rng.chance(.3f)) return;
    const int f = nearestFac(ci, F_FARM, {(f32)c.cx + rng.range(-20, 20), (f32)c.cy + rng.range(-20, 20)});
    if (f < 0) return;
    const bool dry = w.biome[(size_t)w.clampAt(c.cx, c.cy)] == (u8)Biome::Desert;
    static const Beast KIND[6] = {Beast::Sheep, Beast::Cow, Beast::Chicken, Beast::Pig, Beast::Goat, Beast::Horse};
    const int k = dry && rng.chance(.5f) ? K(Beast::Camel) : K(KIND[(hash32(c.uid) + rng.below(3)) % 6]);
    const vec2 at = B[(size_t)f].door() + vec2{rng.range(-3, 3), -.8f};
    if (passable(-1, (int)at.x, (int)at.y)) spawnAnimal(k, at, 2, c.nation);
}

}  // namespace gb::sim
