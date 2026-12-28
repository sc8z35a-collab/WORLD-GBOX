// スプライト番号 → モデルの対応、必要な範囲と画素密度
#include "tools/artgen/models.h"

namespace gb::vox {
using namespace art;

Key decode(int i) {
    GB_CHECK(i >= 0 && i < SPRITE_COUNT, "sprite %d", i);
    if (i < CIVIC_BASE) return {Cat::House, i / HOUSE_VARIANTS / HOUSE_LEVELS, i / HOUSE_VARIANTS % HOUSE_LEVELS + 1, i % HOUSE_VARIANTS};
    if (i < WONDER_BASE) {
        i -= CIVIC_BASE;
        return {Cat::Civic, i / CIVIC_TIERS / CIVICS, i / CIVIC_TIERS % CIVICS, i % CIVIC_TIERS};
    }
    if (i < TREE_BASE) return {Cat::Wonder, i - WONDER_BASE};
    if (i < PROP_BASE) {
        i -= TREE_BASE;
        return {Cat::Tree, i / TREE_VARIANTS, i % TREE_VARIANTS};
    }
    if (i < CROP_BASE) return {Cat::Prop, i - PROP_BASE};
    if (i < VEHICLE_BASE) {
        i -= CROP_BASE;
        return {Cat::Crop, i / CROP_STAGES, i % CROP_STAGES};
    }
    if (i < BEAST_BASE) {
        i -= VEHICLE_BASE;
        return {Cat::Vehicle, i / VEHICLE_DIRS, i % VEHICLE_DIRS};
    }
    if (i < BODY_BASE) {
        i -= BEAST_BASE;
        return {Cat::Beast, i / BEAST_FRAMES / DIRS, i / BEAST_FRAMES % DIRS, i % BEAST_FRAMES};
    }
    if (i < HAIR_BASE) {
        i -= BODY_BASE;
        int f = i % UNIT_FRAMES;
        i /= UNIT_FRAMES;
        int d = i % DIRS;
        i /= DIRS;
        int o = i % OUTFITS;
        i /= OUTFITS;
        return {Cat::Body, i / SEXES, i % SEXES, o, d, f};
    }
    if (i < HAT_BASE) {
        i -= HAIR_BASE;
        return {Cat::Hair, i / DIRS / HAIRS, i / DIRS % HAIRS, i % DIRS};
    }
    if (i < HELD_BASE) {
        i -= HAT_BASE;
        return {Cat::Hat, i / DIRS / HATS, i / DIRS % HATS, i % DIRS};
    }
    if (i < BACK_BASE) {
        i -= HELD_BASE;
        return {Cat::Held, i / HELD_POSES / DIRS, i / HELD_POSES % DIRS, i % HELD_POSES};
    }
    i -= BACK_BASE;
    return {Cat::Back, i / DIRS, i % DIRS};
}

ModelInfo spriteBounds(int sprite) {
    Key k = decode(sprite);
    switch (k.cat) {
        case Cat::House: {
            constexpr f32 H[13] = {0, 3.2f, 3.4f, 4.2f, 5.6f, 5.6f, 6.4f, 7.4f, 9.6f, 15.4f, 15.4f, 15.0f, 16.4f};
            return {{-2.25f, -.15f, 0}, {2.25f, 4.15f, H[k.b]}};
        }
        case Cat::Civic:
            return (Civic)k.b == Civic::Hall ? ModelInfo{{-4.6f, -.1f, 0}, {4.6f, 9.1f, 12.6f}} : ModelInfo{{-2.35f, -.3f, 0}, {2.35f, 4.2f, 9.2f}};
        case Cat::Wonder: return {{-5.2f, -.2f, 0}, {5.2f, 9.4f, 17.0f}};
        case Cat::Tree: {
            Tree t = (Tree)k.a;
            bool big = t == Tree::Redwood || t == Tree::Baobab;
            return big ? ModelInfo{{-1.6f, -1.4f, 0}, {1.6f, 1.4f, 5.8f}} : ModelInfo{{-1.35f, -1.15f, 0}, {1.35f, 1.15f, 3.9f}};
        }
        case Cat::Prop: {
            Prop p = (Prop)k.a;
            switch (p) {
                case Prop::Volcano: return {{-3.6f, 0, 0}, {3.6f, 7.2f, 3.4f}};
                case Prop::RubbleBig: return {{-4.4f, .2f, 0}, {4.4f, 8.6f, 3.0f}};
                case Prop::Rubble0:
                case Prop::Rubble1:
                case Prop::Rubble2: return {{-2.2f, 0, 0}, {2.2f, 3.8f, 1.9f}};
                case Prop::Scaffold: return {{-2.0f, 0, 0}, {2.0f, 1.0f, 2.6f}};
                case Prop::ScaffoldBig: return {{-4.0f, 0, 0}, {4.0f, 1.0f, 4.6f}};
                case Prop::Tornado0: return {{-1.8f, -1.5f, 0}, {1.8f, 1.5f, 4.6f}};
                case Prop::Fountain:
                case Prop::Shrine:
                case Prop::Billboard:
                case Prop::RockArch: return {{-1.3f, -.9f, 0}, {1.3f, .9f, 2.8f}};
                default: return {{-1.0f, -.8f, 0}, {1.0f, .8f, 2.8f}};
            }
        }
        case Cat::Crop: return {{-.55f, -.05f, 0}, {.55f, 1.05f, 1.6f}};
        case Cat::Vehicle: return vehicleBounds((Vehicle)k.a);
        case Cat::Beast: return beastBounds((Beast)k.a);
        case Cat::Body: return {{-.95f, -.75f, 0}, {.95f, .75f, 1.75f}};
        case Cat::Hair: return {{-.45f, -.40f, -.75f}, {.45f, .40f, .55f}};
        case Cat::Hat: return {{-.50f, -.45f, -.40f}, {.50f, .45f, .75f}};
        case Cat::Held: return {{-1.0f, -.8f, -.9f}, {1.0f, .8f, 1.3f}};
        case Cat::Back: return {{-.9f, -.6f, -.9f}, {.9f, .6f, .9f}};
    }
    return {{-1, -1, 0}, {1, 1, 1}};
}

int spritePpt(int sprite, bool hd) {
    Key k = decode(sprite);
    switch (k.cat) {
        case Cat::House:
        case Cat::Civic: return hd ? 40 : 16;
        case Cat::Wonder: return hd ? 32 : 16;
        case Cat::Tree:
        case Cat::Crop: return hd ? 48 : 20;
        case Cat::Prop: return (Prop)k.a == Prop::Volcano || (Prop)k.a == Prop::RubbleBig ? (hd ? 40 : 16) : (hd ? 48 : 20);
        case Cat::Vehicle: return hd ? 40 : 16;
        case Cat::Beast: return isBoss((Beast)k.a) ? (hd ? 28 : 12) : (hd ? 48 : 20);
        default: return hd ? 56 : 24;
    }
}
f32 spriteR(int sprite, bool hd) {
    int p = spritePpt(sprite, hd);
    Key k = decode(sprite);
    if (k.cat <= Cat::Wonder || k.cat >= Cat::Vehicle || !hd) return (f32)p;  // 建物・乗り物・生き物・人は 1 画素 = 1 ボクセルまで細かく刻む
    return (f32)p * .5f;                                                      // 自然物は 1 ボクセル = 2x2 画素で面取りまで描く
}
RenderOpts spriteOpts(int sprite, bool hd) {
    RenderOpts o;
    o.ppt = spritePpt(sprite, hd);
    o.hd = hd;
    o.ss = 2;
    o.bevel = spriteR(sprite, hd) < (f32)o.ppt * .8f;
    o.aoRays = hd ? 20 : 24;
    Key k = decode(sprite);
    if (k.cat >= Cat::Body) {
        o.aoDist = .5f;
        o.aoMin = .46f;
        o.smoothN = .75f;
        o.rim = .34f;
        o.aoRays = 14;
    }
    if (k.cat == Cat::Beast) {
        o.aoDist = .9f;
        o.aoMin = .42f;
        o.smoothN = .75f;
        o.rim = .30f;
        o.aoRays = 14;
    }
    if (k.cat >= Cat::Hair) o.ground = false;
    return o;
}

void buildSprite(Grid& g, int sprite, f32 R) {
    Key k = decode(sprite);
    ModelInfo mi = spriteBounds(sprite);
    u32 seed = hash32((u32)sprite * 7919u + 17u);
    if (k.cat >= Cat::Beast)
        seed = hash32((u32)k.a * 977u + (u32)k.cat * 31u
            + (k.cat == Cat::Body ? (u32)(k.b * 64 + k.c) * 131u
                                  : (u32)k.b * 131u * (k.cat == Cat::Hair || k.cat == Cat::Hat)));  // コマ間で模様を固定する
    g.reset(R, mi.lo, mi.hi, seed);
    switch (k.cat) {
        case Cat::House: {
            Kit kit(g, k.a);
            house(kit, k.b, k.c);
        } break;
        case Cat::Civic: {
            Kit kit(g, k.a);
            civic(kit, (Civic)k.b, k.c);
        } break;
        case Cat::Wonder: {
            constexpr int st[WONDERS] = {0, 0, 1, 4, 1, 0, 0, 0};
            Kit kit(g, st[k.a]);
            wonder(kit, (Wonder)k.a);
        } break;
        case Cat::Tree: tree(g, (Tree)k.a, k.b); break;
        case Cat::Prop: prop(g, (Prop)k.a); break;
        case Cat::Crop: crop(g, (Crop)k.a, k.b); break;
        case Cat::Vehicle: vehicle(g, (Vehicle)k.a, k.b); break;
        case Cat::Beast: beast(g, (Beast)k.a, (Dir)k.b, k.c); break;
        case Cat::Body: body(g, k.a, k.b, (Outfit)k.c, (Dir)k.d, k.e); break;
        case Cat::Hair: hair(g, k.a, k.b, (Dir)k.c); break;
        case Cat::Hat: hat(g, k.a, (Hat)k.b, (Dir)k.c); break;
        case Cat::Held: held(g, (Held)k.a, (Dir)k.b, k.c); break;
        case Cat::Back: back(g, (Back)k.a, (Dir)k.b); break;
    }
}

}  // namespace gb::vox
