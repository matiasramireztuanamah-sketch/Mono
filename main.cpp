// MonosEnArboles - plugin AML para GTA SA Android 2.00 (32 bits). SIN PROBAR en el juego.
// Config: net.mod.monos.ini (se crea al arrancar).
#include <mod/amlmod.h>
#include <mod/logger.h>
#include <mod/config.h>
#include <stdint.h>
#include <stdlib.h>
#include <math.h>

MYMODCFG(net.mod.monos, Monos en los Arboles, 0.2, Usuario)

struct Vec { float x, y, z; };
struct Pool { uint8_t* items; uint8_t* flags; int size; };
struct Vert { Vec pos, normal; uint8_t r, g, b, a; float u, v; };   // RxObjSpace3DVertex

static int   maxMonos, chance, count;
static float radius, height, size;
static Vec   monos[64];

static Pool **buildings, **dummies;
static void* (*PlayerPed)(int);
static Vec   (*PlayerPos)(int);
static void  (*RenderState)(int, void*);
static void* (*Transform)(Vert*, unsigned, void*, unsigned);
static int   (*Draw)(int, uint16_t*, int);
static int   (*End)();

// Arboles y palmeras: revisa y ajusta segun lo que veas en el juego
static bool IsTree(int id) {
    return (id >= 615 && id <= 624) || id == 641 || id == 645 || id == 648 || (id >= 654 && id <= 661);
}
static void Scan(Pool* pool, Vec me) {
    if (!pool) return;
    for (int i = 0; i < pool->size && count < maxMonos; ++i) {
        if (pool->flags[i] & 0x80) continue;
        uint8_t* e = pool->items + i * 0x38;            // CBuilding / CDummy
        if (!IsTree(*(uint16_t*)(e + 0x26))) continue;
        uint8_t* mat = *(uint8_t**)(e + 0x14);
        Vec t = *(Vec*)(mat ? mat + 0x30 : e + 0x04);
        float x = t.x - me.x, y = t.y - me.y;
        if (x * x + y * y > radius * radius) continue;
        if ((int)((i * 2654435761u >> 16) % 100) >= chance) continue;
        t.z += height;
        monos[count++] = t;
    }
}

// Caja: centro (x,y,z) y medio tamano (w,d,h), relativos al mono
static void Box(Vec o, float x, float y, float z, float w, float d, float h, int r, int g, int b) {
    static uint16_t idx[36] = { 0,1,3, 0,3,2, 4,6,7, 4,7,5, 0,4,5, 0,5,1,
                                2,3,7, 2,7,6, 0,2,6, 0,6,4, 1,5,7, 1,7,3 };
    Vert v[8] = {};
    for (int i = 0; i < 8; ++i) {
        v[i].pos.x = o.x + (x + (i & 1 ? w : -w)) * size;
        v[i].pos.y = o.y + (y + (i & 2 ? d : -d)) * size;
        v[i].pos.z = o.z + (z + (i & 4 ? h : -h)) * size;
        float light = i & 4 ? 1.0f : 0.6f;               // sombra abajo
        v[i].r = r * light; v[i].g = g * light; v[i].b = b * light; v[i].a = 255;
    }
    if (Transform(v, 8, nullptr, 0)) { Draw(3, idx, 36); End(); }
}
static void Monkey(Vec p, float t) {
    float s = sinf(t);
    p.z += fabsf(s) * 0.15f;                             // saltitos
    Box(p, 0, 0, 0,        .25f, .18f, .30f, 110, 70, 35);     // cuerpo
    Box(p, 0, .02f, .50f,  .22f, .20f, .20f, 120, 78, 40);     // cabeza
    Box(p, 0, .23f, .47f,  .15f, .03f, .13f, 215, 170, 125);   // cara
    for (int k = -1; k <= 1; k += 2) {
        Box(p, k * .07f, .27f, .53f,  .03f, .01f, .03f, 20, 15, 10);      // ojos
        Box(p, k * .27f, 0, .55f,     .06f, .03f, .08f, 190, 140, 100);   // orejas
        Box(p, k * .33f, .05f, .05f + k * s * .12f, .07f, .07f, .24f, 100, 62, 30);  // brazos
        Box(p, k * .14f, .08f, -.45f, .08f, .10f, .17f, 90, 55, 28);      // patas
    }
    Box(p, 0, -.32f, -.20f,        .05f, .15f, .05f, 100, 62, 30);        // cola
    Box(p, s * .05f, -.45f, 0,     .05f, .05f, .22f, 100, 62, 30);
}

static void Render() {
    static int frame = 0;
    if (!PlayerPed(-1)) return;
    if (frame++ % 30 == 0) {
        Vec me = PlayerPos(-1);
        count = 0;
        Scan(*buildings, me);
        Scan(*dummies, me);
    }
    RenderState(1, nullptr);          // sin textura
    RenderState(6, (void*)1);         // z-test
    RenderState(8, (void*)1);         // z-write
    RenderState(12, (void*)0);        // sin alfa
    RenderState(20, (void*)1);        // sin culling
    for (int i = 0; i < count; ++i) Monkey(monos[i], frame * 0.1f + i * 1.7f);
    RenderState(20, (void*)2);
    RenderState(12, (void*)1);
}

DECL_HOOKv(Effects) { Effects(); Render(); }
ON_MOD_LOAD() {
    if (!cfg->Bind("Enabled", true, "Monos")->GetBool()) return;
    maxMonos = cfg->Bind("Count", 12, "Monos")->GetInt();
    chance   = cfg->Bind("ChancePercent", 35, "Monos")->GetInt();
    size     = cfg->Bind("Size", 1.0f, "Monos")->GetFloat();
    radius   = cfg->Bind("DrawDistance", 80.0f, "Monos")->GetFloat();
    height   = cfg->Bind("Height", 5.0f, "Monos")->GetFloat();
    if (maxMonos > 64) maxMonos = 64;
    if (maxMonos < 0) maxMonos = 0;

    void* h = (void*)aml->GetLibHandle("libGTASA.so");
    if (!h) return;
    bool ok = true;
    #define SYM(var, name) do { uintptr_t a = (uintptr_t)aml->GetSym(h, name); \
        if (!a) { logger->Error("Falta %s", name); ok = false; } *(uintptr_t*)&var = a; } while (0)
    uintptr_t process;
    SYM(process,      "_Z13RenderEffectsv");
    SYM(buildings,    "_ZN6CPools16ms_pBuildingPoolE");
    SYM(dummies,      "_ZN6CPools13ms_pDummyPoolE");
    SYM(PlayerPed,    "_Z13FindPlayerPedi");
    SYM(PlayerPos,    "_Z15FindPlayerCoorsi");
    SYM(RenderState,  "_Z16RwRenderStateSet13RwRenderStatePv");
    SYM(Transform,    "_Z15RwIm3DTransformP18RxObjSpace3DVertexjP11RwMatrixTagj");
    SYM(Draw,         "_Z28RwIm3DRenderIndexedPrimitive15RwPrimitiveTypePti");
    SYM(End,          "_Z9RwIm3DEndv");
    if (ok) HOOK(Effects, process);
}
