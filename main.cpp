// ============================================================================
// THE SUNKEN SANCTUARY - Complete 2D Atmospheric Adventure Platformer for PS4
// Clean Modular Architecture (Part 1 of 2)
// ============================================================================
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sstream>
#include <math.h>
#include <orbis/Pad.h>
#include <orbis/UserService.h>
#include "../../_common/graphics.h"
#include "../../_common/log.h"
#include "ar_data.h"

extern "C" {
    int sceKernelUsleep(unsigned int microseconds);
#ifndef NO_AUDIO
    int sceAudioOutInit(void);
    int sceAudioOutOpen(int userId, int type, int index, unsigned int len, unsigned int freq, unsigned int param);
    int sceAudioOutOutput(int handle, const void *ptr);
    int sceAudioOutSetVolume(int handle, int flag, int *vol);
#endif
}

#ifdef NO_ARABIC
#define ARABIC_OK 0
#define AR(x) (-1)
#else
#define ARABIC_OK 1
#define AR(x) AR_##x
#endif

#define FW 1920
#define FH 1080
#define TILE 60
#define RCOLS 32
#define AREAS 5
#define COLS (RCOLS * AREAS)
#define ROWS 18
#define WW (COLS * TILE)
#define WH (ROWS * TILE)
#define PW 40
#define PH 56

#define MAX_ENEMIES 48
#define MAX_SHOTS 32
#define MAX_PWAVES 12
#define MAX_SHARDS 16
#define MAX_MPLAT 14
#define MAX_PARTS 180
#define MAX_BUBBLES 40
#define MAX_PLANTS 480
#define MAX_FIREFLIES 24
#define MAX_DIRTY 560

std::stringstream debugLogStream;
static Scene2D *scene;
static char level[ROWS][COLS + 1];
static int padHandle = -1, padUserID = 0;
static OrbisPadData padData;
#ifndef NO_AUDIO
static int audioHandle = -1;
#endif

// ============================================================================
// 1. SETTINGS MANAGER & SAVE SYSTEM (Persistent on PS4 /data/)
// ============================================================================
struct Settings {
    unsigned int magic;
    int grassDensity, worldDetails, waterAnim, particleFx, lightingQual, shadowQual; // 0..3
    int fpsLimit;     // 30 or 60
    int brightness;   // 50..150
    int masterVol, musicVol, sfxVol, ambVol; // 0..100
    int lang;         // 0=AR, 1=EN, 2=FR, 3=ES, 4=DE, 5=TR
};

struct SaveProgress {
    unsigned int magic;
    int hasSave;
    int areaReached;
    int shardsCollected;
    int hasTempleKey;
    int bossDefeated;
    int playerLevel, xp;
};

static Settings cfg;
static SaveProgress prog = {0x53533031u, 0, 0, 0, 0, 0, 1, 0};
static unsigned char brLUT[256];

static void rebuildBrightnessLUT() {
    int br = cfg.brightness < 50 ? 50 : (cfg.brightness > 150 ? 150 : cfg.brightness);
    for (int i = 0; i < 256; i++) {
        int v = (i * br) / 100;
        brLUT[i] = (unsigned char)(v > 255 ? 255 : v);
    }
}

static void resetSettings() {
    cfg.magic = 0x53433031u;
    cfg.grassDensity = 2; cfg.worldDetails = 3; cfg.waterAnim = 2;
    cfg.particleFx = 2; cfg.lightingQual = 2; cfg.shadowQual = 2;
    cfg.fpsLimit = 60; cfg.brightness = 100;
    cfg.masterVol = 85; cfg.musicVol = 75; cfg.sfxVol = 85; cfg.ambVol = 75;
    cfg.lang = 0;
    rebuildBrightnessLUT();
}

static void loadSettings() {
    resetSettings();
    FILE *f = fopen("/data/sunken_sanctuary_cfg.dat", "rb");
    if (!f) return;
    Settings tmp;
    if (fread(&tmp, sizeof(Settings), 1, f) == 1 && tmp.magic == 0x53433031u) cfg = tmp;
    fclose(f);
    rebuildBrightnessLUT();
}

static void saveSettings() {
    FILE *f = fopen("/data/sunken_sanctuary_cfg.dat", "wb");
    if (!f) return;
    fwrite(&cfg, sizeof(Settings), 1, f);
    fclose(f);
}

static void loadProgress() {
    FILE *f = fopen("/data/sunken_sanctuary_save.dat", "rb");
    if (!f) return;
    SaveProgress tmp;
    if (fread(&tmp, sizeof(SaveProgress), 1, f) == 1 && tmp.magic == 0x53533031u) prog = tmp;
    fclose(f);
}

static void saveProgress() {
    prog.hasSave = 1;
    FILE *f = fopen("/data/sunken_sanctuary_save.dat", "wb");
    if (!f) return;
    fwrite(&prog, sizeof(SaveProgress), 1, f);
    fclose(f);
}

// ============================================================================
// 2. LOCALIZATION (6 Languages: Arabic RTL + EN, FR, ES, DE, TR)
// ============================================================================
#define TEXT_LIST \
    X(T_TITLE,"THE SUNKEN SANCTUARY","LE SANCTUAIRE ENGLOUTI","EL SANTUARIO HUNDIDO","VERSUNKENES HEILIGTUM","BATIK TAPINAK",AR(TITLE)) \
    X(T_SUBTITLE,"TALE OF THE LEAF GUARDIAN","CONTE DU GARDIEN","CUENTO DEL GUARDIAN","SAGE DES WAECHTERS","YAPRAK MUHAFIZI",AR(SUBTITLE)) \
    X(T_PLAY,"NEW JOURNEY","NOUVELLE PARTIE","NUEVA PARTIDA","NEUES SPIEL","YENI OYUN",AR(PLAY)) \
    X(T_CONTINUE,"CONTINUE","CONTINUER","CONTINUAR","FORTSETZEN","DEVAM ET",AR(CONTINUE)) \
    X(T_SETTINGS,"SETTINGS","PARAMETRES","AJUSTES","EINSTELLUNGEN","AYARLAR",AR(SETTINGS)) \
    X(T_CREDITS,"CREDITS","CREDITS","CREDITOS","MITWIRKENDE","YAPIMCILAR",AR(CREDITS)) \
    X(T_EXIT,"EXIT","QUITTER","SALIR","BEENDEN","CIKIS",AR(EXIT)) \
    X(T_RESUME,"RESUME","REPRENDRE","REANUDAR","WEITER","DEVAM",AR(RESUME)) \
    X(T_MAP_QUEST,"MAP & QUESTS","CARTE & QUETES","MAPA Y MISIONES","KARTE & QUESTS","HARITA & GOREV",AR(MAP_QUEST)) \
    X(T_INV_STAT,"INVENTORY & STATUS","INVENTAIRE","INVENTARIO","INVENTAR","ENVANTER",AR(INV_STAT)) \
    X(T_QUIT_MENU,"MAIN MENU","MENU PRINCIPAL","MENU PRINCIPAL","HAUPTMENU","ANA MENU",AR(QUIT_MENU)) \
    X(T_B_SETTINGS,"SETTINGS","PARAMETRES","AJUSTES","EINSTELLUNGEN","AYARLAR",AR(B_SETTINGS)) \
    X(T_B_MAP,"WORLD MAP & QUESTS","CARTE DU MONDE","MAPA DEL MUNDO","WELTKARTE","DUNYA HARITASI",AR(B_MAP)) \
    X(T_B_INV,"INVENTORY & STATUS","INVENTAIRE","INVENTARIO","INVENTAR","ENVANTER",AR(B_INV)) \
    X(T_B_CREDITS,"CRAFTED WITH PASSION","CREE AVEC PASSION","HECHO CON PASION","MIT LEIDENSCHAFT","TUTKUYLA YAPILDI",AR(B_CREDITS)) \
    X(T_TAB_GFX,"GRAPHICS","GRAPHIQUES","GRAFICOS","GRAFIK","GRAFIK",AR(TAB_GFX)) \
    X(T_TAB_VID,"VIDEO","VIDEO","VIDEO","VIDEO","VIDEO",AR(TAB_VID)) \
    X(T_TAB_AUD,"AUDIO","AUDIO","AUDIO","AUDIO","SES",AR(TAB_AUD)) \
    X(T_TAB_LANG,"LANGUAGE","LANGUE","IDIOMA","SPRACHE","DIL",AR(TAB_LANG)) \
    X(T_G_GRASS,"GRASS DENSITY","DENSITE HERBE","DENSIDAD HIERBA","GRASDICHTE","CIM YOGUNLUGU",AR(G_GRASS)) \
    X(T_G_WORLD,"WORLD DETAILS","DETAILS MONDE","DETALLES MUNDO","WELTDETAILS","DUNYA DETAYI",AR(G_WORLD)) \
    X(T_G_WATER,"WATER ANIMATION","ANIMATION EAU","ANIMACION AGUA","WASSERANIMATION","SU ANIMASYONU",AR(G_WATER)) \
    X(T_G_PART,"PARTICLE EFFECTS","PARTICULES","PARTICULAS","PARTIKEL","PARCACIKLAR",AR(G_PART)) \
    X(T_G_LIGHT,"LIGHTING QUALITY","ECLAIRAGE","ILUMINACION","BELEUCHTUNG","ISIK KALITESI",AR(G_LIGHT)) \
    X(T_G_SHADOW,"SHADOW QUALITY","OMBRES","SOMBRAS","SCHATTEN","GOLGE KALITESI",AR(G_SHADOW)) \
    X(T_VLOW,"VERY LOW","TRES BAS","MUY BAJO","SEHR NIEDRIG","COK DUSUK",AR(VLOW)) \
    X(T_LOW,"LOW","BAS","BAJO","NIEDRIG","DUSUK",AR(LOW)) \
    X(T_MED,"MEDIUM","MOYEN","MEDIO","MITTEL","ORTA",AR(MED)) \
    X(T_ULTRA,"ULTRA","ULTRA","ULTRA","ULTRA","ULTRA",AR(ULTRA)) \
    X(T_V_FPS,"FRAME RATE","IMAGES/SEC","FPS","BILDRATE","FPS SINIRI",AR(V_FPS)) \
    X(T_V_BRIGHT,"BRIGHTNESS","LUMINOSITE","BRILLO","HELLIGKEIT","PARLAKLIK",AR(V_BRIGHT)) \
    X(T_V_RES,"RESOLUTION: 1080P TV","RES: 1080P TV","RES: 1080P TV","1080P TV","1080P TV",AR(V_RES)) \
    X(T_V_VSYNC,"V-SYNC: ON (PS4 HW)","V-SYNC: OUI","V-SYNC: SI","V-SYNC: AN","V-SYNC: ACIK",AR(V_VSYNC)) \
    X(T_A_MASTER,"MASTER VOLUME","VOLUME GENERAL","VOLUMEN GENERAL","GESAMT","ANA SES",AR(A_MASTER)) \
    X(T_A_MUSIC,"MUSIC VOLUME","MUSIQUE","MUSICA","MUSIK","MUZIK",AR(A_MUSIC)) \
    X(T_A_SFX,"SFX VOLUME","EFFETS","EFECTOS","EFFEKTE","EFEKTLER",AR(A_SFX)) \
    X(T_A_AMB,"AMBIENT VOLUME","AMBIANCE","AMBIENTE","UMGEBUNG","ORTAM SESI",AR(A_AMB)) \
    X(T_RESTORE,"RESTORE DEFAULTS","REINITIALISER","RESTAURAR","STANDARD","SIFIRLA",AR(RESTORE)) \
    X(T_BACK,"BACK","RETOUR","VOLVER","ZURUCK","GERI",AR(BACK)) \
    X(T_HINT_UI,"X: SELECT   O: BACK   L1/R1: TAB","X: CHOISIR  O: RETOUR  L1/R1: ONGLET","X: ELEGIR  O: VOLVER  L1/R1: TAB","X: WAHLEN  O: ZURUCK  L1/R1: TAB","X: SEC  O: GERI  L1/R1: SEKME",AR(HINT_UI)) \
    X(T_AREA0,"1. ANCIENT ENTRANCE","1. ENTREE ANCIENNE","1. ENTRADA ANTIGUA","1. ALTER EINGANG","1. ANTIK GIRIS",AR(AREA0)) \
    X(T_AREA1,"2. DROWNED FOREST","2. FORET NOYEE","2. BOSQUE HUNDIDO","2. ERTRUNKENER WALD","2. BATIK ORMAN",AR(AREA1)) \
    X(T_AREA2,"3. FLOODED PASSAGE","3. PASSAGE INONDE","3. PASAJE INUNDADO","3. FLUTPASSAGE","3. SULAR ALTINDA",AR(AREA2)) \
    X(T_AREA3,"4. FORGOTTEN TEMPLE","4. TEMPLE OUBLIE","4. TEMPLO OLVIDADO","4. TEMPEL","4. UNUTULMUS TAPINAK",AR(AREA3)) \
    X(T_AREA4,"5. GUARDIAN ARENA","5. ARENE DU GARDIEN","5. ARENA DEL GUARDIAN","5. WAECHTERARENA","5. MUHAFIZ ARENASI",AR(AREA4)) \
    X(T_BOSS,"THE DROWNED WARDEN","LE GARDIEN NOYE","EL GUARDIAN HUNDIDO","DER ERTRUNKENE","BATIK MUHAFIZ",AR(BOSS_NAME)) \
    X(T_VICTORY,"SANCTUARY CLEANSED!","SANCTUAIRE PURIFIE!","SANTUARIO PURIFICADO!","HEILIGTUM GEREINIGT!","TAPINAK KURTULDU!",AR(VICTORY)) \
    X(T_VIC_SUB,"THE DROWNED WARDEN HAS FALLEN!","LE GARDIEN EST VAINCU!","EL GUARDIAN CAYO!","DER WAECHTER FIEL!","MUHAFIZ YENILDI!",AR(VICTORY_SUB)) \
    X(T_DEFEAT,"CLAIMED BY THE DEPTHS...","ENGLOUTI PAR LES EAUX...","CAIDO EN LAS AGUAS...","IN DER TIEFE...","DERINLIKTE KAYBOLDU...",AR(DEFEAT)) \
    X(T_KEY_FND,"OBTAINED ANCIENT TEMPLE KEY!","CLE DU TEMPLE OBTENUE!","LLAVE DEL TEMPLO!","TEMPELSCHLUESSEL!","TAPINAK ANAHTARI!",AR(KEY_FOUND)) \
    X(T_GATE_OP,"GUARDIAN ARENA GATE OPENED!","PORTE DE L'ARENE OUVERTE!","PUERTA ABIERTA!","ARENATOR GEOEFFNET!","ARENA KAPISI ACILDI!",AR(GATE_OPEN)) \
    X(T_LORE0,"RUNE: SQUARE LIGHT, R2 HEAVY, L1 PARRY!","RUNE: CARRE LEGER, R2 LOURD, L1 PARADE!","RUNA: CUADRADO, R2 FUERTE, L1 PARRY!","RUNE: QUADRAT, R2, L1 PARADE!","RUN: KARE HAFIF, R2 AGIR, L1 SAVUNMA!",AR(LORE_0)) \
    X(T_LORE1,"RUNE: FIND THE TEMPLE KEY IN CRYSTAL CAVE!","RUNE: TROUVEZ LA CLE DU TEMPLE!","RUNA: BUSCA LA LLAVE EN LA CUEVA!","RUNE: FINDE DEN SCHLUESSEL!","RUN: KRISTAL MAGARADA ANAHTARI BUL!",AR(LORE_1)) \
    X(T_Q0,"MAIN QUEST: DEFEAT THE DROWNED WARDEN","QUETE: VAINCRE LE GARDIEN NOYE","MISION: DERROTAR AL GUARDIAN","QUEST: BESIEGE DEN WAECHTER","ANA GOREV: MUHAFIZI YEN",AR(QUEST_0)) \
    X(T_Q1,"SIDE QUEST: COLLECT 3 CRYSTAL SHARDS","QUETE SEC: 3 ECLATS DE CRISTAL","MISION SEC: 3 CRISTALES","NEBENQUEST: 3 KRISTALLE","YAN GOREV: 3 KRISTAL TOPLA",AR(QUEST_1))

