// 戦い: 敵を見つける・近づく・撃つ・塔の守り・武具づくり
#include "game/sim/sim.h"

namespace gb::sim {

const VehDef& vehDef(int v) {
    static const VehDef D[art::VEHICLES] = {
        {.8f, 1, 0, 2, 1}, {1.1f, 1, 0, 2, 1}, {1.6f, 1, 2, 2, 2}, {1.5f, 2, 8, 7, 12}, {1.9f, 2, 12, 9, 40}, {1.9f, 5, 40, 14, 160},
        {1.7f, 4, 34, 16, 120}, {2.8f, 5, 40, 13, 220}, {2.f, 4, 30, 10, 60},  // 船
        {1.9f, 1, 1, 1, 1}, {4.f, 1.2f, 3, 1, 1}, {3.6f, 1, 4, 1, 1}, {3.6f, 1, 4, 1, 1}, {1.7f, 4, 34, 9, 90}, {5.f, 1, 4, 2, 1},
        {2.4f, 6, 48, 10, 200}, {1.f, 5, 10, 17, 60}, {.8f, 3, 6, 14, 20}, {1.4f, 8, 70, 9, 300},  // 陸
        {2.f, 3, 10, 8, 60}, {6.f, 5, 16, 8, 80}, {4.5f, 6, 20, 3, 400}, {3.4f, 4, 14, 8, 60}, {3.f, 3, 6, 7, 40}, {6.f, 4, 10, 20, 200},
        {6.f, 1, 10, 1, 1},  // 空
    };
    return D[clamp(v, 0, art::VEHICLES - 1)];
}

f32 Sim::attackOf(int i, f32 dist) const {  // dist: 相手までの距離 (授かった武器の中から、合う 1 本をえらぶ)
    const Person& p = P[(size_t)i];
    const PersonX& x = X[(size_t)i];
    const Gift* g = p.flags & PF_GIFT ? gift(p.uid) : nullptr;
    const Item* arm = g ? armOf(*g, dist) : nullptr;
    const bool gun = arm ? weaponReach(arm->kind) > 3 : rangeOf(i) > 3;
    f32 a = 3.f + (f32)x.stat[S_STR] * .35f + (f32)x.skill[K_FIGHT] * .09f + (g && g->all ? g->sum : itemPower(E_WEAPON, arm ? *arm : x.gear[0]))
        + itemPower(E_CHARM, x.gear[3]);
    if (p.nation >= 0) {
        const Nation& n = N[(size_t)p.nation];
        const int lv = p.city >= 0 ? C[(size_t)p.city].level : n.level;
        a *= n.fxOf(FX_ATK) * (1.f + tmin(3.f, n.wfx[WX_ATK] * .15f)) * (p.job == (u8)Job::Soldier ? 1.f + (f32)(lv - 1) * .24f : .75f);
    }
    if (p.veh)
        a *= vehDef(p.veh - 1).atk;
    else
        a *= mul(i, gun ? M_SHOOT : M_ATK);
    if (x.title == (u8)Title::Hero) a *= 1.6f;
    if (x.title == (u8)Title::General) a *= 1.25f;
    if (!p.adult()) a *= .3f;
    if (p.hunger >= 3) a *= .7f;
    if (g) {
        if (on(*g, ST_BIG)) a *= 2.5f;
        if (on(*g, ST_BRAVE)) a *= 1.3f;
        if (on(*g, ST_SMALL)) a *= .5f;
        if (on(*g, ST_FEAR)) a *= .6f;
        if (g->powers >> 10 & 1) a *= 1.f + (f32)g->grow * .012f;
    }
    return tmin(a, 60000.f);
}
f32 Sim::armorOf(int i) const {
    const Person& p = P[(size_t)i];
    const PersonX& x = X[(size_t)i];
    f32 a = (itemPower(E_BODY, x.gear[1]) + itemPower(E_HEAD, x.gear[2]) + (f32)x.stat[S_VIT] * .12f) * mul(i, M_DEF);
    if (p.nation >= 0) a *= N[(size_t)p.nation].fxOf(FX_DEF) * (1.f + tmin(3.f, N[(size_t)p.nation].wfx[WX_GUARD] * .15f));
    return p.veh ? a + vehDef(p.veh - 1).armor : a;
}
f32 Sim::rangeOf(int i) const {
    const Person& p = P[(size_t)i];
    if (p.veh) return vehDef(p.veh - 1).range;
    if (p.flags & PF_GIFT)
        if (const Gift* g = gift(p.uid); g && g->armed()) return g->all ? g->reach : weaponReach(armOf(*g, 5)->kind);
    switch ((Held)p.held) {
        case Held::Bow: return 7.5f;
        case Held::Musket: return 8;
        case Held::Rifle: return 9.5f;
        case Held::LaserGun: return 10.5f;
        case Held::Wand: return 7;
        case Held::Spear:
        case Held::Halberd: return 1.7f;
        default: return 1.25f;
    }
}

bool Sim::hostile(const Animal& a, int nation) const {
    if (a.state == BS_SLEEP || (a.owner >= 0 && !atWar(a.owner, nation))) return false;
    if (a.flags & PF_GIFT)
        if (const Gift* g = gift(a.uid); g && g->view) return g->view == 2 || a.owner >= 0;  // 守り神と怪物
    const BeastDef& d = beastDef(a.kind);
    return (d.flags & BF_MONSTER) && !(d.flags & BF_GENTLE);
}
int Sim::threatNear(int i, f32 r) {  // 敵の兵 (0 以上) / 魔物 (-2-番号) / なし -1
    const Person& p = P[(size_t)i];
    const bool arm = p.job == (u8)Job::Soldier || (p.flags & PF_MILITIA);
    int best = -1;
    f32 bd = r * r;
    nearPeople(p.pos, r, [&](int j) {
        if (j == i) return;
        const Person& q = P[(size_t)j];
        if (!atWar(p.nation, q.nation) || (q.flags & PF_ABOARD) || unseen(q)) return;
        const bool foe = q.job == (u8)Job::Soldier || (q.flags & PF_MILITIA) || q.act == (u8)Act::Fight;
        if (!foe && !arm) return;
        if (!foe && rule(RU_CIVIL, q.nation, q.race) != 0) return;
        f32 d = dist2(p.pos, q.pos) * (foe ? .5f : 1.6f);
        if (d < bd) {
            bd = d;
            best = j;
        }
    });
    nearAnimals(p.pos, r, [&](int j) {
        if (!hostile(A[(size_t)j], p.nation) || unseen(A[(size_t)j])) return;
        f32 d = dist2(p.pos, A[(size_t)j].pos);
        if (d < bd) {
            bd = d;
            best = -2 - j;
        }
    });
    return best;
}

bool Sim::canWin(int i, int beast) const {  // 先に倒せそうなら戦う。無理なら逃げる
    const Animal& a = A[(size_t)beast];
    const BeastDef& d = beastDef(a.kind);
    const Person& p = P[(size_t)i];
    f32 atk = 0, life = 0;
    int arms = 0;
    const_cast<Sim*>(this)->nearPeople(p.pos, 9, [&](int j) {
        const Person& q = P[(size_t)j];
        if (!q.adult() || !ally(p.nation, q.nation)) return;
        const bool arm = q.job == (u8)Job::Soldier || q.job == (u8)Job::Guard || q.job == (u8)Job::Hunter || (q.flags & PF_MILITIA)
            || X[(size_t)j].title == (u8)Title::Hero;
        if (j != i && !arm && q.act != (u8)Act::Fight) return;
        arms += arm;
        atk += attackOf(j) / (q.veh ? 26.f : (rangeOf(j) > 3 ? 20.f : 14.f));
        life += (f32)q.hp * (1.f + armorOf(j) / 12.f);
    });
    if (d.flags & BF_BOSS) return arms >= 14;
    const f32 bite = (f32)d.dmg * (f32)a.scale / 64.f / (d.flags & BF_SHOOT ? 28.f : 17.f);
    return (f32)a.hp / tmax(.01f, atk) < life * .8f / tmax(.01f, bite);
}

void Sim::fire(vec3 a, vec2 to, f32 z, Sk k, f32 dmg, int nation, int owner, f32 rad) {  // 飛び道具を 1 つ飛ばす
    static const f32 V[(int)Sk::COUNT] = {.95f, 2.6f, 1.5f, 5.f, .8f, 1.2f, .75f, .9f, 1.4f, .6f};
    if (shots.size() > 2990) return;
    const vec2 d = to - vec2{a.x, a.y};
    const f32 T = tmax(.3f, length(d)) / V[(int)k];
    const bool arc = k == Sk::Arrow || k == Sk::Rock || k == Sk::Shell;
    Shot s;
    s.pos = a;
    s.vel = {d.x / T, d.y / T, (z - a.z) / T + (arc ? .018f * T : 0.f)};
    s.kind = (u8)k;
    s.dmg = dmg;
    s.nation = nation;
    s.owner = owner;
    s.life = T;
    s.rad = rad;
    shots.push_back(s);
}
void Sim::shoot(int i, vec2 to, f32 z, f32 dmg) {
    const Person& p = P[(size_t)i];
    if (shots.size() > 3000 || rangeOf(i) < 3) return;
    Sk k = Sk::Arrow;
    if (p.veh) {
        const Vehicle v = (Vehicle)(p.veh - 1);
        k = v == Vehicle::Catapult
            ? Sk::Rock
            : (v == Vehicle::Bomber ? Sk::Bomb
                                    : (v == Vehicle::Rocket || v == Vehicle::Fighter || v == Vehicle::Helicopter
                                              ? Sk::Missile
                                              : (v == Vehicle::HoverTank || v == Vehicle::Mech || v == Vehicle::HoverShip || v == Vehicle::Drone
                                                        ? Sk::Laser
                                                        : (v <= Vehicle::WarGalley ? Sk::Arrow : Sk::Shell))));
    } else
        switch ((Held)heldKind(i, length(to - p.pos))) {
            case Held::Musket:
            case Held::Rifle: k = Sk::Bullet; break;
            case Held::LaserGun: k = Sk::Laser; break;
            case Held::Wand: k = Sk::Fireball; break;
            case Held::Bow: break;
            default:
                if ((p.flags & PF_GIFT) && gift(p.uid) && armOf(*gift(p.uid), length(to - p.pos))) return;
                break;
        }
    const vec3 a{p.pos.x, p.pos.y, p.veh && p.veh - 1 >= (int)Vehicle::Airship ? 5.f : .7f};
    const f32 rad = k == Sk::Shell || k == Sk::Missile || k == Sk::Bomb || k == Sk::Rock ? 1.6f : 0.f;
    if (const Gift* g = !p.veh && (p.flags & PF_GIFT) ? gift(p.uid) : nullptr; g && g->all) {
        int n = 0;
        for (const Item& q : g->arms)
            if (weaponReach(q.kind) > 3 && n < 6)
                fire(a + vec3{std::cos((f32)n * 1.05f) * .7f, 0, .5f + std::sin((f32)n * 1.05f) * .5f}, to, z, weaponShot(q.kind), 0, p.nation, i, 0),
                    n++;
        return;
    }  // まわりに浮かぶ武器が、いっせいに撃つ
    fire(a, to, z, k, dmg, p.nation, i, rad);
    if (k == Sk::Bullet || k == Sk::Shell) emit(Ev::Shot, p.pos, a.z, k == Sk::Shell ? 2.f : .7f);
}
void Sim::updateShots() {
    for (size_t k = 0; k < shots.size();) {
        Shot& s = shots[k];
        s.pos += s.vel;
        const Sk kind = (Sk)s.kind;
        if (kind == Sk::Arrow || kind == Sk::Rock || kind == Sk::Shell) s.vel.z -= .036f;
        if (--s.life > 0) {
            k++;
            continue;
        }
        const vec2 at{s.pos.x, s.pos.y};
        if (s.dmg > 0 && s.rad > 0)
            explode(at, s.rad, s.dmg, s.nation);
        else if (s.rad > 0)
            emit(Ev::Boom, at, .4f, .6f);
        else if (kind == Sk::Laser || kind == Sk::Bullet)
            emit(Ev::Spark, at, .6f, .5f);
        else if (kind == Sk::Fireball)
            emit(Ev::Fire, at, .5f, .6f);
        shots[k] = shots.back();
        shots.pop_back();
    }
}

void Sim::fight(int i) {
    Person& p = P[(size_t)i];
    if (p.cool) p.cool--;
    vec2 tp;
    bool ok = false;
    f32 rad = .4f;
    if (p.tk == 0) {
        ok = p.target >= 0 && p.target < (int)P.size() && P[(size_t)p.target].alive() && P[(size_t)p.target].at < 0
            && !(P[(size_t)p.target].flags & PF_ABOARD);
        if (ok) tp = P[(size_t)p.target].pos;
    } else if (p.tk == 1) {
        ok = p.target >= 0 && p.target < (int)A.size() && A[(size_t)p.target].alive();
        if (ok) {
            tp = A[(size_t)p.target].pos;
            rad = beastDef(A[(size_t)p.target].kind).size * .5f;
        }
    } else {
        ok = p.target >= 0 && p.target < (int)B.size() && B[(size_t)p.target].type && B[(size_t)p.target].hp > 0;
        if (ok) {
            tp = B[(size_t)p.target].mid();
            rad = (f32)B[(size_t)p.target].size * .6f;
        }
    }
    if (ok && p.tk == 0 && (P[(size_t)p.target].flags & PF_GIFT) && unseen(P[(size_t)p.target])) ok = false;
    if (ok && p.tk == 1 && (A[(size_t)p.target].flags & PF_GIFT) && unseen(A[(size_t)p.target])) ok = false;  // 見えなくなった
    const f32 r = rangeOf(i) + rad, d2 = ok ? dist2(tp, p.pos) : 1e9f;
    if (!ok || d2 > 900 || --p.timer <= 0) {  // 次の相手を探す。いなければ隊列か家へ
        int t = threatNear(i, 13);
        if (t == -1) {
            if (u8& f = X[(size_t)i].fights; f < 250 && ++f == 10) addTrait(i, 129);
            p.phase = 1;
            p.timer = 3;
            p.veh = p.army >= 0 ? p.veh : 0;
            if (p.army >= 0)
                p.act = (u8)Act::March;
            else
                goHome(i);
            return;
        }
        p.tk = t >= 0 ? 0 : 1;
        p.target = t >= 0 ? t : -2 - t;
        p.timer = 120;
        return;
    }
    const bool fly = p.veh && p.veh - 1 >= (int)Vehicle::Airship, boat = p.veh && p.veh - 1 <= (int)Vehicle::Submarine;
    if ((p.flags & PF_GIFT) && !p.cool && d2 > 9 && throwBomb(p.uid, p.pos, tp, p.nation)) {
        p.cool = 40;
        return;
    }
    if (d2 > r * r) {
        vec2 d = normalize(tp - p.pos);
        const f32 s = speedOf(i) * 1.15f;
        auto can = [&](vec2 q) {
            int t = w.clampAt((int)q.x, (int)q.y);
            return w.in((int)q.x, (int)q.y) && (fly || (boat ? w.water(t) : passable(i, (int)q.x, (int)q.y)));
        };
        if (can(p.pos + d * s))
            p.pos += d * s;
        else {
            d = {-d.y, d.x};
            if (can(p.pos + d * s))
                p.pos += d * s;
            else
                p.timer = (i16)tmin<int>(p.timer, 2);
        }
        p.dir = std::fabs(d.x) > std::fabs(d.y) ? (d.x > 0 ? 2 : 3) : (d.y > 0 ? 1 : 0);
        p.anim++;
        return;
    }
    p.dir = std::fabs(tp.x - p.pos.x) > std::fabs(tp.y - p.pos.y) ? (tp.x > p.pos.x ? 2 : 3) : (tp.y > p.pos.y ? 1 : 0);
    if (p.cool) return;
    const f32 dd = std::sqrt(d2);
    const Gift* g = !p.veh && (p.flags & PF_GIFT) ? gift(p.uid) : nullptr;
    const Item* arm = g ? armOf(*g, dd - rad) : nullptr;
    const bool far = g && g->all ? g->far.has() : (arm ? weaponReach(arm->kind) > 3 : rangeOf(i) > 3);
    p.cool = (u8)(p.veh ? 26 : (far ? 20 : 14));
    f32 dm = attackOf(i, dd - rad) * rng.range(.75f, 1.25f);
    if (rng.chance(.05f + (f32)X[(size_t)i].stat[S_DEX] * .004f * mul(i, M_LUCK))) dm *= 2;
    if (far) shoot(i, tp, p.tk == 2 ? 1.f : .5f, 0);
    if (p.tk == 0)
        damage(p.target, dm * 12.f / (12.f + armorOf(p.target)), CA_WAR, p.nation, i);
    else if (p.tk == 1)
        damageAnimal(p.target, dm * mul(i, M_HUNT), i, p.nation);
    else {
        static const f32 HAND[MAX_LEVEL + 1] = {1, 1, 1, 1.5f, 2, 3, 6, 10, 16, 40, 55, 75, 100};
        const int lv = p.city >= 0 ? C[(size_t)p.city].level : 1;
        damageBuilding(p.target, (p.veh ? vehDef(p.veh - 1).breakB : tmax(HAND[lv], arm ? dm * .4f : 0.f)) * mul(i, M_SIEGE) * rng.range(.8f, 1.2f),
            false, true, p.nation);
    }
    if (p.veh && p.tk == 0)
        nearPeople(tp, 1.8f, [&](int k) {
            if (k != p.target && atWar(P[(size_t)k].nation, p.nation)) damage(k, dm * .35f, CA_WAR, p.nation, i);
        });
}

void Sim::towers() {  // 見張り塔は、届く所に来た敵や魔物を撃つ
    for (auto& c : C)
        if (c.alive && c.fac[F_TOWER] && !danger_.empty() && danger_[(size_t)((c.cy >> 5) * w.cw + (c.cx >> 5))])
            for (int b : c.bld) {
                const Building& q = B[(size_t)b];
                if (q.type != BT_FAC || q.kind != F_TOWER || !q.done || (tick + b) % 32) continue;
                const int e = eraOf(q.stage);
                const f32 r = 9.f + (f32)e * 1.1f,
                          dm = (14.f + (f32)HARD[ERA_LV[e]] * .10f) * (c.nation >= 0 ? N[(size_t)c.nation].fxOf(FX_DEF) : 1.f);
                const vec2 at = q.mid();
                int man = -1, beast = -1;
                f32 bd = r * r;
                nearAnimals(at, r, [&](int j) {
                    if (!hostile(A[(size_t)j], c.nation) || unseen(A[(size_t)j])) return;
                    f32 d = dist2(at, A[(size_t)j].pos);
                    if (d < bd) {
                        bd = d;
                        beast = j;
                    }
                });
                nearPeople(at, r, [&](int j) {
                    if (!atWar(P[(size_t)j].nation, c.nation) || P[(size_t)j].job != (u8)Job::Soldier || unseen(P[(size_t)j])) return;
                    f32 d = dist2(at, P[(size_t)j].pos);
                    if (d < bd) {
                        bd = d;
                        man = j;
                        beast = -1;
                    }
                });
                if (man < 0 && beast < 0) continue;
                const vec2 to = man >= 0 ? P[(size_t)man].pos : A[(size_t)beast].pos;
                const vec2 d = to - at;
                const Sk k = e <= 1 ? Sk::Arrow : (e <= 5 ? Sk::Shell : Sk::Laser);
                const f32 T = tmax(.3f, length(d)) / (k == Sk::Laser ? 5.f : 1.3f);
                if (shots.size() < 3000)
                    shots.push_back({{at.x, at.y, 3.2f}, {d.x / T, d.y / T, -2.7f / T + (k == Sk::Laser ? 0.f : .018f * T)}, (u8)k, 0, c.nation, -1,
                        T, k == Sk::Shell ? 1.2f : 0.f});
                if (man >= 0)
                    damage(man, dm * 12.f / (12.f + armorOf(man)), CA_WAR, c.nation);
                else
                    damageAnimal(beast, dm, -1, c.nation);
            }
}

void Sim::forge(int i) {  // 鍛冶: いちばん装備の貧しい兵に一品を作る
    City& c = C[(size_t)P[(size_t)i].city];
    const int lv = c.level;
    const Res m = lv >= 9 && c.res[R_MYTHRIL] >= 1 ? R_MYTHRIL : (lv >= 4 ? R_IRON : (lv >= 3 ? R_COPPER : R_STONE));
    if (c.res[m] < 1 || c.folk.empty()) return;
    int best = -1, slot = 0;
    f32 low = 1e9f;
    for (int k = 0; k < 10; k++) {
        int j = c.folk[rng.below((u32)c.folk.size())];
        const Person& q = P[(size_t)j];
        if (!q.adult()) continue;
        f32 pr = (q.job == (u8)Job::Soldier || q.job == (u8)Job::Guard ? 0.f : 30.f) - (X[(size_t)j].title ? 14.f : 0.f);
        for (int s = 0; s < SLOTS; s++) {
            f32 v = itemPower(s, X[(size_t)j].gear[s]) + pr + (f32)s * .5f;
            if (v < low) {
                low = v;
                best = j;
                slot = s;
            }
        }
    }
    if (best < 0) return;
    Item it;
    constexpr u8 MAT[13] = {1, 1, 2, 4, 5, 6, 6, 7, 9, 10, 10, 11, 12};
    it.mat = MAT[lv];
    if (m == R_MYTHRIL && rng.chance(.3f)) it.mat = 8;
    const f32 q = ((f32)X[(size_t)i].skill[K_CRAFT] * .03f + rng.gauss()) * mul(i, M_CRAFT);
    it.qual = (u8)clamp((int)q, 0, 9);
    it.kind = (u8)(slot == E_WEAPON
            ? (lv <= 1 ? 0 : (lv <= 2 ? rng.irange(1, 2) : (lv <= 5 ? rng.irange(1, 6) : (lv == 6 ? 7 : (lv <= 8 ? 8 : rng.irange(9, 10))))))
            : (slot == E_BODY ? (lv <= 2 ? 0 : (lv == 3 ? 1 : (lv == 4 ? 2 : (lv <= 6 ? 3 : (lv <= 8 ? 4 : 5))))) : rng.irange(0, 3)));
    if (q > 3 && rng.chance(.35f)) it.mod = (u8)rng.irange(1, 11);
    if (itemPower(slot, it) <= itemPower(slot, X[(size_t)best].gear[slot])) return;
    X[(size_t)best].gear[slot] = it;
    c.res[m] -= 1;
    refreshHp(best);
}

}  // namespace gb::sim
