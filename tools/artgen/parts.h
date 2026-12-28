// 建物の共通部品
#pragma once
#include "tools/artgen/models.h"

namespace gb::vox {

void window(Kit& k, f32 x, f32 y, f32 z, f32 w, f32 h, bool shutters = false);
void door(Kit& k, f32 x, f32 y, f32 z, f32 w, f32 h, int kind);
void chimney(Kit& k, f32 x, f32 y, f32 z, f32 h, M m);
void smokestack(Kit& k, f32 x, f32 y, f32 z, f32 h, f32 r);
void waterTank(Kit& k, f32 x, f32 y, f32 z, f32 r);
void awning(Kit& k, f32 x0, f32 x1, f32 y, f32 z, f32 d);
void balcony(Kit& k, f32 x0, f32 x1, f32 y, f32 z, f32 d, M m, int deco);
void glassBalcony(Kit& k, f32 x0, f32 x1, f32 y, f32 z, f32 d, int deco);
void rooftop(Kit& k, f32 x0, f32 y0, f32 x1, f32 y1, f32 z, int var);
void crown(Kit& k, f32 x0, f32 y0, f32 x1, f32 y1, f32 z, int var);
void raceCrown(Kit& k, f32 cx, f32 cy, f32 z, f32 s);
void sign(Kit& k, f32 x, f32 y, f32 z, f32 s);
void solar(Kit& k, f32 x, f32 y, f32 z, f32 w, f32 d);
void helipad(Kit& k, f32 x, f32 y, f32 z);
void vines(Kit& k, f32 x0, f32 x1, f32 y, f32 h);
void gear(Kit& k, f32 x, f32 y, f32 z, f32 r);
void laundry(Kit& k, f32 x0, f32 x1, f32 y, f32 z);

void fence(Kit& k, f32 x0, f32 x1, f32 y, f32 h);
void lowWall(Kit& k, f32 x0, f32 x1, f32 y, f32 h);
void shrub(Kit& k, f32 x, f32 y, f32 r, f32 z = 0);
void smallTree(Kit& k, f32 x, f32 y, f32 h);
void garden(Kit& k, f32 x0, f32 y0, f32 x1, f32 y1);
void planter(Kit& k, f32 x, f32 y);
void lampPost(Kit& k, f32 x, f32 y, int kind);
void crate(Kit& k, f32 x, f32 y, f32 z, f32 s);
void barrel(Kit& k, f32 x, f32 y, f32 z, f32 s);
void log(Kit& k, f32 x, f32 y, f32 w);
void woodpile(Kit& k, f32 x, f32 y);
void hay(Kit& k, f32 x, f32 y, f32 s);
void campfire(Kit& k, f32 x, f32 y, f32 s);
void banner(Kit& k, f32 x, f32 y, f32 z, f32 h);
void flag(Kit& k, f32 x, f32 y, f32 z, f32 h);
void column(Kit& k, f32 x, f32 y, f32 z, f32 h, f32 r, M m);
void steps(Kit& k, f32 x0, f32 x1, f32 y0, f32 y1, f32 z, int n, M m);
void statue(Kit& k, f32 x, f32 y, f32 z, f32 s, M m);
void battlement(Kit& k, f32 x0, f32 x1, f32 y, f32 z, M m);
void jar(Kit& k, f32 x, f32 y, f32 s);
void hideRack(Kit& k, f32 x, f32 y);  // 革・魚の干し台
void stairs(Kit& k, f32 x0, f32 x1, f32 y0, f32 y1, f32 z0, f32 z1);
void antenna(Kit& k, f32 x, f32 y, f32 z, f32 h);
void bicycle(Kit& k, f32 x, f32 y);
void raceDeco(Kit& k, f32 x0, f32 x1, f32 y, f32 h);  // 近代建築に残る種族の意匠
void tentBody(Kit& k, f32 sx, f32 cy, f32 s);
void corbels(Kit& k, f32 x0, f32 x1, f32 y, f32 z, int n);
M lowWallMat(Kit& k);
void mainRoof(Kit& k, f32 x0, f32 y0, f32 x1, f32 y1, f32 z, f32 h, bool gableFront, M gableWall);

}  // namespace gb::vox