enum {
#define X(id, en, fr, es, de, tr, ar) id,
    TEXT_LIST
#undef X
    T_COUNT
};
static const char *TXT_LANG[5][T_COUNT] = {
    {
#define X(id, en, fr, es, de, tr, ar) en,
        TEXT_LIST
#undef X
    }, {
#define X(id, en, fr, es, de, tr, ar) fr,
        TEXT_LIST
#undef X
    }, {
#define X(id, en, fr, es, de, tr, ar) es,
        TEXT_LIST
#undef X
    }, {
#define X(id, en, fr, es, de, tr, ar) de,
        TEXT_LIST
#undef X
    }, {
#define X(id, en, fr, es, de, tr, ar) tr,
        TEXT_LIST
#undef X
    }
};
static const int TXT_AR[T_COUNT] = {
#define X(id, en, fr, es, de, tr, ar) ar,
    TEXT_LIST
#undef X
};

// ============================================================================
// 3. GAME STATE, ENTITIES & MODULAR SYSTEMS
// ============================================================================
enum { S_MENU = 0, S_PLAY = 1, S_PAUSE = 2, S_SETTINGS = 3, S_MAP = 4, S_INV = 5, S_CREDITS = 6, S_VICTORY = 7 };
static int state = S_MENU, prevState = S_MENU;
static int menuSel = 0, pauseSel = 0, setTab = 0, setRow = 0;
static bool uiFull[2] = {true, true};

// Player Controller & Modular Abilities
struct Player {
    float x, y, vx, vy;
    float cpX, cpY;
    int hp, maxHp, mana, maxMana;
    int facing, jumpsLeft, coyote, wallLock;
    int dashTimer, dashCd, invuln;
    int atkType, atkTimer, atkCombo, atkCd; // 1=Light, 2=Heavy
    int parryTimer, parryCd;
    bool onGround, inWater, climbing;
    int animState, animTick;
};
static Player pl;

struct Ghost { float x, y; int life, dir; };
static Ghost ghosts[8];

// 4 Original Enemy Types (Independent AI)
enum { E_SPORE = 0, E_WRAITH = 1, E_SENTINEL = 2, E_JELLY = 3 };
struct Enemy {
    float x, y, vx, vy, minX, maxX, baseY;
    int kind, hp, maxHp, hurt, stun, timer, dir, aiState;
    bool active;
};
static Enemy enemies[MAX_ENEMIES]; static int enemyCount = 0;

// Boss Framework: THE DROWNED WARDEN (3 Phases + Dynamic Tide)
struct Boss {
    bool active, defeated;
    float x, y, vx, vy;
    int w, h, hp, maxHp, phase, hurt, stun, timer, introTimer, state, tideY;
};
static Boss boss;

struct Shot { float x, y, vx, vy; int kind; bool fromBoss, active; };
static Shot shots[MAX_SHOTS];

struct PWave { float x, y, vx; int dmg, life; bool active; };
static PWave pwaves[MAX_PWAVES];

struct Shard { short area, x, y; int kind; bool active; }; // 0=Crystal Shard, 1=Temple Key, 2=Spirit Heart
static Shard shards[MAX_SHARDS]; static int shardCount = 0;

struct MPlat { short area; float x, y, minX, maxX, vx; short w; };
static MPlat mplats[MAX_MPLAT]; static int mplatCount = 0;

struct Part { float x, y, vx, vy; short life, maxLife; unsigned char kind, sz; };
static Part parts[MAX_PARTS];

struct Bubble { float x, y, vy; unsigned char sz; };
static Bubble bubbles[MAX_BUBBLES];

struct Plant { short area, x, y; float ang, vel; unsigned char h, style, seed; signed char dBend[2]; bool drawn[2]; };
static Plant plants[MAX_PLANTS]; static int plantCount = 0;

struct Firefly { float x, y, vx, vy; unsigned char ph; };
static Firefly flies[MAX_FIREFLIES];

// World & Renderer State
static int curArea = 0, tick = 0, frameID = 0, shakeTimer = 0, shakeMag = 0, vibeTimer = 0;
static int toastTid = -1, toastTimer = 0, deadTimer = 0;
static bool templeGateOpen = false, switchHit = false;
static unsigned int rng = 54321;

struct Rect { int x, y, w, h; };
static Rect dirty[2][MAX_DIRTY];
static int dirtyCnt[2] = {0, 0}, bufArea[2] = {-1, -1};
static bool needFull[2] = {true, true}, hudNeed[2] = {false, false};
static char bufGrid[2][ROWS][RCOLS];
static bool bufHi[2][ROWS][RCOLS];
static int clipX0 = 0, clipY0 = 0, clipX1 = FW, clipY1 = FH;

static const int CS[16] = {256,237,181,98,0,-98,-181,-237,-256,-237,-181,-98,0,98,181,237};
static const int SN[16] = {0,98,181,237,256,237,181,98,0,-98,-181,-237,-256,-237,-181,-98};

static inline int iabs(int a) { return a < 0 ? -a : a; }
static inline int iclamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline int rnd(int n) { rng = rng * 1103515245u + 12345u; return (int)((rng >> 16) % (unsigned int)n); }
static inline Color mk(int r, int g, int b) { Color c = {brLUT[iclamp(r,0,255)], brLUT[iclamp(g,0,255)], brLUT[iclamp(b,0,255)]}; return c; }
static inline bool useAr() { return cfg.lang == 0 && ARABIC_OK; }

// ============================================================================
// 4. INPUT & RUMBLE MANAGER
// ============================================================================
struct Input {
    bool up, down, left, right, cross, circle, square, triangle, options, l1, r1, r2;
    bool crossNew, circleNew, squareNew, triNew, optNew, l1New, r1New, r2New;
    float anaX, anaY;
};
static Input in;
static bool pX=0, pO=0, pSq=0, pTr=0, pOp=0, pL1=0, pR1=0, pR2=0;
static int holdCnt[4] = {0,0,0,0};

static void triggerRumble(int frames, unsigned char lg, unsigned char sm) {
    if (padHandle < 0) return;
    OrbisPadVibeParam vp; memset(&vp, 0, sizeof(vp));
    unsigned char raw[2] = {lg, sm};
    memcpy(&vp, raw, sizeof(raw) <= sizeof(vp) ? sizeof(raw) : sizeof(vp));
    scePadSetVibration(padHandle, &vp);
    if (frames > vibeTimer) vibeTimer = frames;
}

static bool initPad() {
    if (scePadInit() != 0) return false;
    OrbisUserServiceInitializeParams param; param.priority = ORBIS_KERNEL_PRIO_FIFO_LOWEST;
    sceUserServiceInitialize(&param); sceUserServiceGetInitialUser(&padUserID);
    padHandle = scePadOpen(padUserID, 0, 0, NULL);
    return padHandle >= 0;
}

static void readInput() {
    scePadReadState(padHandle, &padData);
    unsigned int b = padData.buttons;
    int lx = (int)padData.leftStick.x - 128, ly = (int)padData.leftStick.y - 128;
    in.up = (b & ORBIS_PAD_BUTTON_UP) || ly < -55;
    in.down = (b & ORBIS_PAD_BUTTON_DOWN) || ly > 55;
    in.left = (b & ORBIS_PAD_BUTTON_LEFT) || lx < -55;
    in.right = (b & ORBIS_PAD_BUTTON_RIGHT) || lx > 55;
    in.anaX = (iabs(lx) > 22) ? iclamp(lx, -110, 110) / 110.0f : (in.right ? 1.0f : (in.left ? -1.0f : 0.0f));
    in.anaY = (iabs(ly) > 22) ? iclamp(ly, -110, 110) / 110.0f : (in.down ? 1.0f : (in.up ? -1.0f : 0.0f));
    in.cross = (b & ORBIS_PAD_BUTTON_CROSS) != 0; in.circle = (b & ORBIS_PAD_BUTTON_CIRCLE) != 0;
    in.square = (b & ORBIS_PAD_BUTTON_SQUARE) != 0; in.triangle = (b & ORBIS_PAD_BUTTON_TRIANGLE) != 0;
    in.options = (b & ORBIS_PAD_BUTTON_OPTIONS) != 0;
    in.l1 = (b & ORBIS_PAD_BUTTON_L1) != 0; in.r1 = (b & ORBIS_PAD_BUTTON_R1) != 0;
    in.r2 = ((b & ORBIS_PAD_BUTTON_R2) != 0) || (padData.analogButtons.r2 > 35);
    in.crossNew = in.cross && !pX; in.circleNew = in.circle && !pO; in.squareNew = in.square && !pSq;
    in.triNew = in.triangle && !pTr; in.optNew = in.options && !pOp;
    in.l1New = in.l1 && !pL1; in.r1New = in.r1 && !pR1; in.r2New = in.r2 && !pR2;
    pX=in.cross; pO=in.circle; pSq=in.square; pTr=in.triangle; pOp=in.options; pL1=in.l1; pR1=in.r1; pR2=in.r2;
    if (vibeTimer > 0 && --vibeTimer == 0 && padHandle >= 0) { OrbisPadVibeParam z; memset(&z, 0, sizeof(z)); scePadSetVibration(padHandle, &z); }
}

static bool navEv(int i, bool p) {
    if (!p) { holdCnt[i] = 0; return false; }
    holdCnt[i]++; return holdCnt[i] == 1 || (holdCnt[i] > 20 && ((holdCnt[i] - 20) % 6) == 0);
}

// ============================================================================
// 5. INDEPENDENT 4-CHANNEL AUDIO MANAGER (Master, Music, SFX, Ambient)
// ============================================================================
static int curSfx = -1, sfxPos = 0, sfxLen = 0, sfxPhase = 0, bgmSample = 0, hP1 = 0, hP2 = 0, dP = 0;
static unsigned int nzRng = 987654321u;

static void playMenuTone(int freq, int ms, int vol) {
#ifndef NO_AUDIO
    if (audioHandle < 0) return;
    int ev = (vol * cfg.masterVol * cfg.sfxVol) / 10000; if (ev <= 0) return;
    static short buf[512]; int tot = 48 * ms, ph = 0, done = 0;
    while (done < tot) {
        for (int i = 0; i < 256; i++) {
            int idx = done + i, s = 0;
            if (idx < tot) {
                if ((ph += freq) >= 48000) ph -= 48000;
                s = (((ph < 24000 ? ph : 48000 - ph) - 12000) * ev) / 12000;
                if (tot - idx < 1200) s = (s * (tot - idx)) / 1200;
            }
            buf[i * 2] = buf[i * 2 + 1] = (short)s;
        }
        sceAudioOutOutput(audioHandle, buf); done += 256;
    }
#else
    (void)freq; (void)ms; (void)vol;
#endif
}

static void initAudio() {
#ifndef NO_AUDIO
    sceAudioOutInit();
    audioHandle = sceAudioOutOpen(0xFF, 0, 0, 256, 48000, 1);
    if (audioHandle < 0) audioHandle = sceAudioOutOpen(padUserID, 0, 0, 256, 48000, 1);
    if (audioHandle >= 0) { int vol[8] = {32768,32768,32768,32768,32768,32768,32768,32768}; sceAudioOutSetVolume(audioHandle, 3, vol); }
#endif
}

// 0=nav, 1=ok, 2=back, 3=jump, 4=dash, 5=slash, 6=heavy, 7=parry, 8=hit, 9=hurt, 10=splash, 11=pickup
static void snd(int k) {
    if (state != S_PLAY) {
        if (k == 0) playMenuTone(820, 20, 14000);
        else if (k == 1) { playMenuTone(620, 28, 16000); playMenuTone(930, 44, 16000); }
        else playMenuTone(420, 36, 14000);
        return;
    }
    static const int LENS[12] = {1000,3200,2200,2400,2800,2000,3800,3400,4200,5600,3000,2600};
    curSfx = k; sfxPos = 0; sfxPhase = 0; sfxLen = LENS[iclamp(k, 0, 11)];
}

static void updateAudio() {
#ifndef NO_AUDIO
    if (audioHandle < 0 || state != S_PLAY) return;
    static short outBuf[512];
    static const int A_HB[5][4] = {{110,130,146,130},{98,123,130,110},{123,146,165,146},{92,110,123,98},{82,98,110,92}};
    static const int A_HH[5][4] = {{165,195,220,195},{146,185,195,165},{185,220,247,220},{138,165,185,146},{123,146,165,138}};
    int a = iclamp(curArea, 0, 4);
    int stepS = boss.active ? 4400 : (a == 2 ? 7200 : 6200);
    int mGain = (cfg.masterVol * cfg.musicVol) / 100;
    int aGain = (cfg.masterVol * cfg.ambVol) / 100;
    int sGain = (cfg.masterVol * cfg.sfxVol) / 100;
    int blocks = (cfg.fpsLimit == 30) ? 6 : 3;

    for (int blk = 0; blk < blocks; blk++) {
        for (int i = 0; i < 256; i++) {
            int mix = 0;
            if (mGain > 0) {
                int step = (bgmSample / stepS) & 15, inS = bgmSample % stepS, bar = (bgmSample / (stepS * 16)) & 3;
                bgmSample++; int m = 0;
                if ((step == 0 || step == 4 || step == 8 || (boss.active && step == 12)) && inS < 2800) {
                    int env = 2800 - inS; if ((dP += 64 + (env >> 6)) >= 48000) dP -= 48000;
                    m += ((dP < 24000 ? dP - 12000 : 36000 - dP) * env) / 4600;
                }
                int f1 = A_HB[a][bar], f2 = A_HH[a][bar];
                if ((hP1 += f1) >= 48000) hP1 -= 48000; if ((hP2 += f2) >= 48000) hP2 -= 48000;
                int v1 = hP1 < 24000 ? hP1 - 12000 : 36000 - hP1, v2 = hP2 < 24000 ? hP2 - 12000 : 36000 - hP2;
                int br = inS < (stepS / 2) ? inS : (stepS - inS);
                m += ((v1 + v2) * (1250 + br / 6)) / 10000;
                mix += (m * mGain) / 100;
            }
            if (aGain > 0) {
                nzRng = nzRng * 1664525u + 1013904223u;
                int amb = (((int)(nzRng >> 22) & 255) - 128) * (pl.inWater || a == 2 ? 7 : 3);
                mix += (amb * aGain) / 100;
            }
            if (curSfx >= 0) {
                int rem = sfxLen - sfxPos;
                if (rem <= 0) curSfx = -1;
                else {
                    int f = 440, vol = 13000;
                    if (curSfx == 3) f = 260 + (sfxPos >> 3);
                    else if (curSfx == 4) f = 560 - (sfxPos >> 4);
                    else if (curSfx == 5) { f = 420 + (sfxPos >> 4); vol = 12000; }
                    else if (curSfx == 6) { f = 190; vol = 16500; }
                    else if (curSfx == 7) { f = 980; vol = 15500; }
                    else if (curSfx == 8) { f = 220; vol = 15500; }
                    else if (curSfx == 9) { f = 140; vol = 16500; }
                    else if (curSfx == 10) { f = 320; vol = 12000; }
                    else if (curSfx == 11) { f = sfxPos < 1200 ? 740 : 1120; vol = 14500; }
                    if ((sfxPhase += f) >= 48000) sfxPhase -= 48000;
                    int s = (((sfxPhase < 24000 ? sfxPhase : 48000 - sfxPhase) - 12000) * vol) / 12000;
                    if (curSfx == 5 || curSfx == 6 || curSfx == 8 || curSfx == 9 || curSfx == 10) {
                        nzRng = nzRng * 1664525u + 1013904223u;
                        s += (((int)(nzRng >> 19) & 1023) - 512) * 6;
                    }
                    if (rem < 900) s = (s * rem) / 900;
                    if (sGain > 0) mix += (s * sGain) / 100;
                    sfxPos++;
                }
            }
            outBuf[i * 2] = outBuf[i * 2 + 1] = (short)iclamp(mix, -30000, 30000);
        }
        sceAudioOutOutput(audioHandle, outBuf);
    }
#endif
}

// ============================================================================
// 6. LEVEL MANAGER: THE SUNKEN SANCTUARY (5 Hand-Crafted Connected Areas)
// ============================================================================
static int baseCol = 0;
static void put(int r, int c, char ch) { int g = baseCol + c; if (r >= 0 && r < ROWS && g >= 0 && g < COLS) level[r][g] = ch; }
static void plat(int r, int a, int b) { for (int c = a; c <= b; c++) put(r, c, '#'); }
static void bridge(int r, int a, int b) { for (int c = a; c <= b; c++) put(r, c, '='); }
static void water(int r0, int r1, int a, int b) { for (int r = r0; r <= r1; r++) for (int c = a; c <= b; c++) put(r, c, '~'); }
static void currentR(int r0, int r1, int a, int b) { for (int r = r0; r <= r1; r++) for (int c = a; c <= b; c++) put(r, c, '>'); }
static void wall(int c, int r0, int r1) { for (int r = r0; r <= r1; r++) put(r, c, '#'); }
static void vine(int c, int r0, int r1) { for (int r = r0; r <= r1; r++) put(r, c, 'V'); }
static void addShard(int c, int r, int k) { if (shardCount < MAX_SHARDS) { int g = baseCol + c; shards[shardCount++] = {(short)(g / RCOLS), (short)((g % RCOLS) * TILE + 20), (short)(r * TILE + 18), k, true}; } }
static void addMPlat(int r, int a, int b, int wT, float spd) { if (mplatCount < MAX_MPLAT) { int g = baseCol + a; mplats[mplatCount++] = {(short)(g / RCOLS), (float)((g % RCOLS) * TILE), (float)(r * TILE), (float)((g % RCOLS) * TILE), (float)(((baseCol + b) % RCOLS) * TILE), spd, (short)(wT * TILE)}; } }
static void addE(int k, int c, int r, int a, int b) {
    if (enemyCount >= MAX_ENEMIES) return;
    Enemy &e = enemies[enemyCount++];
    e.kind = k; e.x = (float)((baseCol + c) * TILE + 8); e.y = e.baseY = (float)(r * TILE - 48);
    e.minX = (float)((baseCol + a) * TILE + 4); e.maxX = (float)((baseCol + b) * TILE + 12);
    e.dir = 1; e.vx = k == E_WRAITH ? 2.6f : (k == E_SENTINEL ? 1.8f : (k == E_SPORE ? 2.2f : 1.4f));
    e.vy = 0; e.maxHp = e.hp = (k == E_SENTINEL ? 5 : (k == E_WRAITH ? 3 : 2));
    e.hurt = e.stun = e.aiState = 0; e.timer = (c * 17) & 63; e.active = true;
}

static void populateEnvironment() {
    plantCount = 0;
    int per = cfg.grassDensity == 0 ? 0 : (cfg.grassDensity == 1 ? 1 : (cfg.grassDensity == 2 ? 2 : 3));
    if (per > 0) {
        for (int r = 2; r < ROWS; r++) for (int c = 1; c < COLS - 1; c++) {
            if (level[r][c] != '#' || level[r - 1][c] != '.') continue;
            if (cfg.grassDensity == 1 && (c & 1)) continue;
            for (int s = 0; s < per && plantCount < MAX_PLANTS; s++) {
                Plant &p = plants[plantCount++];
                p.area = (short)(c / RCOLS); p.x = (short)((c % RCOLS) * TILE + 10 + s * (50 / per));
                p.y = (short)(r * TILE); p.ang = p.vel = 0; p.h = (unsigned char)(12 + ((c * 3 + r * 5 + s * 7) % 7));
                p.style = (unsigned char)((c + r + s) % 3); p.seed = (unsigned char)((c * 7 + r * 3 + s) & 15);
                p.drawn[0] = p.drawn[1] = false; p.dBend[0] = p.dBend[1] = 99;
            }
        }
    }
    for (int i = 0; i < MAX_FIREFLIES; i++) {
        flies[i] = {(float)((i * 197 + 60) % (FW - 120) + 60), (float)(180 + ((i * 131 + 40) % 640)), ((i & 1) ? 0.5f : -0.5f), ((i & 2) ? 0.3f : -0.3f), (unsigned char)(i * 3)};
    }
    for (int i = 0; i < MAX_BUBBLES; i++) {
        bubbles[i] = {(float)((i * 97 + 80) % (FW - 160) + 80), (float)(620 + (i * 23) % 380), -0.8f - (i % 3) * 0.4f, (unsigned char)(4 + (i % 4))};
    }
}

static void buildSunkenSanctuary() {
    for (int r = 0; r < ROWS; r++) { memset(level[r], '.', COLS); level[r][COLS] = 0; level[r][0] = level[r][COLS - 1] = '#'; }
    memset(level[0], '#', COLS); memset(level[ROWS - 1], '#', COLS);
    enemyCount = shardCount = mplatCount = 0;
    templeGateOpen = (prog.hasTempleKey != 0); switchHit = false;

    // AREA 0: ANCIENT ENTRANCE (Spirit Tree, Lore Rune, Gentle Intro & Secret Upper Vine)
    baseCol = 0 * RCOLS;
    plat(15, 1, 9); put(14, 5, 'L'); // Lore stone 0
    water(15, 16, 10, 15); bridge(14, 9, 16);
    plat(13, 17, 23); addE(E_SPORE, 20, 13, 17, 23);
    vine(24, 7, 15); plat(7, 21, 25); addShard(22, 6, 0); // Secret Crystal Shard #1!
    plat(14, 25, 31);

    // AREA 1: DROWNED FOREST (Ancient Root Pier, Moving Root Platforms, Wraiths & Spore Stalkers)
    baseCol = 1 * RCOLS;
    water(15, 16, 4, 27);
    plat(14, 0, 5); bridge(13, 6, 12); addE(E_SPORE, 9, 13, 6, 12);
    addMPlat(12, 13, 19, 3, 2.1f); addE(E_WRAITH, 16, 8, 10, 23);
    plat(11, 22, 27); addShard(24, 10, 2); // Spirit Heart
    bridge(13, 28, 31);

    // AREA 2: FLOODED PASSAGE (Full Swimming, Water Currents '>', Abyss Jellies & Underwater Secret)
    baseCol = 2 * RCOLS;
    plat(13, 0, 3);
    water(10, 16, 4, 27); currentR(13, 15, 8, 17); // Underwater current pushing right!
    plat(10, 12, 16); // Submerged stone arch ceiling
    addE(E_JELLY, 11, 13, 7, 16); addE(E_JELLY, 21, 12, 17, 26);
    addShard(14, 15, 0); // Underwater Crystal Shard #2!
    plat(12, 28, 31);

    // AREA 3: FORGOTTEN TEMPLE (Crystal Cavern, Switch 'S', Temple Key & Locked Guardian Gate 'D')
    baseCol = 3 * RCOLS;
    plat(14, 0, 6); put(13, 3, 'R'); // Lore stone 1
    wall(11, 6, 13); wall(15, 6, 15); // Wall-jump crystal chimney
    plat(6, 15, 22); addE(E_SENTINEL, 18, 6, 15, 22); addShard(21, 5, 1); // ANCIENT TEMPLE KEY!
    plat(6, 3, 9); put(5, 6, 'S'); addShard(4, 5, 0); // Secret Crystal Shard #3 + Pressure Switch!
    plat(14, 16, 25); addE(E_SENTINEL, 19, 14, 16, 24);
    wall(27, 1, 12); for (int r = 13; r <= 16; r++) put(r, 27, 'D'); // Locked Guardian Gate!
    plat(14, 28, 31);

    // AREA 4: GUARDIAN ARENA (THE DROWNED WARDEN)
    baseCol = 4 * RCOLS;
    plat(15, 0, 3); plat(15, 28, 31);
    bridge(12, 4, 9); bridge(12, 22, 27); plat(8, 13, 18);
    water(16, 16, 4, 27);

    baseCol = 0;
    boss.active = false; boss.defeated = (prog.bossDefeated != 0);
    boss.w = 148; boss.h = 132; boss.x = 4 * FW + 1280; boss.y = 540;
    boss.vx = -3.8f; boss.vy = 0; boss.maxHp = boss.hp = 24;
    boss.phase = 1; boss.hurt = boss.stun = boss.timer = boss.introTimer = boss.state = 0;
    boss.tideY = 16 * TILE;
    for (int i = 0; i < MAX_SHOTS; i++) shots[i].active = false;
    for (int i = 0; i < MAX_PWAVES; i++) pwaves[i].active = false;
    populateEnvironment();
}

// ============================================================================
// 7. PHYSICS, WATER, COMBAT, ENEMY AI & BOSS FRAMEWORK
// ============================================================================
static inline char tileAt(int r, int c) { return (r < 0 || r >= ROWS || c < 0 || c >= COLS) ? '#' : level[r][c]; }
static inline char staticChar(int r, int c) { char ch = tileAt(r, c); return (ch == 'D' && templeGateOpen) ? '.' : ch; }
static inline bool hiAt(int r, int c) { return r > 0 && staticChar(r, c) == '#' && staticChar(r - 1, c) != '#'; }
static inline bool solidAt(int x, int y) {
    if (x < 0 || y < 0 || x / TILE >= COLS || y / TILE >= ROWS) return true;
    char ch = level[y / TILE][x / TILE];
    return ch == '#' || (ch == 'D' && !templeGateOpen);
}
static inline bool rectSolid(int x, int y, int w, int h) { return solidAt(x, y) || solidAt(x + w - 1, y) || solidAt(x, y + h - 1) || solidAt(x + w - 1, y + h - 1); }
static inline bool overlap(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh) { return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by; }

static void triggerShake(int f, int m) { if (f > shakeTimer) shakeTimer = f; if (m > shakeMag) shakeMag = m; }
static void showToast(int tid) { toastTid = tid; toastTimer = 180; hudNeed[0] = hudNeed[1] = true; }

static void spawnPart(float x, float y, float vx, float vy, int life, int sz, int kind) {
    if (cfg.particleFx == 0) return;
    for (int i = 0; i < MAX_PARTS; i++) if (parts[i].life <= 0) {
        parts[i] = {x, y, vx, vy, (short)life, (short)life, (unsigned char)kind, (unsigned char)sz}; return;
    }
}
static void spawnSplash(float x, float y, int n) {
    int cnt = (n * cfg.waterAnim) / 2; if (cnt < 2 && cfg.waterAnim > 0) cnt = 2;
    for (int i = 0; i < cnt; i++) spawnPart(x + rnd(24) - 12, y, (rnd(80) - 40) / 10.0f, -(25 + rnd(55)) / 10.0f, 24 + rnd(14), 5 + rnd(4), 2);
}
static void spawnShot(float x, float y, float vx, float vy, int kind, bool fromBoss) {
    for (int i = 0; i < MAX_SHOTS; i++) if (!shots[i].active) { shots[i] = {x, y, vx, vy, kind, fromBoss, true}; return; }
}

static void respawnPlayer() {
    pl.x = pl.cpX; pl.y = pl.cpY; pl.vx = pl.vy = 0;
    pl.hp = pl.maxHp; pl.mana = pl.maxMana; pl.invuln = 50;
    pl.dashTimer = pl.dashCd = pl.atkTimer = pl.parryTimer = 0; pl.jumpsLeft = 2;
    curArea = iclamp(((int)pl.x + PW / 2) / FW, 0, AREAS - 1);
    if (boss.active && !boss.defeated) { boss.hp = boss.maxHp; boss.phase = 1; boss.x = 4 * FW + 1280; boss.y = 540; }
    hudNeed[0] = hudNeed[1] = true;
}

static void hurtPlayer(int dmg, float kbDir) {
    if (pl.invuln > 0 || deadTimer > 0) return;
    if (pl.parryTimer > 0) {
        // Perfect Parry! Restores mana, stuns nearby foes, no damage!
        pl.parryTimer = 0; pl.mana = iclamp(pl.mana + 30, 0, pl.maxMana);
        snd(7); triggerShake(10, 6); triggerRumble(10, 140, 80);
        for (int i = 0; i < 12; i++) spawnPart(pl.x + 20, pl.y + 28, (rnd(100) - 50) / 8.0f, (rnd(100) - 50) / 8.0f, 20, 6, 3);
        hudNeed[0] = hudNeed[1] = true; return;
    }
    pl.hp -= dmg; pl.invuln = 55; pl.vx = kbDir * 7.0f; pl.vy = -8.5f;
    snd(9); triggerShake(12, 8); triggerRumble(14, 180, 90);
    hudNeed[0] = hudNeed[1] = true;
    if (pl.hp <= 0) { deadTimer = 50; pl.vx = pl.vy = 0; }
}

static void damageEnemy(Enemy &e, int dmg, bool isHeavy, float kbDir) {
    if (e.hurt > 0 || !e.active) return;
    if (e.kind == E_SENTINEL && !isHeavy && e.stun == 0 && (kbDir * e.dir < 0)) {
        snd(7); spawnPart(e.x + 22, e.y + 22, -kbDir * 5, -3, 18, 6, 3); return; // Shield blocks light front hits!
    }
    if (isHeavy) { dmg += 1; e.stun = 35; }
    e.hp -= dmg; e.hurt = 14; e.vx = kbDir * 5.0f;
    snd(8); triggerShake(6, 4); triggerRumble(8, 100, 50);
    for (int i = 0; i < 10; i++) spawnPart(e.x + 22, e.y + 24, (rnd(120) - 60) / 10.0f, -(rnd(60)) / 10.0f, 24, 5, 1);
    if (e.hp <= 0) {
        e.active = false; pl.mana = iclamp(pl.mana + 20, 0, pl.maxMana);
        prog.xp += 20; if (prog.xp >= prog.playerLevel * 60) { prog.xp = 0; prog.playerLevel++; pl.maxHp++; pl.hp = pl.maxHp; }
        hudNeed[0] = hudNeed[1] = true;
    }
}

static void damageBoss(int dmg, bool isHeavy) {
    if (boss.hurt > 0 || !boss.active || boss.defeated) return;
    boss.hp = iclamp(boss.hp - (isHeavy ? dmg + 1 : dmg), 0, boss.maxHp);
    boss.hurt = 18; snd(8); triggerShake(10, 7); triggerRumble(12, 160, 80);
    boss.phase = (boss.hp * 3 <= boss.maxHp) ? 3 : ((boss.hp * 3 <= boss.maxHp * 2) ? 2 : 1);
    for (int i = 0; i < 14; i++) spawnPart(boss.x + boss.w * 0.5f, boss.y + boss.h * 0.5f, (rnd(160) - 80) / 10.0f, -(rnd(80)) / 10.0f, 28, 6, 3);
    hudNeed[0] = hudNeed[1] = true;
    if (boss.hp <= 0) {
        boss.defeated = true; boss.active = false; prog.bossDefeated = 1; saveProgress();
        for (int i = 0; i < MAX_SHOTS; i++) shots[i].active = false;
        state = S_VICTORY; uiFull[0] = uiFull[1] = true; snd(11);
    }
}

static void updateGameplay() {
    pl.animTick++;
    if (shakeTimer > 0) shakeTimer--;
    if (toastTimer > 0 && --toastTimer == 0) hudNeed[0] = hudNeed[1] = true;
    if (pl.invuln > 0) pl.invuln--; if (pl.dashCd > 0) pl.dashCd--; if (pl.atkCd > 0) pl.atkCd--;
    if (pl.atkTimer > 0) pl.atkTimer--; if (pl.parryTimer > 0) pl.parryTimer--; if (pl.parryCd > 0) pl.parryCd--;
    for (int i = 0; i < 8; i++) if (ghosts[i].life > 0) ghosts[i].life--;

    // Particles & Underwater Bubbles
    for (int i = 0; i < MAX_PARTS; i++) {
        Part &p = parts[i]; if (p.life <= 0) continue; p.life--;
        p.x += p.vx; p.y += p.vy;
        if (p.kind == 2) p.vy += 0.35f; else { p.vx *= 0.92f; p.vy *= 0.92f; }
    }
    for (int i = 0; i < MAX_BUBBLES; i++) {
        bubbles[i].y += bubbles[i].vy;
        if (bubbles[i].y < 10 * TILE) bubbles[i].y = 16 * TILE;
    }
    for (int i = 0; i < MAX_FIREFLIES; i++) {
        Firefly &f = flies[i]; f.x += f.vx + SN[(tick / 9 + f.ph) & 15] / 256.0f * 0.7f; f.y += f.vy + CS[(tick / 11 + f.ph) & 15] / 256.0f * 0.5f;
        if (f.x < 50 || f.x > FW - 50) f.vx = -f.vx; if (f.y < 160 || f.y > FH - 160) f.vy = -f.vy;
    }

    // Moving Platforms
    for (int i = 0; i < mplatCount; i++) {
        MPlat &m = mplats[i]; if (m.area != curArea) continue;
        m.x += m.vx;
        if (m.x <= m.minX) { m.x = m.minX; m.vx = fabsf(m.vx); } else if (m.x >= m.maxX) { m.x = m.maxX; m.vx = -fabsf(m.vx); }
    }

    if (deadTimer > 0) { if (--deadTimer == 0) respawnPlayer(); return; }

    // Water & Vine detection
    char midTile = tileAt((int)(pl.y + PH * 0.5f) / TILE, (int)(pl.x + PW * 0.5f) / TILE);
    bool wasWater = pl.inWater;
    pl.inWater = (midTile == '~' || midTile == '>' || (curArea == 4 && pl.y + PH * 0.5f > boss.tideY));
    if (pl.inWater != wasWater) { spawnSplash(pl.x + PW * 0.5f, pl.y + PH * 0.5f, 10); snd(10); }
    pl.climbing = (midTile == 'V' && (in.up || in.down));

    // Combat Actions: Parry (L1), Light Attack (Square), Heavy Attack (R2), Special Spirit Wave (Triangle)
    if (in.l1New && pl.parryCd == 0) { pl.parryTimer = 16; pl.parryCd = 38; snd(7); }
    if (in.squareNew && pl.atkCd == 0) { pl.atkType = 1; pl.atkTimer = 14; pl.atkCd = 16; pl.atkCombo = (pl.atkCombo + 1) % 3; snd(5); }
    if (in.r2New && pl.atkCd == 0) { pl.atkType = 2; pl.atkTimer = 22; pl.atkCd = 30; pl.vx = pl.facing * 6.5f; snd(6); }
    if (in.triNew && pl.mana >= 30) {
        pl.mana -= 30; snd(6); hudNeed[0] = hudNeed[1] = true;
        for (int i = 0; i < MAX_PWAVES; i++) if (!pwaves[i].active) { pwaves[i] = {pl.x + (pl.facing > 0 ? PW : -16), pl.y + 14, pl.facing * 14.0f, 3, 42, true}; break; }
    }

    // Dash (Circle or R1)
    if ((in.circleNew || in.r1New) && pl.dashCd == 0) {
        pl.dashTimer = 11; pl.dashCd = 30; pl.vx = pl.facing * 15.5f; pl.vy = 0; snd(4);
    }

    // Movement & Physics
    bool wL = rectSolid((int)pl.x - 1, (int)pl.y, 1, PH), wR = rectSolid((int)pl.x + PW, (int)pl.y, 1, PH);
    if (in.anaX > 0.1f) pl.facing = 1; else if (in.anaX < -0.1f) pl.facing = -1;

    if (pl.dashTimer > 0) {
        pl.dashTimer--; pl.vy = 0;
        if ((pl.dashTimer & 1) == 0) for (int g = 0; g < 8; g++) if (ghosts[g].life <= 0) { ghosts[g] = {pl.x, pl.y, 10, pl.facing}; break; }
    } else if (pl.climbing) {
        pl.vx = in.anaX * 3.5f; pl.vy = in.anaY * 4.8f; pl.jumpsLeft = 2;
    } else if (pl.inWater) {
        pl.vx += in.anaX * 0.75f; pl.vx *= 0.88f; if (midTile == '>') pl.vx += 0.55f; // Water current!
        pl.vy += in.anaY * 0.75f + 0.12f; pl.vy *= 0.88f;
        if (in.crossNew) { pl.vy = -11.0f; spawnSplash(pl.x + 20, pl.y + 20, 6); snd(3); }
        pl.jumpsLeft = 2;
    } else {
        float maxS = 6.8f;
        if (pl.wallLock > 0) pl.wallLock--;
        else if (fabsf(in.anaX) > 0.1f) { pl.vx += in.anaX * (pl.onGround ? 1.4f : 0.85f); if (pl.vx > maxS) pl.vx = maxS; if (pl.vx < -maxS) pl.vx = -maxS; }
        else { float fr = pl.onGround ? 1.15f : 0.28f; pl.vx = pl.vx > fr ? pl.vx - fr : (pl.vx < -fr ? pl.vx + fr : 0); }
        pl.vy = pl.vy + 0.86f > 18.0f ? 18.0f : pl.vy + 0.86f;
        if (!pl.onGround && pl.vy > 3.0f && ((wL && in.anaX < -0.1f) || (wR && in.anaX > 0.1f))) pl.vy = 3.0f;
        if (pl.onGround) { pl.coyote = 6; pl.jumpsLeft = 2; } else if (pl.coyote > 0) pl.coyote--;
        if (in.crossNew) {
            if (pl.coyote > 0) { pl.vy = -16.4f; pl.coyote = 0; pl.jumpsLeft = 1; snd(3); }
            else if (wL || wR) { pl.vy = -15.8f; pl.vx = wL ? 8.0f : -8.0f; pl.wallLock = 9; pl.facing = wL ? 1 : -1; pl.jumpsLeft = 1; snd(3); }
            else if (pl.jumpsLeft > 0) { pl.vy = -15.2f; pl.jumpsLeft--; snd(3); for (int i = 0; i < 6; i++) spawnPart(pl.x + 20, pl.y + PH, (rnd(80)-40)/10.0f, 1.0f, 16, 5, 3); }
        }
        if (!in.cross && pl.vy < -6.0f) pl.vy = -6.0f;
    }

    pl.x += pl.vx;
    if (rectSolid((int)pl.x, (int)pl.y, PW, PH)) { pl.x = (float)(pl.vx > 0 ? ((((int)pl.x + PW - 1) / TILE) * TILE - PW) : ((((int)pl.x) / TILE + 1) * TILE)); pl.vx = 0; pl.dashTimer = 0; }
    float prevBot = pl.y + PH; pl.y += pl.vy; pl.onGround = false;
    if (rectSolid((int)pl.x, (int)pl.y, PW, PH)) {
        if (pl.vy > 0) { pl.y = (float)((((int)pl.y + PH - 1) / TILE) * TILE - PH); pl.onGround = true; }
        else if (pl.vy < 0) pl.y = (float)((((int)pl.y) / TILE + 1) * TILE);
        pl.vy = 0;
    }
    if (pl.vy >= 0 && !in.down) {
        int br = (int)(pl.y + PH) / TILE;
        if (br >= 0 && br < ROWS && (tileAt(br, (int)(pl.x + 6) / TILE) == '=' || tileAt(br, (int)(pl.x + PW - 6) / TILE) == '='))
            if (prevBot <= br * TILE + 10) { pl.y = (float)(br * TILE - PH); pl.vy = 0; pl.onGround = true; }
    }
    int areaX = curArea * FW;
    if (pl.vy >= 0) for (int i = 0; i < mplatCount; i++) {
        MPlat &m = mplats[i]; if (m.area == curArea && pl.x + PW > areaX + m.x + 2 && pl.x < areaX + m.x + m.w - 2 && prevBot <= m.y + 10 && pl.y + PH >= m.y) { pl.y = m.y - PH; pl.vy = 0; pl.onGround = true; pl.x += m.vx; }
    }

    // Grass interaction
    for (int i = 0; i < plantCount; i++) {
        Plant &p = plants[i]; if (p.area != curArea) continue;
        float w = SN[(tick / 12 + p.x / 60 + p.seed) & 15] / 256.0f * 2.0f;
        float dx = (pl.x - areaX + PW * 0.5f) - p.x, dy = (pl.y + PH) - p.y;
        if (fabsf(dx) < 42 && dy > -20 && dy < 32) p.vel += pl.vx * 0.35f;
        p.vel = (p.vel + (w - p.ang) * 0.18f) * 0.78f; p.ang = iclamp((int)((p.ang + p.vel) * 10), -120, 120) / 10.0f;
    }

    // Area transition & Checkpoints
    int newArea = iclamp(((int)pl.x + PW / 2) / FW, 0, AREAS - 1);
    if (newArea != curArea) {
        curArea = newArea; pl.cpX = (float)(curArea * FW + 90); pl.cpY = pl.y;
        if (curArea > prog.areaReached) { prog.areaReached = curArea; saveProgress(); }
        if (curArea == 4 && !boss.defeated && !boss.active) { boss.active = true; boss.introTimer = 70; hudNeed[0] = hudNeed[1] = true; }
    }

    // Shards, Key, Lore Runes & Puzzle Switch
    for (int i = 0; i < shardCount; i++) if (shards[i].active && shards[i].area == curArea && overlap((int)pl.x, (int)pl.y, PW, PH, areaX + shards[i].x, shards[i].y, 28, 28)) {
        shards[i].active = false; snd(11);
        if (shards[i].kind == 0) { prog.shardsCollected++; saveProgress(); }
        else if (shards[i].kind == 1) { prog.hasTempleKey = 1; templeGateOpen = true; showToast(T_KEY_FND); needFull[0] = needFull[1] = true; saveProgress(); }
        else if (pl.hp < pl.maxHp) pl.hp++;
        hudNeed[0] = hudNeed[1] = true;
    }
    int tc = (int)(pl.x + PW * 0.5f) / TILE, tr = (int)(pl.y + PH * 0.5f) / TILE;
    char chHere = tileAt(tr, tc);
    if (chHere == 'L' && toastTimer == 0) showToast(T_LORE0);
    if (chHere == 'R' && toastTimer == 0) showToast(T_LORE1);
    if (chHere == 'S' && !switchHit) { switchHit = true; templeGateOpen = true; showToast(T_GATE_OP); snd(11); needFull[0] = needFull[1] = true; }

    // Melee Attack Hitbox
    int atkX = pl.facing > 0 ? (int)pl.x + PW : (int)pl.x - (pl.atkType == 2 ? 78 : 54);
    int atkW = pl.atkType == 2 ? 78 : 54;
    bool hitting = (pl.atkTimer > 5);

    // Spirit Waves
    for (int i = 0; i < MAX_PWAVES; i++) if (pwaves[i].active) {
        PWave &w = pwaves[i]; w.x += w.vx; if (--w.life <= 0 || solidAt((int)w.x, (int)w.y)) { w.active = false; continue; }
        for (int j = 0; j < enemyCount; j++) if (enemies[j].active && overlap((int)w.x - 16, (int)w.y - 16, 32, 32, (int)enemies[j].x, (int)enemies[j].y, 44, 48)) { damageEnemy(enemies[j], w.dmg, true, w.vx > 0 ? 1 : -1); w.active = false; break; }
        if (w.active && boss.active && overlap((int)w.x - 16, (int)w.y - 16, 32, 32, (int)boss.x, (int)boss.y, boss.w, boss.h)) { damageBoss(w.dmg, true); w.active = false; }
    }

    // 4 Original Enemy AI Behaviors
    for (int i = 0; i < enemyCount; i++) {
        Enemy &e = enemies[i]; if (!e.active || (int)e.x / FW != curArea) continue;
        if (e.hurt > 0) e.hurt--; if (e.stun > 0) { e.stun--; continue; } e.timer++;
        float dx = pl.x - e.x, adx = fabsf(dx);
        if (e.kind == E_SPORE) {
            e.aiState = (adx < 220) ? 1 : 0; e.dir = dx >= 0 ? 1 : -1;
            if (e.aiState == 1) { e.x = iclamp((int)(e.x + e.dir * 2.2f), (int)e.minX, (int)e.maxX); if (e.timer % 75 == 0) spawnShot(e.x + 22, e.y + 12, e.dir * 5.0f, -2.0f, 0, false); }
        } else if (e.kind == E_WRAITH) {
            e.dir = dx >= 0 ? 1 : -1; e.x += e.vx * e.dir;
            if (e.x <= e.minX) { e.x = e.minX; e.dir = 1; } else if (e.x >= e.maxX) { e.x = e.maxX; e.dir = -1; }
            e.y = e.baseY + (SN[(e.timer / 4) & 15] * 38) / 256;
        } else if (e.kind == E_SENTINEL) {
            e.dir = dx >= 0 ? 1 : -1;
            if (adx > 130) e.x = iclamp((int)(e.x + e.dir * 1.6f), (int)e.minX, (int)e.maxX);
            if (e.timer % 85 == 0 && adx < 480) spawnShot(e.x + 22, e.y + 20, e.dir * 6.8f, 0, 1, false);
        } else { // Abyss Jelly
            e.x += e.vx * e.dir; if (e.x <= e.minX) { e.x = e.minX; e.dir = 1; } else if (e.x >= e.maxX) { e.x = e.maxX; e.dir = -1; }
            e.y = e.baseY + (SN[(e.timer / 6) & 15] * 48) / 256;
        }
        if (hitting && overlap(atkX, (int)pl.y, atkW, PH, (int)e.x, (int)e.y, 44, 48)) damageEnemy(e, pl.atkType == 2 ? 2 : 1, pl.atkType == 2, (float)pl.facing);
        if (e.active && overlap((int)pl.x + 4, (int)pl.y + 4, PW - 8, PH - 8, (int)e.x + 4, (int)e.y + 4, 36, 40)) hurtPlayer(1, dx >= 0 ? 1.0f : -1.0f);
    }

    // Projectiles (Parryable!)
    for (int i = 0; i < MAX_SHOTS; i++) if (shots[i].active) {
        Shot &s = shots[i]; s.x += s.vx; s.y += s.vy; if (s.kind == 0) s.vy += 0.12f;
        if (s.x < curArea * FW + TILE || s.x > (curArea + 1) * FW - TILE || s.y < TILE || s.y > FH - TILE || solidAt((int)s.x, (int)s.y)) { s.active = false; continue; }
        if (overlap((int)pl.x, (int)pl.y, PW, PH, (int)s.x - 12, (int)s.y - 12, 24, 24)) {
            if (pl.parryTimer > 0) { s.active = false; pl.mana = iclamp(pl.mana + 25, 0, pl.maxMana); snd(7); for (int k=0;k<MAX_PWAVES;k++) if(!pwaves[k].active){ pwaves[k]={pl.x,pl.y+16,-s.vx*1.5f,3,40,true}; break; } }
            else { s.active = false; hurtPlayer(1, s.vx >= 0 ? 1.0f : -1.0f); }
        }
    }

    // FIRST BOSS: THE DROWNED WARDEN (3 Phases + Rising Water Tide!)
    if (boss.active && !boss.defeated) {
        if (boss.introTimer > 0) { boss.introTimer--; triggerShake(2, 3); return; }
        if (boss.hurt > 0) boss.hurt--; boss.timer++;
        // Dynamic Water Tide: rises in Phase 2 & 3!
        int targetTide = boss.phase == 1 ? 16 * TILE : (boss.phase == 2 ? 14 * TILE : 13 * TILE);
        if (boss.tideY > targetTide) boss.tideY--;
        float spd = 0.9f + boss.phase * 0.35f;
        boss.x += boss.vx * spd;
        if (boss.x < 4 * FW + 260) { boss.x = 4 * FW + 260; boss.vx = 4.0f; }
        else if (boss.x > 4 * FW + 1500) { boss.x = 4 * FW + 1500; boss.vx = -4.0f; }
        boss.y = 320.0f + (SN[(boss.timer / (7 - boss.phase)) & 15] * (110 + boss.phase * 35)) / 256;

        // Phase-specific attack patterns
        if (boss.timer % (76 - boss.phase * 12) == 0) {
            float dir = pl.x < boss.x ? -1.0f : 1.0f;
            spawnShot(boss.x + 74, boss.y + 90, dir * 6.5f, 2.2f, 1, true);
            if (boss.phase >= 2) spawnShot(boss.x + 74, boss.y + 90, dir * 4.2f, -2.5f, 0, true);
            if (boss.phase == 3) spawnShot(boss.x + 74, boss.y + 90, 0, 6.2f, 1, true);
        }
        if (hitting && overlap(atkX, (int)pl.y, atkW, PH, (int)boss.x, (int)boss.y, boss.w, boss.h)) damageBoss(pl.atkType == 2 ? 2 : 1, pl.atkType == 2);
        if (overlap((int)pl.x + 4, (int)pl.y + 4, PW - 8, PH - 8, (int)boss.x + 14, (int)boss.y + 14, boss.w - 28, boss.h - 28)) hurtPlayer(1, pl.x < boss.x ? -1.0f : 1.0f);
    }
}
// ====== نهاية الجزء 1 (اكتب "الجزء الثاني" للحصول على الجزء 2 وإكمال main.cpp) ======
// ============================================================================
// THE SUNKEN SANCTUARY - Part 2 of 2: Renderer, Art, UI, Settings & main()
// ============================================================================

// ---------- Drawing Primitives & 6-Language Text ----------
static inline void setClip(int x, int y, int w, int h) {
    clipX0 = x < 0 ? 0 : x; clipY0 = y < 0 ? 0 : y;
    clipX1 = (x + w) > FW ? FW : (x + w); clipY1 = (y + h) > FH ? FH : (y + h);
}
static inline void resetClip() { clipX0 = 0; clipY0 = 0; clipX1 = FW; clipY1 = FH; }

static void fillRect(int x, int y, int w, int h, Color c) {
    if (w <= 0 || h <= 0) return;
    int x1 = x + w, y1 = y + h;
    if (x < clipX0) x = clipX0; if (y < clipY0) y = clipY0;
    if (x1 > clipX1) x1 = clipX1; if (y1 > clipY1) y1 = clipY1;
    for (int j = y; j < y1; j++) for (int i = x; i < x1; i++) scene->DrawPixel(i, j, c);
}

static void fillCircle(int cx, int cy, int r, Color c) {
    int r2 = r * r;
    for (int dy = -r; dy <= r; dy++) {
        int py0 = cy + dy; if (py0 < clipY0 || py0 >= clipY1) continue;
        for (int dx = -r; dx <= r; dx++) {
            int px0 = cx + dx;
            if (px0 >= clipX0 && px0 < clipX1 && dx * dx + dy * dy <= r2) scene->DrawPixel(px0, py0, c);
        }
    }
}

static void drawThickLine(int x0, int y0, int x1, int y1, int thick, Color c) {
    int dx = iabs(x1 - x0), dy = iabs(y1 - y0), steps = dx > dy ? dx : dy;
    if (steps <= 0) return;
    for (int i = 0; i <= steps; i += 2) {
        int x = x0 + ((x1 - x0) * i) / steps;
        int y = y0 + ((y1 - y0) * i) / steps;
        fillRect(x - thick / 2, y - thick / 2, thick, thick, c);
    }
}

static const unsigned char FONT[45][7] = {
    {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11},{0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E},{0x0E,0x11,0x10,0x10,0x10,0x11,0x0E},
    {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E},{0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F},{0x1F,0x10,0x10,0x1E,0x10,0x10,0x10},
    {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F},{0x11,0x11,0x11,0x1F,0x11,0x11,0x11},{0x0E,0x04,0x04,0x04,0x04,0x04,0x0E},
    {0x07,0x02,0x02,0x02,0x02,0x12,0x0C},{0x11,0x12,0x14,0x18,0x14,0x12,0x11},{0x10,0x10,0x10,0x10,0x10,0x10,0x1F},
    {0x11,0x1B,0x15,0x15,0x11,0x11,0x11},{0x11,0x11,0x19,0x15,0x13,0x11,0x11},{0x0E,0x11,0x11,0x11,0x11,0x11,0x0E},
    {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10},{0x0E,0x11,0x11,0x11,0x15,0x12,0x0D},{0x1E,0x11,0x11,0x1E,0x14,0x12,0x11},
    {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E},{0x1F,0x04,0x04,0x04,0x04,0x04,0x04},{0x11,0x11,0x11,0x11,0x11,0x11,0x0E},
    {0x11,0x11,0x11,0x11,0x11,0x0A,0x04},{0x11,0x11,0x11,0x15,0x15,0x15,0x0A},{0x11,0x11,0x0A,0x04,0x0A,0x11,0x11},
    {0x11,0x11,0x11,0x0A,0x04,0x04,0x04},{0x1F,0x01,0x02,0x04,0x08,0x10,0x1F},{0x0E,0x11,0x13,0x15,0x19,0x11,0x0E},
    {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E},{0x0E,0x11,0x01,0x02,0x04,0x08,0x1F},{0x1F,0x02,0x04,0x02,0x01,0x11,0x0E},
    {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02},{0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E},{0x06,0x08,0x10,0x1E,0x11,0x11,0x0E},
    {0x1F,0x01,0x02,0x04,0x08,0x08,0x08},{0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E},{0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C},
    {0x00,0x04,0x04,0x00,0x04,0x04,0x00},{0x00,0x00,0x00,0x1F,0x00,0x00,0x00},{0x02,0x04,0x08,0x10,0x08,0x04,0x02},
    {0x08,0x04,0x02,0x01,0x02,0x04,0x08},{0x00,0x00,0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x00,0x00,0x00,0x0C,0x0C},
    {0x04,0x04,0x04,0x04,0x04,0x00,0x04},{0x00,0x00,0x00,0x00,0x0C,0x04,0x08},{0x0E,0x11,0x01,0x02,0x04,0x00,0x04}
};

static int glyphIndex(char ch) {
    if (ch >= 'A' && ch <= 'Z') return ch - 'A';
    if (ch >= 'a' && ch <= 'z') return ch - 'a';
    if (ch >= '0' && ch <= '9') return 26 + ch - '0';
    static const char *sym = ":-<> .!,?";
    for (int i = 0; sym[i]; i++) if (ch == sym[i]) return 36 + i;
    return 40;
}

static void drawText(int x, int y, const char *s, int sc, Color c) {
    for (; *s; s++, x += 6 * sc) {
        int g = glyphIndex(*s); if (g == 40) continue;
        for (int r = 0; r < 7; r++)
            for (int col = 0; col < 5; col++)
                if (FONT[g][r] & (0x10 >> col)) fillRect(x + col * sc, y + r * sc, sc, sc, c);
    }
}
static int textWidth(const char *s, int sc) { int n = (int)strlen(s); return n > 0 ? n * 6 * sc - sc : 0; }
static void drawTextC(int cx, int y, const char *s, int sc, Color c) { drawText(cx - textWidth(s, sc) / 2, y, s, sc, c); }

static int arW(int id) {
#if ARABIC_OK
    return id >= 0 ? AR_IMGS[id].w : 0;
#else
    (void)id; return 0;
#endif
}
static int arH(int id) {
#if ARABIC_OK
    return id >= 0 ? AR_IMGS[id].h : 0;
#else
    (void)id; return 0;
#endif
}
static void drawArCols(int id, int x, int y, int c0, int c1, Color col) {
#if ARABIC_OK
    if (id < 0) return;
    const ArImg &im = AR_IMGS[id]; int rb = (im.w + 7) / 8;
    if (c0 < 0) c0 = 0; if (c1 > im.w) c1 = im.w;
    for (int cx = c0; cx < c1; cx++)
        for (int ry = 0; ry < im.h; ry++)
            if (im.bits[ry * rb + (cx >> 3)] & (0x80 >> (cx & 7))) scene->DrawPixel(x + cx, y + ry, col);
#else
    (void)id; (void)x; (void)y; (void)c0; (void)c1; (void)col;
#endif
}
static const char *getLocStr(int tid) { int li = iclamp(cfg.lang - 1, 0, 4); return TXT_LANG[li][tid]; }
static void drawLabel(int tid, int cx, int by, int bh, int sc, Color c) {
    if (useAr() && TXT_AR[tid] >= 0) { int id = TXT_AR[tid]; drawArCols(id, cx - arW(id) / 2, by + (bh - arH(id)) / 2, 0, arW(id), c); }
    else drawTextC(cx, by + (bh - 7 * sc) / 2, getLocStr(tid), sc, c);
}

// ============================================================================
// 8. ORIGINAL PROTAGONIST RENDERER: SYLVAN (Leaf-Masked Spirit Guardian)
// ============================================================================
static void drawSylvan(int x, int y, int ps, int dirFace, bool walking) {
    static const char *SPR[28] = {
        ".......KK..KK.......",
        "......KLLKKLLK......",
        "....KKLllKKllLKK....",
        "...KLLlLLWWLLlLLK...",
        "...KLlLWWWWWWLlLK...",
        "....KLWWKWWKWWLK....",
        "....KLWWKWWKWWLK....",
        ".....KWWWWWWWWK.....",
        ".....KKWWWWWWKK.....",
        "....KDDDDDDDDDDK....",
        "...KDDdDDDDDDdDDK...",
        "..KDDdDDLLLLDDdDDK..",
        "..KDDdDLllllLDdDDK..",
        ".KDDdDDLLllLLDDdDDK.",
        ".KDDdDDLLllLLDDdDDK.",
        ".KDDdDDLLllLLDDdDDK.",
        "..KDDdDLLllLLDdDDK..",
        "..KDDdDLLllLLDdDDK..",
        "..KDDdDLlKKlLDdDDK..",
        "..KDDdDLlKKlLDdDDK..",
        "...KDDKLL..LLKDDK...",
        "...KDDKLL..LLKDDK...",
        "....KKKLL..LLKKK....",
        "......KLL..LLK......",
        "......KDD..DDK......",
        "......KDD..DDK......",
        ".....KDDK..KDDK.....",
        ".....KKKK..KKKK....."
    };
    int bob = walking && ((pl.animTick / 6) & 1) ? -2 : 0;
    for (int r = 0; r < 28; r++) {
        for (int c = 0; c < 20; c++) {
            char ch = SPR[r][c]; if (ch == '.') continue;
            int dc = dirFace >= 0 ? c : (19 - c);
            int legOff = (r >= 22 && walking) ? (((pl.animTick / 6) & 1) ? (c < 10 ? -2 : 2) : (c < 10 ? 2 : -2)) : 0;
            Color col = mk(255,255,255);
            if (ch == 'K') col = mk(14, 18, 22);
            else if (ch == 'W') col = mk(242, 246, 238);
            else if (ch == 'L') col = mk(132, 188, 126);
            else if (ch == 'l') col = mk(88, 142, 86);
            else if (ch == 'D') col = mk(34, 62, 54);
            else if (ch == 'd') col = mk(52, 88, 76);
            fillRect(x + dc * ps + legOff, y + r * ps + bob, ps, ps, col);
        }
    }
}

// ============================================================================
// 9. ATMOSPHERIC ENVIRONMENTS (5 Hand-Crafted Areas of The Sunken Sanctuary)
// ============================================================================
static void drawPlantTuft(int bx, int by, int h, int bend, int area, int st) {
    Color dC = area == 3 ? mk(42,135,118) : (area == 4 ? mk(92,48,108) : mk(32,126,74));
    Color mC = area == 3 ? mk(105,235,205) : (area == 4 ? mk(185,95,165) : mk(92,208,128));
    Color tC = st == 0 ? mk(145,245,255) : mk(255,235,125);
    for (int b = -1; b <= 1; b++) {
        int ox = bx + b * 5, bh = h - (b ? 2 : 0), sh = bh / 2, off = bend / 2 + b;
        fillRect(ox - 1, by - sh, 3, sh, dC); fillRect(ox - 1 + off, by - bh, 3, bh - sh, mC);
        if (b == 0 && cfg.worldDetails >= 2) fillRect(ox - 2 + off, by - bh - 4, 4, 4, tC);
    }
}

static void drawTileCell(int r, int cx, char ch, bool hi) {
    int x = cx * TILE, y = r * TILE;
    static const int MC[5][3] = {{42,58,64},{54,48,66},{32,68,78},{48,34,68},{44,32,62}};
    static const int TC[5][3] = {{82,198,136},{115,196,122},{72,188,185},{98,232,198},{188,104,162}};
    int a = iclamp(curArea, 0, 4);
    if (ch == '#') {
        fillRect(x, y, TILE, TILE, mk(MC[a][0], MC[a][1], MC[a][2]));
        if (cfg.worldDetails >= 1) fillRect(x + 6, y + 14, TILE - 12, TILE - 22, mk(MC[a][0] + 18, MC[a][1] + 18, MC[a][2] + 22));
        if (hi) {
            fillRect(x, y, TILE, 10, mk(TC[a][0], TC[a][1], TC[a][2]));
            if (cfg.worldDetails >= 2) { fillRect(x + 8, y + 10, 12, 4, mk(TC[a][0], TC[a][1], TC[a][2])); fillRect(x + 36, y + 10, 14, 5, mk(TC[a][0], TC[a][1], TC[a][2])); }
        }
        if (cfg.shadowQual >= 2) fillRect(x, y + TILE - 6, TILE, 6, mk(MC[a][0] / 2, MC[a][1] / 2, MC[a][2] / 2));
    } else if (ch == '=') {
        // Ornate Arched Bridge
        fillRect(x, y, TILE, 12, mk(52, 74, 82)); fillRect(x, y, TILE, 4, mk(125, 198, 186));
        if (cfg.worldDetails >= 2) {
            fillRect(x + 6, y - 16, 4, 16, mk(38, 56, 64)); fillRect(x + 50, y - 16, 4, 16, mk(38, 56, 64));
            fillRect(x, y - 16, TILE, 4, mk(72, 112, 118));
        }
    } else if (ch == '~' || ch == '>') {
        fillRect(x, y, TILE, TILE, ch == '>' ? mk(24, 116, 152) : mk(22, 92, 128));
        if (r > 0 && tileAt(r - 1, curArea * RCOLS + cx) != '~' && tileAt(r - 1, curArea * RCOLS + cx) != '>')
            fillRect(x, y, TILE, 7, mk(128, 232, 245));
    } else if (ch == 'V') {
        fillRect(x + 26, y, 8, TILE, mk(52, 148, 86));
        fillRect(x + 20, y + 14, 8, 6, mk(88, 198, 115)); fillRect(x + 34, y + 36, 8, 6, mk(88, 198, 115));
    } else if (ch == 'L' || ch == 'R') {
        fillRect(x + 14, y + 16, 32, 44, mk(62, 76, 88)); fillRect(x + 20, y + 24, 20, 6, mk(115, 245, 235));
        fillRect(x + 20, y + 36, 20, 6, mk(115, 245, 235));
    } else if (ch == 'S') {
        fillRect(x + 12, y + 40, 36, 20, switchHit ? mk(85,245,165) : mk(235,88,92));
    } else if (ch == 'D' && !templeGateOpen) {
        fillRect(x + 14, y, 32, TILE, mk(68, 84, 102)); fillRect(x + 22, y + 12, 16, 36, mk(145, 235, 225));
    }
}

static void paintAreaBackground() {
    if (curArea == 0) {
        // AREA 0: ANCIENT ENTRANCE - Luminous Blue Spirit Tree & Light Beams
        fillRect(0,0,FW,320,mk(14,28,52)); fillRect(0,320,FW,340,mk(22,52,86)); fillRect(0,660,FW,420,mk(16,36,54));
        if (cfg.lightingQual >= 1) {
            for (int i = 0; i < 4; i++) fillRect(240 + i * 380, 60, 72, 780, mk(28, 72, 112));
        }
        // Giant Glowing Spirit Tree on right side
        if (cfg.worldDetails >= 1) {
            fillRect(1340, 420, 76, 480, mk(26, 68, 88)); fillRect(1358, 420, 26, 480, mk(58, 148, 178));
            fillCircle(1378, 390, 128, mk(46, 158, 212)); fillCircle(1395, 360, 88, mk(135, 228, 255));
            if (cfg.lightingQual >= 2) fillCircle(1378, 740, 36, mk(155, 242, 255));
        }
    } else if (curArea == 1) {
        // AREA 1: DROWNED FOREST - Giant Purple-Moss Root Tree & Warm Mist
        fillRect(0,0,FW,360,mk(158,196,172)); fillRect(0,360,FW,300,mk(108,162,148)); fillRect(0,660,FW,420,mk(44,78,74));
        if (cfg.lightingQual >= 1) fillCircle(960, 240, 190, mk(232,245,205));
        if (cfg.worldDetails >= 1) {
            // Massive Root Trunk Arch
            fillRect(720, 120, 480, 560, mk(76, 64, 96));
            drawThickLine(760, 440, 240, 740, 68, mk(68, 58, 86));
            drawThickLine(1160, 440, 1680, 740, 68, mk(68, 58, 86));
            if (cfg.lightingQual >= 2) {
                fillCircle(780, 520, 14, mk(255,212,95)); fillCircle(1140, 520, 14, mk(255,212,95)); fillCircle(960, 460, 14, mk(255,212,95));
            }
        }
    } else if (curArea == 2) {
        // AREA 2: FLOODED PASSAGE - Sunken Teal Stone Arches & Underwater Rays
        fillRect(0,0,FW,300,mk(16,48,64)); fillRect(0,300,FW,340,mk(24,78,94)); fillRect(0,640,FW,440,mk(16,58,76));
        if (cfg.worldDetails >= 1) for (int i = 0; i < 5; i++) {
            int x = 110 + i * 380;
            fillRect(x, 160, 54, 680, mk(34, 98, 108)); fillRect(x + 150, 160, 54, 680, mk(34, 98, 108));
            fillRect(x, 160, 204, 44, mk(44, 122, 132));
            if (cfg.worldDetails >= 2) fillRect(x + 74, 240, 32, 600, mk(68, 196, 198));
        }
    } else if (curArea == 3) {
        // AREA 3: FORGOTTEN TEMPLE - Dark Violet Cavern & Giant Glowing Crystals
        fillRect(0,0,FW,320,mk(20,14,36)); fillRect(0,320,FW,340,mk(44,24,74)); fillRect(0,660,FW,420,mk(26,16,44));
        if (cfg.worldDetails >= 1) for (int i = 0; i < 4; i++) {
            int cx = 180 + i * 440;
            fillRect(cx + 24, 300, 44, 280, mk(62, 205, 178)); fillRect(cx + 34, 300, 16, 280, mk(168, 255, 238));
            if (cfg.worldDetails >= 2) { fillRect(cx - 10, 390, 32, 190, mk(46, 168, 148)); fillRect(cx + 72, 370, 32, 210, mk(52, 188, 162)); }
        }
    } else {
        // AREA 4: GUARDIAN ARENA - Magenta/Violet Vaulted Cavern & Ancient Webs
        fillRect(0,0,FW,320,mk(38,24,68)); fillRect(0,320,FW,360,mk(78,44,104)); fillRect(0,680,FW,400,mk(26,22,52));
        if (cfg.worldDetails >= 1) {
            for (int i = 0; i < 5; i++) fillRect(220 + i * 360, 100, 62, 740, mk(46, 36, 84));
            if (cfg.worldDetails >= 2) {
                drawThickLine(120, 120, 960, 460, 3, mk(142, 118, 168));
                drawThickLine(1800, 120, 960, 460, 3, mk(142, 118, 168));
            }
        }
    }
}

static void restoreRect(int b, int x, int y, int w, int h, bool det) {
    if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; }
    if (x + w > FW) w = FW - x; if (y + h > FH) h = FH - y; if (w <= 0 || h <= 0) return;
    setClip(x, y, w, h); paintAreaBackground();
    for (int r = y / TILE; r <= (y + h - 1) / TILE; r++)
        for (int c = x / TILE; c <= (x + w - 1) / TILE; c++)
            if (bufGrid[b][r][c] != '.') drawTileCell(r, c, bufGrid[b][r][c], bufHi[b][r][c]);
    if (det) {
        for (int i = 0; i < plantCount; i++) {
            Plant &p = plants[i];
            if (p.area == bufArea[b] && p.x + 16 >= clipX0 && p.x - 16 <= clipX1 && p.y >= clipY0 && p.y - p.h - 6 <= clipY1) {
                drawPlantTuft(p.x, p.y, p.h, (int)p.ang, curArea, p.style); p.drawn[b] = true; p.dBend[b] = (signed char)p.ang;
            }
        }
    }
    resetClip();
}
static inline void addDirty(int b, int x, int y, int w, int h) { if (dirtyCnt[b] < MAX_DIRTY) dirty[b][dirtyCnt[b]++] = {x, y, w, h}; }

// ---------- Enemies & The Drowned Warden Boss Renderer ----------
static void drawEnemy(const Enemy &e, int sx, int sy) {
    bool fl = (e.hurt & 2) != 0;
    if (e.kind == E_SPORE) {
        fillRect(sx + 6, sy + 18, 32, 30, fl ? mk(255,255,255) : mk(198,215,178));
        fillCircle(sx + 22, sy + 14, 20, mk(168, 52, 92));
        fillRect(sx + 12, sy + 24, 6, 6, mk(255,235,95)); fillRect(sx + 26, sy + 24, 6, 6, mk(255,235,95));
    } else if (e.kind == E_WRAITH) {
        fillCircle(sx + 22, sy + 18, 18, fl ? mk(255,255,255) : mk(82,195,212));
        fillRect(sx + 8, sy + 20, 28, 26, mk(46,132,158));
        fillRect(sx + 13, sy + 14, 6, 8, mk(255,255,255)); fillRect(sx + 25, sy + 14, 6, 8, mk(255,255,255));
    } else if (e.kind == E_SENTINEL) {
        fillRect(sx + 4, sy, 36, 48, fl ? mk(255,255,255) : mk(68,86,108));
        fillRect(e.dir > 0 ? sx + 34 : sx - 6, sy + 6, 12, 36, mk(135,218,225)); // Crystal Shield
        fillRect(sx + 14, sy + 12, 16, 6, mk(255,195,85));
    } else { // Abyss Jelly
        fillCircle(sx + 22, sy + 16, 18, fl ? mk(255,255,255) : mk(198,96,215));
        int sw = ((tick / 6) & 1) ? 4 : -4;
        fillRect(sx + 10 + sw, sy + 30, 4, 18, mk(135,235,255)); fillRect(sx + 20 - sw, sy + 30, 4, 20, mk(135,235,255)); fillRect(sx + 30 + sw, sy + 30, 4, 18, mk(135,235,255));
    }
}

static void drawDrownedWarden(int bx, int by) {
    bool fl = (boss.hurt & 2) != 0;
    int cx = bx + boss.w / 2, cy = by + boss.h / 2;
    int sway = SN[(tick / 5) & 15] / 12;
    // 6 Long Articulated Coral-Spider Guardian Legs (Inspired by Image 1!)
    Color legC = fl ? mk(255,255,255) : mk(238, 138, 142);
    for (int k = 0; k < 3; k++) {
        int dy = (k - 1) * 34;
        drawThickLine(cx - 20, cy + dy, cx - 150, cy - 80 + k * 45 + sway, 10, legC);
        drawThickLine(cx - 150, cy - 80 + k * 45 + sway, cx - 230, cy + 120 + k * 15, 8, mk(198, 96, 112));
        drawThickLine(cx + 20, cy + dy, cx + 150, cy - 80 + k * 45 - sway, 10, legC);
        drawThickLine(cx + 150, cy - 80 + k * 45 - sway, cx + 230, cy + 120 + k * 15, 8, mk(198, 96, 112));
    }
    // Glowing Core Aura + Armored Shell + Cyan Crystal Spines
    if (cfg.lightingQual >= 2) fillCircle(cx, cy, 74, boss.phase == 3 ? mk(225,65,105) : mk(115,65,135));
    fillCircle(cx, cy, 58, fl ? mk(255,255,255) : mk(242, 132, 138));
    fillCircle(cx, cy - 12, 34, mk(255, 178, 168));
    fillRect(cx - 32, cy - 68, 10, 34, mk(92, 238, 245)); fillRect(cx + 22, cy - 68, 10, 34, mk(92, 238, 245));
    fillCircle(cx - 18, cy + 8, 9, mk(24, 18, 36)); fillCircle(cx + 18, cy + 8, 9, mk(24, 18, 36));
    fillCircle(cx - 16, cy + 6, 4, mk(115, 248, 255)); fillCircle(cx + 20, cy + 6, 4, mk(115, 248, 255));
}

// ---------- HUD & Main Game Renderer ----------
static void drawHUD(int b) {
    // Health Orbs (Top Left)
    for (int i = 0; i < pl.maxHp; i++) {
        int hx = 46 + i * 38, hy = 30;
        fillCircle(hx, hy, 13, mk(22,26,38));
        fillCircle(hx, hy, 9, i < pl.hp ? mk(242, 118, 132) : mk(54, 48, 68));
    }
    // Spirit Mana Bar
    fillRect(34, 56, 204, 16, mk(22,26,38));
    fillRect(36, 58, (pl.mana * 200) / pl.maxMana, 12, mk(112, 238, 198));
    // Shards & Key
    char sb[40]; sprintf(sb, "SHARDS:%d/3  LV%d%s", prog.shardsCollected, prog.playerLevel, prog.hasTempleKey ? "  KEY" : "");
    drawText(34, 82, sb, 2, mk(215, 245, 238));

    // Area Title OR Boss Health Bar (Top Center)
    if (boss.active && !boss.defeated) {
        drawLabel(T_BOSS, 960, 12, 34, 3, mk(255, 212, 125));
        fillRect(636, 48, 648, 22, mk(22, 16, 36)); fillRect(640, 51, 640, 16, mk(62, 24, 42));
        fillRect(640, 51, (boss.hp * 640) / boss.maxHp, 16, mk(242, 112, 132));
    } else {
        drawLabel(T_AREA0 + curArea, 960, 20, 40, 3, mk(225, 242, 248));
    }

    // Controls Hint (Top Right)
    fillRect(1500, 22, 380, 44, mk(20, 28, 42));
    drawTextC(1690, 36, "SQ:ATK  R2:HVY  L1:PARRY  TR:WAVE", 2, mk(145, 225, 235));

    if (toastTimer > 0 && toastTid >= 0) {
        fillRect(420, 108, 1080, 56, mk(125, 232, 215)); fillRect(424, 112, 1072, 48, mk(22, 28, 44));
        drawLabel(toastTid, 960, 112, 48, 2, mk(255, 248, 210));
    }
    hudNeed[b] = false;
}

static void renderGame(int b) {
    resetClip();
    if (deadTimer > 0) {
        fillRect(0, 0, FW, FH, mk(12, 16, 28));
        drawLabel(T_DEFEAT, 960, 460, 100, 8, mk(242, 112, 128));
        return;
    }
    int shkX = shakeTimer > 0 ? (rnd(shakeMag * 2 + 1) - shakeMag) : 0;
    int shkY = shakeTimer > 0 ? (rnd(shakeMag * 2 + 1) - shakeMag) : 0;

    if (bufArea[b] != curArea) needFull[b] = true;
    if (needFull[b]) {
        paintAreaBackground();
        for (int r = 0; r < ROWS; r++) for (int c = 0; c < RCOLS; c++) {
            int wc = curArea * RCOLS + c;
            bufGrid[b][r][c] = staticChar(r, wc); bufHi[b][r][c] = hiAt(r, wc);
            if (bufGrid[b][r][c] != '.') drawTileCell(r, c, bufGrid[b][r][c], bufHi[b][r][c]);
        }
        bufArea[b] = curArea;
        for (int i = 0; i < plantCount; i++) {
            Plant &p = plants[i]; p.drawn[b] = (p.area == curArea);
            if (p.drawn[b]) { drawPlantTuft(p.x, p.y, p.h, (int)p.ang, curArea, p.style); p.dBend[b] = (signed char)p.ang; }
        }
        dirtyCnt[b] = 0; drawHUD(b); needFull[b] = false;
    } else {
        for (int i = 0; i < dirtyCnt[b]; i++) {
            if (dirty[b][i].y < 170) hudNeed[b] = true;
            restoreRect(b, dirty[b][i].x, dirty[b][i].y, dirty[b][i].w, dirty[b][i].h, true);
        }
        dirtyCnt[b] = 0;
        for (int i = 0; i < plantCount; i++) {
            Plant &p = plants[i]; if (p.area != curArea) continue; int bd = (int)p.ang;
            if (p.drawn[b] && p.dBend[b] != bd) { restoreRect(b, p.x - 12, p.y - p.h - 5, 24, p.h + 5, false); p.drawn[b] = false; }
            if (!p.drawn[b]) { drawPlantTuft(p.x, p.y, p.h, bd, curArea, p.style); p.drawn[b] = true; p.dBend[b] = (signed char)bd; }
        }
        if (hudNeed[b] || (tick & 7) == 0) { restoreRect(b, 0, 0, FW, 170, true); drawHUD(b); }
    }

    resetClip(); int areaX = curArea * FW;

    // Animated Water Surface Waves & Underwater Bubbles
    if (cfg.waterAnim > 0) {
        int stepC = cfg.waterAnim == 1 ? 4 : (cfg.waterAnim == 2 ? 2 : 1);
        for (int c = 0; c < RCOLS; c += stepC) {
            for (int r = 10; r <= 16; r++) {
                if ((bufGrid[b][r][c] == '~' || bufGrid[b][r][c] == '>') && (r == 0 || (bufGrid[b][r - 1][c] != '~' && bufGrid[b][r - 1][c] != '>'))) {
                    int wx = c * TILE + ((tick * 2) % 30), wy = r * TILE + (SN[(tick / 4 + c) & 15] >> 6);
                    fillRect(wx, wy, 24, 4, mk(195, 248, 255)); addDirty(b, wx - 2, wy - 4, 28, 12);
                }
            }
        }
        if (curArea == 2) for (int i = 0; i < MAX_BUBBLES; i += (4 - cfg.waterAnim)) {
            int bx = (int)bubbles[i].x, by = (int)bubbles[i].y, sz = bubbles[i].sz;
            fillCircle(bx, by, sz, mk(165, 238, 255)); addDirty(b, bx - sz - 1, by - sz - 1, sz * 2 + 2, sz * 2 + 2);
        }
    }

    // Dynamic Boss Arena Tide Water
    if (curArea == 4 && boss.tideY < 16 * TILE) {
        fillRect(240, boss.tideY, 1440, 16 * TILE - boss.tideY, mk(26, 98, 138));
        fillRect(240, boss.tideY, 1440, 6, mk(135, 235, 255));
        addDirty(b, 240, boss.tideY - 4, 1440, 16 * TILE - boss.tideY + 8);
    }

    // Fireflies / Magical Particles
    if (cfg.particleFx > 0) for (int i = 0; i < MAX_FIREFLIES; i += (4 - cfg.particleFx)) {
        int fx = (int)flies[i].x, fy = (int)flies[i].y;
        fillRect(fx, fy, 4, 4, mk(185, 255, 235)); addDirty(b, fx - 2, fy - 2, 8, 8);
    }

    // Moving Platforms & Shards/Keys
    for (int i = 0; i < mplatCount; i++) if (mplats[i].area == curArea) {
        int mx = (int)mplats[i].x + shkX, my = (int)mplats[i].y + shkY;
        fillRect(mx, my, mplats[i].w, 24, mk(62, 54, 78)); fillRect(mx, my, mplats[i].w, 7, mk(115, 212, 152));
        addDirty(b, mx - 4, my - 4, mplats[i].w + 8, 32);
    }
    for (int i = 0; i < shardCount; i++) if (shards[i].active && shards[i].area == curArea) {
        int sx = shards[i].x, sy = shards[i].y + (SN[(tick / 5 + i) & 15] >> 6);
        Color sc = shards[i].kind == 1 ? mk(255, 224, 72) : (shards[i].kind == 2 ? mk(245, 78, 108) : mk(112, 248, 225));
        fillCircle(sx, sy, 12, sc); fillCircle(sx, sy, 5, mk(255, 255, 255)); addDirty(b, sx - 14, sy - 14, 28, 28);
    }

    // Enemies & Boss
    for (int i = 0; i < enemyCount; i++) if (enemies[i].active && (int)enemies[i].x / FW == curArea) {
        int sx = (int)enemies[i].x - areaX + shkX, sy = (int)enemies[i].y + shkY;
        drawEnemy(enemies[i], sx, sy); addDirty(b, sx - 12, sy - 12, 68, 72);
    }
    if (boss.active && !boss.defeated && curArea == 4) {
        int bx = (int)boss.x - areaX + shkX, by = (int)boss.y + shkY;
        drawDrownedWarden(bx, by); addDirty(b, bx - 245, by - 105, boss.w + 490, boss.h + 260);
    }

    // Shots, Spirit Waves, Particles & Dash Ghosts
    for (int i = 0; i < MAX_SHOTS; i++) if (shots[i].active) {
        int sx = (int)shots[i].x - areaX, sy = (int)shots[i].y;
        if (sx >= -30 && sx <= FW + 30) { fillCircle(sx, sy, 11, shots[i].fromBoss ? mk(255,112,152) : mk(118,238,245)); addDirty(b, sx - 13, sy - 13, 26, 26); }
    }
    for (int i = 0; i < MAX_PWAVES; i++) if (pwaves[i].active) {
        int sx = (int)pwaves[i].x - areaX, sy = (int)pwaves[i].y;
        fillRect(sx - 12, sy - 18, 24, 36, mk(135, 255, 228)); addDirty(b, sx - 14, sy - 20, 28, 40);
    }
    for (int i = 0; i < MAX_PARTS; i++) if (parts[i].life > 0) {
        int sx = (int)parts[i].x - areaX, sy = (int)parts[i].y;
        if (sx >= -20 && sx <= FW + 20) {
            Color pc = parts[i].kind == 2 ? mk(165,242,255) : (parts[i].kind == 3 ? mk(255,238,125) : mk(135,245,195));
            fillRect(sx, sy, parts[i].sz, parts[i].sz, pc); addDirty(b, sx - 1, sy - 1, parts[i].sz + 2, parts[i].sz + 2);
        }
    }
    for (int i = 0; i < 8; i++) if (ghosts[i].life > 0) {
        int gx = (int)ghosts[i].x - areaX, gy = (int)ghosts[i].y;
        fillRect(gx + 6, gy + 4, 28, 48, mk(125, 238, 215)); addDirty(b, gx + 4, gy + 2, 32, 52);
    }

    // Protagonist: Sylvan + Melee Slash Arc + Parry Shield
    if ((pl.invuln & 2) == 0) {
        int x = (int)pl.x - areaX + shkX, y = (int)pl.y + shkY;
        if (cfg.shadowQual >= 1 && pl.onGround) fillRect(x + 4, y + PH - 3, PW - 8, 6, mk(12, 16, 24));
        if (pl.parryTimer > 0) fillCircle(x + PW / 2, y + PH / 2, 36, mk(135, 252, 235));
        drawSylvan(x, y, 2, pl.facing, pl.onGround && fabsf(pl.vx) > 0.8f);
        if (pl.atkTimer > 4) {
            int sx = pl.facing > 0 ? x + PW : x - (pl.atkType == 2 ? 74 : 50);
            int sw = pl.atkType == 2 ? 74 : 50;
            fillRect(sx, y + 14, sw, pl.atkType == 2 ? 26 : 14, pl.atkType == 2 ? mk(255, 232, 118) : mk(148, 252, 232));
            addDirty(b, sx - 4, y + 10, sw + 8, 34);
        }
        addDirty(b, x - 44, y - 24, PW + 88, PH + 48);
    }
}

// ============================================================================
// 10. UI MANAGER (Main Menu, Pause, Settings, World Map, Inventory, Victory)
// ============================================================================
static void setState(int s) { prevState = state; state = s; uiFull[0] = uiFull[1] = true; }

static void startGame(bool loadSaved) {
    if (!loadSaved) { prog.areaReached = 0; prog.shardsCollected = 0; prog.hasTempleKey = 0; prog.bossDefeated = 0; prog.playerLevel = 1; prog.xp = 0; }
    buildSunkenSanctuary();
    curArea = loadSaved ? iclamp(prog.areaReached, 0, 3) : 0;
    pl.maxHp = 4 + prog.playerLevel; pl.hp = pl.maxHp; pl.maxMana = 100; pl.mana = 100;
    pl.cpX = (float)(curArea * FW + 110); pl.cpY = 780.0f; pl.facing = 1;
    respawnPlayer();
    for (int b = 0; b < 2; b++) { needFull[b] = true; hudNeed[b] = true; dirtyCnt[b] = 0; }
    state = S_PLAY;
}

static void drawSlider(int x, int y, int w, int val, int maxV, Color c) {
    fillRect(x, y, w, 18, mk(20, 26, 42));
    int fw = (iclamp(val, 0, maxV) * (w - 4)) / maxV;
    fillRect(x + 2, y + 2, fw, 14, c); fillRect(x + fw - 3, y - 4, 8, 26, mk(255,255,255));
}

static void drawUI(int b) {
    resetClip(); if (!uiFull[b]) return; uiFull[b] = false;

    if (state == S_MENU) {
        // Atmospheric Title Screen with Spirit Tree & Sylvan
        int oldA = curArea; curArea = 0; paintAreaBackground(); curArea = oldA;
        fillRect(0, 880, FW, 200, mk(22, 36, 46)); fillRect(0, 880, FW, 10, mk(82, 198, 136));
        drawSylvan(340, 712, 6, 1, false);
        fillRect(540, 85, 840, 175, mk(18, 28, 44)); fillRect(544, 89, 832, 167, mk(24, 38, 56));
        drawLabel(T_TITLE, 960, 95, 105, 7, mk(142, 245, 225));
        drawLabel(T_SUBTITLE, 960, 195, 50, 3, mk(225, 242, 235));
        static const int M_IDS[5] = {T_PLAY, T_CONTINUE, T_SETTINGS, T_CREDITS, T_EXIT};
        for (int i = 0; i < 5; i++) {
            int y = 330 + i * 96; bool sel = (i == menuSel);
            if (sel) fillRect(636, y - 4, 648, 80, mk(135, 245, 225));
            fillRect(640, y, 640, 72, sel ? mk(42, 118, 112) : mk(24, 36, 52));
            drawLabel(M_IDS[i], 960, y, 72, 4, (i == 1 && !prog.hasSave) ? mk(115,125,140) : mk(255,255,255));
        }
        drawLabel(T_HINT_UI, 960, 990, 50, 2, mk(195, 228, 232));
    } else if (state == S_PAUSE) {
        fillRect(0, 0, FW, FH, mk(14, 22, 34));
        fillRect(560, 140, 800, 760, mk(24, 36, 54));
        drawLabel(T_TITLE, 960, 170, 80, 5, mk(142, 245, 225));
        static const int P_IDS[5] = {T_RESUME, T_MAP_QUEST, T_INV_STAT, T_SETTINGS, T_QUIT_MENU};
        for (int i = 0; i < 5; i++) {
            int y = 300 + i * 102; bool sel = (i == pauseSel);
            fillRect(630, y, 660, 78, sel ? mk(48, 138, 128) : mk(32, 46, 68));
            drawLabel(P_IDS[i], 960, y, 78, 4, mk(255, 255, 255));
        }
    } else if (state == S_SETTINGS) {
        fillRect(0, 0, FW, FH, mk(14, 20, 32));
        fillRect(40, 34, 1840, 82, mk(24, 36, 54)); drawLabel(T_B_SETTINGS, 960, 34, 82, 5, mk(142, 245, 225));
        fillRect(40, 140, 340, 810, mk(20, 30, 46));
        for (int t = 0; t < 4; t++) {
            int ty = 175 + t * 135; bool sel = (t == setTab);
            if (sel) fillRect(52, ty - 4, 316, 98, mk(135, 245, 225));
            fillRect(56, ty, 308, 90, sel ? mk(42, 128, 118) : mk(30, 44, 66));
            drawLabel(T_TAB_GFX + t, 210, ty, 90, 3, mk(255, 255, 255));
        }
        fillRect(410, 140, 1470, 810, mk(22, 34, 50));
        if (setTab == 0) {
            int *gv[6] = {&cfg.grassDensity,&cfg.worldDetails,&cfg.waterAnim,&cfg.particleFx,&cfg.lightingQual,&cfg.shadowQual};
            for (int i = 0; i < 6; i++) {
                int ry = 175 + i * 96; bool sel = (setRow == i);
                fillRect(445, ry, 920, 76, sel ? mk(42, 128, 118) : mk(32, 46, 68));
                drawLabel(T_G_GRASS + i, 680, ry, 76, 3, mk(255, 255, 255));
                drawLabel(T_VLOW + iclamp(*gv[i], 0, 3), 1180, ry, 76, 3, mk(255, 232, 115));
            }
            fillRect(445, 785, 920, 72, setRow == 6 ? mk(48, 158, 112) : mk(38, 52, 74));
            drawLabel(T_RESTORE, 905, 785, 72, 3, mk(255, 255, 255));
            // Live Preview Box
            int px0 = 1400, py0 = 190;
            fillRect(px0 - 4, py0 - 4, 448, 388, mk(135, 245, 225));
            fillRect(px0, py0, 440, 220, mk(18, 42, 72)); fillRect(px0, py0 + 220, 440, 160, mk(22, 58, 72));
            if (cfg.lightingQual >= 1) fillCircle(px0 + 340, py0 + 70, 36 + cfg.lightingQual * 6, mk(135, 238, 255));
            if (cfg.worldDetails >= 1) fillRect(px0 + 50, py0 + 130, 42, 170, mk(52, 74, 86));
            fillRect(px0, py0 + 290, 440, 90, mk(42, 58, 64)); fillRect(px0, py0 + 290, 440, 10, mk(82, 198, 136));
            if (cfg.waterAnim > 0) { fillRect(px0 + 230, py0 + 290, 190, 90, mk(24, 108, 142)); fillRect(px0 + 245, py0 + 294, 60, 5, mk(175, 248, 255)); }
            for (int g = 0; g < cfg.grassDensity * 4; g++) drawPlantTuft(px0 + 20 + g * 18, py0 + 290, 14, 2, 0, g % 2);
            drawTextC(px0 + 220, py0 + 408, "LIVE PREVIEW", 3, mk(142, 245, 225));
        } else if (setTab == 1) {
            fillRect(460, 190, 1360, 82, setRow == 0 ? mk(42,128,118) : mk(32,46,68));
            drawLabel(T_V_FPS, 780, 190, 82, 3, mk(255,255,255)); drawTextC(1480, 218, cfg.fpsLimit == 60 ? "60 FPS" : "30 FPS", 4, mk(135,245,185));
            fillRect(460, 305, 1360, 82, setRow == 1 ? mk(42,128,118) : mk(32,46,68));
            drawLabel(T_V_BRIGHT, 780, 305, 82, 3, mk(255,255,255)); drawSlider(1160, 336, 440, cfg.brightness - 50, 100, mk(255,224,95));
            char bb[12]; sprintf(bb, "%d%%", cfg.brightness); drawTextC(1700, 334, bb, 3, mk(255,255,255));
            fillRect(460, 440, 1360, 74, mk(28, 38, 58)); drawLabel(T_V_RES, 1140, 440, 74, 3, mk(175,215,232));
            fillRect(460, 540, 1360, 74, mk(28, 38, 58)); drawLabel(T_V_VSYNC, 1140, 540, 74, 3, mk(175,215,232));
        } else if (setTab == 2) {
            int *av[4] = {&cfg.masterVol, &cfg.musicVol, &cfg.sfxVol, &cfg.ambVol};
            for (int i = 0; i < 4; i++) {
                int ry = 190 + i * 110;
                fillRect(460, ry, 1360, 82, setRow == i ? mk(42,128,118) : mk(32,46,68));
                drawLabel(T_A_MASTER + i, 760, ry, 82, 3, mk(255,255,255));
                drawSlider(1080, ry + 32, 480, *av[i], 100, mk(112,238,215));
                char vb[12]; sprintf(vb, "%d%%", *av[i]); drawTextC(1690, ry + 30, vb, 3, mk(255,235,115));
            }
            fillRect(460, 680, 1360, 74, setRow == 4 ? mk(48,158,112) : mk(38,52,74));
            drawLabel(T_RESTORE, 1140, 680, 74, 3, mk(255,255,255));
        } else {
            static const char *LN[6] = {"ARABIC (RTL)", "ENGLISH", "FRANCAIS", "ESPANOL", "DEUTSCH", "TURKCE"};
            for (int i = 0; i < 6; i++) {
                int ry = 180 + i * 112;
                fillRect(520, ry, 1240, 86, setRow == i ? mk(42,128,118) : (cfg.lang == i ? mk(48,108,82) : mk(32,46,68)));
                drawTextC(1140, ry + 30, LN[i], 4, mk(255,255,255));
            }
        }
        drawLabel(T_HINT_UI, 960, 990, 50, 2, mk(195, 228, 232));
    } else if (state == S_MAP) {
        fillRect(0, 0, FW, FH, mk(14, 20, 32)); drawLabel(T_B_MAP, 960, 50, 80, 5, mk(142, 245, 225));
        for (int i = 0; i < 5; i++) {
            int x = 130 + i * 340, y = 260; bool here = (i == curArea), vis = (i <= prog.areaReached);
            fillRect(x, y, 290, 160, here ? mk(48, 152, 138) : (vis ? mk(34, 58, 76) : mk(22, 28, 42)));
            drawLabel(T_AREA0 + i, x + 145, y + 40, 80, 2, mk(255, 255, 255));
            if (i < 4) fillRect(x + 290, y + 76, 50, 8, mk(115, 225, 215));
        }
        fillRect(240, 520, 1440, 100, mk(26, 38, 56)); drawLabel(T_Q0, 960, 520, 100, 3, mk(255, 235, 135));
        fillRect(240, 650, 1440, 100, mk(26, 38, 56)); drawLabel(T_Q1, 960, 650, 100, 3, mk(142, 245, 225));
        drawLabel(T_BACK, 960, 940, 60, 3, mk(205, 225, 235));
    } else if (state == S_INV) {
        fillRect(0, 0, FW, FH, mk(14, 20, 32)); drawLabel(T_B_INV, 960, 50, 80, 5, mk(142, 245, 225));
        fillRect(260, 180, 1400, 680, mk(24, 36, 54));
        drawSylvan(360, 360, 6, 1, false);
        char st1[64], st2[64], st3[64];
        sprintf(st1, "SYLVAN - LEVEL %d  |  HP: %d/%d", prog.playerLevel, pl.hp, pl.maxHp);
        sprintf(st2, "CRYSTAL SHARDS: %d / 3", prog.shardsCollected);
        sprintf(st3, "ANCIENT TEMPLE KEY: %s", prog.hasTempleKey ? "ACQUIRED" : "MISSING");
        drawText(640, 260, st1, 3, mk(255, 255, 255));
        drawText(640, 350, st2, 3, mk(135, 248, 228));
        drawText(640, 440, st3, 3, prog.hasTempleKey ? mk(255, 224, 95) : mk(185, 145, 155));
        drawText(640, 560, "X: JUMP / DOUBLE JUMP / SWIM", 3, mk(195, 225, 235));
        drawText(640, 620, "SQUARE: LIGHT COMBO  |  R2: HEAVY", 3, mk(195, 225, 235));
        drawText(640, 680, "L1: PARRY  |  O/R1: DASH  |  TRIANGLE: WAVE", 3, mk(195, 225, 235));
        drawLabel(T_BACK, 960, 940, 60, 3, mk(205, 225, 235));
    } else if (state == S_CREDITS) {
        fillRect(0, 0, FW, FH, mk(14, 20, 32)); drawLabel(T_B_CREDITS, 960, 140, 80, 5, mk(142, 245, 225));
        drawTextC(960, 420, "THE SUNKEN SANCTUARY", 6, mk(255, 255, 255));
        drawTextC(960, 540, "DESIGNED & BUILT FOR PS4 BY KAREEM", 4, mk(255, 225, 115));
        drawLabel(T_BACK, 960, 920, 60, 3, mk(205, 225, 235));
    } else if (state == S_VICTORY) {
        fillRect(0, 0, FW, FH, mk(16, 48, 52));
        drawSylvan(900, 560, 5, 1, false);
        drawLabel(T_VICTORY, 960, 220, 100, 7, mk(155, 255, 232));
        drawLabel(T_VIC_SUB, 960, 360, 70, 4, mk(255, 235, 145));
        drawLabel(T_BACK, 960, 920, 60, 3, mk(225, 245, 240));
    }
}

static void updateUI() {
    bool nu = navEv(0, in.up), nd = navEv(1, in.down), nl = navEv(2, in.left), nr = navEv(3, in.right);
    if (state == S_MENU) {
        int o = menuSel; if (nu) menuSel = (menuSel + 4) % 5; if (nd) menuSel = (menuSel + 1) % 5;
        if (menuSel != o) { snd(0); uiFull[0] = uiFull[1] = true; }
        if (in.crossNew) {
            if (menuSel == 0) { snd(1); startGame(false); }
            else if (menuSel == 1 && prog.hasSave) { snd(1); startGame(true); }
            else if (menuSel == 2) { snd(1); setTab = setRow = 0; setState(S_SETTINGS); }
            else if (menuSel == 3) { snd(1); setState(S_CREDITS); }
            else if (menuSel == 4) { snd(2); exit(0); }
        }
    } else if (state == S_PAUSE) {
        int o = pauseSel; if (nu) pauseSel = (pauseSel + 4) % 5; if (nd) pauseSel = (pauseSel + 1) % 5;
        if (pauseSel != o) { snd(0); uiFull[0] = uiFull[1] = true; }
        if (in.optNew || in.circleNew) { snd(2); needFull[0] = needFull[1] = true; state = S_PLAY; return; }
        if (in.crossNew) {
            if (pauseSel == 0) { snd(1); needFull[0] = needFull[1] = true; state = S_PLAY; }
            else if (pauseSel == 1) { snd(1); setState(S_MAP); }
            else if (pauseSel == 2) { snd(1); setState(S_INV); }
            else if (pauseSel == 3) { snd(1); setTab = setRow = 0; setState(S_SETTINGS); }
            else { snd(2); setState(S_MENU); }
        }
    } else if (state == S_SETTINGS) {
        static const int MAXR[4] = {7, 2, 5, 6};
        if (in.l1New) { setTab = (setTab + 3) % 4; setRow = 0; snd(0); uiFull[0] = uiFull[1] = true; return; }
        if (in.r1New) { setTab = (setTab + 1) % 4; setRow = 0; snd(0); uiFull[0] = uiFull[1] = true; return; }
        if (nu) { setRow = (setRow + MAXR[setTab] - 1) % MAXR[setTab]; snd(0); uiFull[0] = uiFull[1] = true; }
        if (nd) { setRow = (setRow + 1) % MAXR[setTab]; snd(0); uiFull[0] = uiFull[1] = true; }
        int d = nr ? 1 : (nl ? -1 : 0);
        if (setTab == 0) {
            int *gv[6] = {&cfg.grassDensity,&cfg.worldDetails,&cfg.waterAnim,&cfg.particleFx,&cfg.lightingQual,&cfg.shadowQual};
            if (setRow < 6 && (d || in.crossNew)) { *gv[setRow] = (*gv[setRow] + (d < 0 ? 3 : 1)) % 4; snd(0); uiFull[0] = uiFull[1] = true; }
            else if (setRow == 6 && in.crossNew) { resetSettings(); saveSettings(); snd(1); uiFull[0] = uiFull[1] = true; }
        } else if (setTab == 1) {
            if (setRow == 0 && (d || in.crossNew)) { cfg.fpsLimit = cfg.fpsLimit == 60 ? 30 : 60; snd(0); uiFull[0] = uiFull[1] = true; }
            else if (setRow == 1 && d) { cfg.brightness = iclamp(cfg.brightness + d * 5, 50, 150); rebuildBrightnessLUT(); snd(0); uiFull[0] = uiFull[1] = true; }
        } else if (setTab == 2) {
            int *av[4] = {&cfg.masterVol, &cfg.musicVol, &cfg.sfxVol, &cfg.ambVol};
            if (setRow < 4 && d) { *av[setRow] = iclamp(*av[setRow] + d * 5, 0, 100); snd(0); uiFull[0] = uiFull[1] = true; }
            else if (setRow == 4 && in.crossNew) { cfg.masterVol = 85; cfg.musicVol = 75; cfg.sfxVol = 85; cfg.ambVol = 75; snd(1); uiFull[0] = uiFull[1] = true; }
        } else if (setTab == 3 && in.crossNew) { cfg.lang = setRow; saveSettings(); snd(1); uiFull[0] = uiFull[1] = true; }
        if (in.circleNew) { saveSettings(); populateEnvironment(); snd(2); setState(prevState == S_PAUSE ? S_PAUSE : S_MENU); }
    } else if ((state == S_MAP || state == S_INV) && (in.circleNew || in.crossNew)) { snd(2); setState(S_PAUSE); }
    else if ((state == S_CREDITS || state == S_VICTORY) && (in.circleNew || in.crossNew)) { snd(2); setState(S_MENU); }
}

// ============================================================================
// 11. MAIN ENTRY POINT
// ============================================================================
int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    scene = new Scene2D(FW, FH, 4);
    if (!scene->Init(0xC000000, 2) || !initPad()) for (;;);
    loadSettings(); loadProgress(); initAudio();
    setState(S_MENU); snd(1);

    for (;;) {
        int b = frameID & 1;
        readInput();
        if (state == S_PLAY) {
            if (in.optNew) { pauseSel = 0; setState(S_PAUSE); }
            else updateGameplay();
        } else {
            updateUI();
        }

        if (state == S_PLAY) renderGame(b); else drawUI(b);
        scene->SubmitFlip(frameID);
        updateAudio();
        if (cfg.fpsLimit == 30) sceKernelUsleep(16600);
        scene->FrameWait(frameID);
        scene->FrameBufferSwap();
        frameID++; tick++;
    }
    return 0;
}
