/* The port's weapons as data (src/port/weapons.c; docs/MODS.md, "Weapons
 * and motions"): a weapon's file read and every way it can be wrong, a
 * folder of mods with a weapon that stands in for one of the game's, a new
 * slot chosen by --weapon and one that is left out, the answers the game
 * is given with and without them, and the hash the session compares. */
/* Everything is made up here: the mods are a tree in memory, and the
 * game's tables the weapons are checked against are the game's values,
 * written again (src/main/fight_data.c). */
#include "common.h"
#include "port_host.h"
#include "port_mods.h"
#include "port_weapons.h"
#include "src/port/text.c"
#include "src/port/mods.c"
#include "src/port/weapons.c"
#include "src/port/weapon_pick.c"
#include "tests/port/fuzz.h"
#include "runtime/runtime.h"

/* ---- the game's tables ---- */

u8 g_fighter_weapon_point_counts[WEAPON_ID_COUNT] = {2, 2, 2, 2, 3, 3, 2, 2};
u8 g_fighter_clan_weapon_models[WEAPON_ID_COUNT][2] = {
    {0, 1}, {2, 3}, {4, 5}, {6, 7}, {8, 9}, {8, 9}, {46, 47}, {46, 47}};
u8 g_fighter_practice_weapon_models[WEAPON_ID_COUNT] = {
    51, 52, 53, 54, 55, 56, 51, 51};
/* the first two characters' rows of the weapon sounds, and the dropped
 * weapons' kinds */
u8 g_resource_weapon_sound_kinds[CHARACTER_COUNT][WEAPON_ID_COUNT] = {
    {0, 3, 7, 9, 10, 12, 14, 15}, {2, 5, 6, 8, 10, 12, 14, 15}};
u8 g_resource_weapon_sound_kinds_alt[CHARACTER_COUNT][6] = {
    {0, 2, 4, 5, 6, 7}, {1, 3, 4, 5, 6, 7}};
u8 g_object_dropped_weapon_kinds[2][WEAPON_ID_COUNT] = {
    {18, 20, 22, 24, 26, 26, 28, 28}, {19, 21, 23, 25, 27, 27, 29, 29}};

/* ---- the host, in memory ---- */

typedef struct {
    const char *path;
    const char *text; /* NULL for a folder */
    u32 size;         /* its bytes, or 0 for the text's length */
} MadeEntry;

/* A weapon's own bank of sounds (port_WeaponBankProblem): the head, a
 * table of 16 sounds, a VH of one program and 32 bytes of samples, as
 * test_MakeBank writes it; and one with no VH where its head says. */
#define BANK_TABLE 16
#define BANK_VH 80
#define BANK_VB (BANK_VH + 0x20 + 0x800 + 0x200 + 0x200 + 4)
#define BANK_SAMPLES 32
#define BANK_SIZE (BANK_VB + BANK_SAMPLES + 4)
static u8 g_made_bank[BANK_SIZE];
static u8 g_made_bad_bank[BANK_SIZE];

static const MadeEntry g_made_tree[] = {
    {"mods", NULL},
    {"mods/blades", NULL},
    {"mods/blades/weapons", NULL},
    {"mods/blades/weapons/Katana-Long.txt",
     "# a katana that reaches further\n"
     "format = 1\n"
     "name = Long katana\n"
     "base = katana\n"
     "points = 0 -60 1250,  0 0 100\n"
     "speed = 0.875   # a little slower\n"
     "power = 1.25\n"
     "models = 2 3\n"
     "default_stance = 2\n"
     "cpu_reach = 300\n"},
    {"mods/blades/weapons/heavy-yari.txt",
     "format = 1\r\n"
     "base = Yari\r\n"
     "replaces = yes\r\n"
     "power = 2\r\n"
     "cpu_range = -16\r\n"},
    {"mods/blades/weapons/broken.txt", "format = 1\nbase = naginata\n"
                                       "points = 0 0 100 0 0 50\n"},
    {"mods/blades/textures", NULL},
    {"mods/blades/textures/x.png", "not counted"},
    {"mods/blades/motions", NULL},
    {"mods/blades/motions/u123.bbm", "MW motion"},
    /* a weapon with a model and motions of its own (format 2), and one
     * whose motions are larger than the game's room for them */
    {"mods/blades/weapons/kanabo.txt",
     "format = 3\n"
     "name = Kanabo\n"
     "base = katana\n"
     "model = Kanabo\n"
     "motions = kanabo\n"
     "sounds = broadsword\n"
     "dropped = Nodachi\n"},
    {"mods/blades/weapons/huge.txt", "format = 2\nbase = yari\n"
                                     "motions = huge\n"},
    {"mods/blades/motions/kanabo.bbm",
     /* a fighter's motion file's header (docs/formats/BBM.md): MW, 0, 11
      * rows, its four sections' places; then words */
     "MW\0\x0b\x14\0\0\0\x28\0\0\0\x3c\0\0\0\x50\0\0\0"
     "kanabo's motions: a file of 147 bytes, more than a motion file's head "
     "and less than the disc's largest set's file: 300 here....",
     147},
    {"mods/blades/motions/huge.bbm",
     "0123456789012345678901234567890123456789012345678901234567890123456789"
     "0123456789012345678901234567890123456789012345678901234567890123456789"
     "0123456789012345678901234567890123456789012345678901234567890123456789"
     "0123456789012345678901234567890123456789012345678901234567890123456789"
     "0123456789012345678901234567890123456789012345678901234567890123456789"},
    {"mods/blades/models", NULL},
    {"mods/blades/models/kanabo.glb", "a club's model"},
    /* a weapon with a bank of sounds of its own (format 4), one whose
     * bank is not one, and one whose bank no mod has */
    {"mods/blades/weapons/club.txt", "format = 4\nbase = broadsword\n"
                                     "bank = Club\n"},
    {"mods/blades/weapons/bad-bank.txt", "format = 4\nbase = katana\n"
                                         "bank = bad\n"},
    {"mods/blades/weapons/no-bank.txt", "format = 4\nbase = katana\n"
                                        "bank = nothing\n"},
    {"mods/blades/sounds", NULL},
    {"mods/blades/sounds/club.se", (const char *)g_made_bank, BANK_SIZE},
    {"mods/blades/sounds/bad.se", (const char *)g_made_bad_bank, BANK_SIZE},
};
#define MADE_ENTRIES ((s32)(sizeof(g_made_tree) / sizeof(g_made_tree[0])))

/* ---- the disc's motion files, and the select screen's ---- */

static const PortDiscFile g_made_disc[] = {
    {"MOTION/", 0, 100, 2048},           {"MOTION/WIN.DAT", 7, 101, 9000},
    {"MOTION/COMMON.BBM", 7, 110, 5000}, {"MOTION/U123.BBM", 7, 120, 200},
    {"MOTION/U124.BBM", 7, 130, 300},    {"STAGE/S07.DAT", 6, 140, 900},
};

const PortDiscFile *port_DiscFileNumber(u32 index) {
    return index < sizeof(g_made_disc) / sizeof(g_made_disc[0])
               ? &g_made_disc[index]
               : NULL;
}

s32 g_disp_frame_count;
static s32 g_made_sounds;

s32 snd_Play(s32 sound, s32 right, s32 left) {
    (void)sound;
    (void)right;
    (void)left;
    g_made_sounds++;
    return 0;
}

#define MADE_FILES_MAX 8

static s32 g_made_open[MADE_FILES_MAX];

static s32 made_Find(const char *path) {
    s32 i;

    for (i = 0; i < MADE_ENTRIES; i++) {
        if (test_StringsEqual(g_made_tree[i].path, path)) {
            return i;
        }
    }
    return -1;
}

s32 port_HostOpen(const char *path) {
    s32 entry = made_Find(path);
    s32 i;

    if (entry < 0 || g_made_tree[entry].text == NULL) {
        return -1;
    }
    for (i = 0; i < MADE_FILES_MAX; i++) {
        if (g_made_open[i] == 0) {
            g_made_open[i] = entry + 1;
            return i;
        }
    }
    return -1;
}

void port_HostClose(s32 file) { g_made_open[file] = 0; }

static u32 made_Size(const MadeEntry *entry) {
    return entry->size != 0 ? entry->size : port_TextLength(entry->text);
}

u32 port_HostFileSize(s32 file) {
    return made_Size(&g_made_tree[g_made_open[file] - 1]);
}

u32 port_HostReadAt(s32 file, u32 offset, void *dest, u32 count) {
    const char *text = g_made_tree[g_made_open[file] - 1].text;
    u32 size = made_Size(&g_made_tree[g_made_open[file] - 1]);
    u32 i;

    for (i = 0; i < count && offset + i < size; i++) {
        ((char *)dest)[i] = text[offset + i];
    }
    return i;
}

s32 port_HostListFolder(
    const char *path,
    void (*each)(void *context, const char *name, s32 is_folder),
    void *context) {
    u32 length = port_TextLength(path);
    s32 entry = made_Find(path);
    s32 i;

    if (entry < 0 || g_made_tree[entry].text != NULL) {
        return 0;
    }
    for (i = 0; i < MADE_ENTRIES; i++) {
        const char *other = g_made_tree[i].path;
        u32 j;

        if (port_TextLength(other) <= length + 1 || other[length] != '/') {
            continue;
        }
        for (j = 0; j < length && other[j] == path[j]; j++) {
        }
        if (j < length) {
            continue;
        }
        for (j = length + 1; other[j] != 0 && other[j] != '/'; j++) {
        }
        if (other[j] == 0) {
            each(context, other + length + 1, g_made_tree[i].text == NULL);
        }
    }
    return 1;
}

s32 port_HostMakeFolder(const char *path) { return path != NULL; }

void *port_HostAllocate(u32 size) { return test_Alloc(size); }

void port_HostWrite(s32 stream, const char *bytes, u32 count) {
    (void)stream;
    (void)bytes;
    (void)count;
}

void port_Quit(s32 code) {
    test_Print("quit %d\n", code);
    for (;;) {
    }
}

/* ---- a weapon's file ---- */

/* The file `text`: whether it is a weapon, and the problem said. */
static s32 test_Parse(
    const char *text, PortWeapon *weapon, char *problem, u32 room) {
    test_Copy(weapon->key, "test", 5);
    return port_WeaponParse(text, port_TextLength(text), weapon, problem, room);
}

/* A file that is not a weapon, and the first words of why. */
static void test_Wrong(const char *text, const char *why) {
    PortWeapon weapon;
    char problem[PROBLEM_SIZE];
    u32 length = port_TextLength(why);

    CHECK(!test_Parse(text, &weapon, problem, sizeof(problem)));
    if (!test_BytesEqual(problem, why, length)) {
        test_Print(
            "FAIL: \"%s\" says \"%s\", not \"%s...\"\n", text, problem, why);
        CHECK(FALSE);
    }
}

static void test_File(void) {
    PortWeapon weapon;
    char problem[PROBLEM_SIZE];
    s32 factor;

    CHECK(test_Parse(g_made_tree[3].text, &weapon, problem, sizeof(problem)));
    CHECK(test_StringsEqual(weapon.name, "Long katana"));
    CHECK_EQ(weapon.format, 1);
    CHECK_EQ(weapon.base, WEAPON_ID_KATANA);
    CHECK_EQ(weapon.replaces, FALSE);
    CHECK_EQ(weapon.point_count, 2);
    CHECK_EQ(weapon.points[0].vy, -60);
    CHECK_EQ(weapon.points[0].vz, 1250);
    CHECK_EQ(weapon.points[1].vz, 100);
    CHECK_EQ(weapon.speed, 3584);
    CHECK_EQ(weapon.power, 5120);
    CHECK_EQ(weapon.models[0], 2);
    CHECK_EQ(weapon.models[1], 3);
    CHECK_EQ(weapon.practice_model, PORT_WEAPON_UNSET);
    CHECK_EQ(weapon.default_stance, 2);
    CHECK_EQ(weapon.cpu_reach, 300);
    CHECK_EQ(weapon.cpu_range, PORT_WEAPON_CPU_UNSET);
    /* the least of a file: the base's numbers for the rest, its key for a
     * name */
    CHECK(test_Parse(
        "format=1\nbase=short-gun", &weapon, problem, sizeof(problem)));
    CHECK_EQ(weapon.base, WEAPON_ID_SHORT_GUN);
    CHECK_EQ(weapon.point_count, 0);
    CHECK_EQ(weapon.speed, PORT_WEAPON_SCALE_ONE);
    CHECK(test_StringsEqual(weapon.name, "test"));
    CHECK(test_Parse("format = 1\nbase = naginata\n"
                     "points = 0 0 1600  0 0 900  0 0 -800\n"
                     "practice_model = 55\nmodels = 9 8\n",
                     &weapon, problem, sizeof(problem)));
    CHECK_EQ(weapon.point_count, 3);
    CHECK_EQ(weapon.points[2].vz, -800);
    CHECK_EQ(weapon.practice_model, 55);
    /* factors */
    CHECK(port_WeaponFactor("1", 1, &factor) && factor == 4096);
    CHECK(port_WeaponFactor("0.0625", 6, &factor) && factor == 256);
    CHECK(port_WeaponFactor("4.", 2, &factor) && factor == 16384);
    CHECK(!port_WeaponFactor("1.2.3", 5, &factor));
    CHECK(!port_WeaponFactor(".", 1, &factor));
    CHECK(!port_WeaponFactor("-1", 2, &factor));
    CHECK(!port_WeaponFactor("1.00001", 7, &factor));
    /* and every way a file can be wrong, with its line */
    test_Wrong("format = 1\nbase = katana\nlength = 3\n",
               "line 3: a name a weapon's file does not have");
    test_Wrong(
        "format = 1\nbase = katana\nbase = yari\n", "line 3: said twice");
    test_Wrong("format = 1\nkatana\n", "line 2: not NAME = VALUE");
    test_Wrong("base = katana\n", "no `format = 1`");
    test_Wrong("format = 5\nbase = katana\n", "line 1: a later format");
    test_Wrong(
        "format = 3\nbase = katana\nbank = club\n", "bank is format 4's");
    test_Wrong("format = 4\nbase = katana\nbank = a/club\n",
               "line 3: bank takes the name of a mod's sounds/NAME.se");
    test_Wrong("format = 4\nbase = katana\nbank =\n", "line 3: bank takes");
    test_Wrong("format = 2\nbase = katana\nsounds = nodachi\n",
               "sounds and dropped are format 3's");
    test_Wrong("format = 3\nbase = katana\nsounds = club\n",
               "line 3: sounds is the weapon");
    test_Wrong("format = 3\nbase = katana\ndropped =\n",
               "line 3: dropped is the weapon");
    test_Wrong("format = 3\nbase = katana\nsounds = short_gun\n",
               "sounds: a blade's sounds are a blade's");
    test_Wrong("format = 3\nsounds = yari\nbase = long_gun\n",
               "sounds: a gun's sounds are a gun's");
    test_Wrong("format = 1\nbase = katana\nmodel = club\n",
               "model and motions are format 2's");
    test_Wrong("format = 2\nbase = katana\nmodel = a/club\n",
               "line 3: model takes the name");
    test_Wrong("format = 2\nbase = katana\nmotions = club.bbm\n",
               "line 3: motions takes the name");
    test_Wrong("format = 2\nbase = katana\nmotions =\n",
               "line 3: motions takes the name");
    test_Wrong("format = x\n", "line 1: format takes");
    test_Wrong("format = 1\n", "no `base =`");
    test_Wrong("format = 1\nbase = club\n", "line 2: base is one of");
    test_Wrong("format = 1\nbase = katana\nreplaces = maybe\n",
               "line 3: replaces is yes or no");
    test_Wrong("format = 1\nbase = katana\npoints = 0 0 1000 0 0\n",
               "line 3: points takes x y z");
    test_Wrong("format = 1\nbase = katana\npoints = 0 0 9000 0 0 100\n",
               "line 3: a point's x");
    test_Wrong("format = 1\nbase = katana\npoints = 0 0 9 0 0 1 0 0 -9\n",
               "points: this base's weapon has two points");
    test_Wrong("format = 1\nbase = yari\npoints = 0 0 1000 0 0 100\n",
               "points: this base's weapon has three points");
    test_Wrong("format = 1\nbase = katana\nspeed = 5\n",
               "line 3: speed and power are factors");
    test_Wrong("format = 1\nbase = katana\npower = 0.01\n",
               "line 3: speed and power are factors");
    test_Wrong(
        "format = 1\nbase = katana\nmodels = 1\n", "line 3: models takes two");
    test_Wrong("format = 1\nbase = katana\nmodels = 0 10\n",
               "models: a blade's are 0 to 9");
    test_Wrong("format = 1\nbase = long_gun\nmodels = 0 1\n",
               "models: a gun's are 46 and 47");
    test_Wrong("format = 1\nbase = katana\npractice_model = 50\n",
               "practice_model: one of 51 to 56");
    test_Wrong("format = 1\nbase = katana\ndefault_stance = 3\n",
               "line 3: default_stance is 0, 1 or 2");
    test_Wrong("format = 1\nbase = katana\ncpu_reach = 301\n",
               "line 3: cpu_reach is an even number");
    test_Wrong("format = 1\nbase = katana\ncpu_range = 12\n",
               "line 3: cpu_range is a number of eights");
}

/* ---- the run's weapons ---- */

static SVECTOR g_own_points[2] = {{0, -60, 950, 0}, {0, 0, 100, 0}};

/* With no mod's weapon every answer is the game's own. */
static void test_None(void) {
    s32 index;
    s32 weapon;

    for (index = 0; index < 2; index++) {
        for (weapon = 0; weapon < WEAPON_ID_COUNT; weapon++) {
            CHECK(port_WeaponOf(index, weapon) == NULL);
            CHECK(
                port_WeaponPoints(index, weapon, g_own_points) == g_own_points);
            CHECK_EQ(port_WeaponSpeed(index, weapon, 0x1234), 0x1234);
            CHECK_EQ(port_WeaponPower(index, weapon, -7), -7);
            CHECK_EQ(port_WeaponModel(index, weapon, 50), 50);
            CHECK_EQ(port_WeaponDefaultStance(index, weapon, 1), 1);
            CHECK_EQ(port_WeaponCpuReach(index, weapon, 418), 418);
            CHECK_EQ(port_WeaponCpuRange(index, weapon, -88), -88);
            CHECK_EQ(port_WeaponSoundKind(index, weapon, 1, FALSE, 5), 5);
            CHECK_EQ(port_WeaponSoundKind(index, weapon, 1, TRUE, 3), 3);
            CHECK_EQ(port_WeaponDropped(index, weapon, 1, 21), 21);
            CHECK_EQ(port_WeaponBank(index, weapon), 0);
        }
    }
    CHECK_EQ(port_WeaponsSessionHash(), 0);
}

/* FNV-1a of 64 bits over a kind, a key and a file's bytes, written again
 * from port_mods.h's description. */
static u64 test_FileBytesHash(
    s32 kind, const char *key, const u8 *bytes, u32 size) {
    u64 hash = (0xCBF29CE484222325ULL ^ (u64)kind) * 0x100000001B3ULL;
    u32 i;

    for (; *key != 0; key++) {
        hash = (hash ^ (u8)*key) * 0x100000001B3ULL;
    }
    for (i = 0; i < size; i++) {
        hash = (hash ^ bytes[i]) * 0x100000001B3ULL;
    }
    return hash;
}

static u64 test_FileHash(s32 kind, const char *key, const char *text) {
    return test_FileBytesHash(
        kind, key, (const u8 *)text, port_TextLength(text));
}

/* ---- a weapon's own bank of sounds ---- */

static void test_PutWord(u8 *at, u32 word) {
    at[0] = (u8)word;
    at[1] = (u8)(word >> 8);
    at[2] = (u8)(word >> 16);
    at[3] = (u8)(word >> 24);
}

/* A bank as the game's weapon banks are (docs/formats/SE.md). */
static void test_MakeBank(u8 *bank) {
    s32 i;

    for (i = 0; i < BANK_SIZE; i++) {
        bank[i] = 0;
    }
    test_PutWord(bank, BANK_TABLE);
    test_PutWord(bank + 4, BANK_VH);
    test_PutWord(bank + 8, BANK_VB);
    test_PutWord(bank + 12, BANK_SAMPLES);
    for (i = 0; i < 16; i++) {
        /* program 0, tone i, note 60 */
        test_PutWord(bank + BANK_TABLE + i * 4, (60u << 11) | ((u32)i << 7));
    }
    bank[BANK_VH] = 'p';
    bank[BANK_VH + 1] = 'B';
    bank[BANK_VH + 2] = 'A';
    bank[BANK_VH + 3] = 'V';
    bank[BANK_VH + 0x12] = 1; /* one program */
    for (i = 0; i < BANK_SAMPLES; i++) {
        bank[BANK_VB + i] = (u8)(i * 7);
    }
}

/* A bank that is one, and every way it may not be. */
static void test_Bank(void) {
    static u8 bank[BANK_SIZE];

    test_MakeBank(bank);
    CHECK(port_WeaponBankProblem(bank, BANK_SIZE) == NULL);
    /* the tail may be a few bytes, or none */
    CHECK(port_WeaponBankProblem(bank, BANK_SIZE - 4) == NULL);
    CHECK(port_WeaponBankProblem(bank, 12) != NULL);
    CHECK(port_WeaponBankProblem(bank, BANK_SIZE - 8) != NULL);
    CHECK(port_WeaponBankProblem(bank, BANK_SIZE + 40) != NULL);
    /* a table of fewer than 16 sounds */
    test_PutWord(bank + 4, BANK_TABLE + 15 * 4);
    CHECK(port_WeaponBankProblem(bank, BANK_SIZE) != NULL);
    test_MakeBank(bank);
    /* no pBAV */
    bank[BANK_VH] = 'q';
    CHECK(port_WeaponBankProblem(bank, BANK_SIZE) != NULL);
    test_MakeBank(bank);
    /* two programs: a VH longer than the room before the samples */
    bank[BANK_VH + 0x12] = 2;
    CHECK(port_WeaponBankProblem(bank, BANK_SIZE) != NULL);
    test_MakeBank(bank);
    /* no samples, and more than the room for them */
    test_PutWord(bank + 12, 0);
    CHECK(port_WeaponBankProblem(bank, BANK_SIZE) != NULL);
    test_PutWord(bank + 12, PORT_WEAPON_BANK_BODY_MAX + 16);
    CHECK(port_WeaponBankProblem(bank, BANK_SIZE) != NULL);
    test_MakeBank(bank);
    /* what stays in memory more than the room for it */
    test_PutWord(bank + 8, PORT_WEAPON_BANK_KEPT_MAX + 4);
    CHECK(port_WeaponBankProblem(bank, PORT_WEAPON_BANK_BYTES) != NULL);
    test_MakeBank(bank);
    /* the offsets not on a word */
    test_PutWord(bank + 4, BANK_VH + 2);
    CHECK(port_WeaponBankProblem(bank, BANK_SIZE) != NULL);
}

/* The weapon of the run's that has this key, or NULL. */
static const PortWeapon *test_Weapon(const char *key) {
    s32 i;

    for (i = 0; i < port_WeaponsCount(); i++) {
        if (test_StringsEqual(port_WeaponAt(i)->key, key)) {
            return port_WeaponAt(i);
        }
    }
    return NULL;
}

/* A made-up file's text, by its path. */
static const char *test_Text(const char *path) {
    return g_made_tree[made_Find(path)].text;
}

/* ... and its size, its bytes where it has zeros in it */
static u32 test_Size(const char *path) {
    return made_Size(&g_made_tree[made_Find(path)]);
}

/* The club's own bank, the second side's: its number, and its file read
 * whole where there is room for it; none for the first side, a weapon
 * with no bank, or a number that is no weapon's. */
static void test_Club(void) {
    static u8 room[PORT_WEAPON_BANK_BYTES];
    const PortWeapon *club = test_Weapon("club");
    s32 bank;

    CHECK(club != NULL && test_StringsEqual(club->bank_key, "club"));
    CHECK_EQ(port_WeaponBank(1, WEAPON_ID_BROADSWORD), 0);
    g_port_weapons.chosen[1] = club;
    bank = port_WeaponBank(1, WEAPON_ID_BROADSWORD);
    CHECK_EQ(bank, port_WeaponPlaceOf(club) + 1);
    CHECK(port_WeaponAt(bank - 1) == club);
    CHECK_EQ(port_WeaponBank(0, WEAPON_ID_BROADSWORD), 0);
    CHECK_EQ(port_WeaponBank(1, WEAPON_ID_KATANA), 0);
    CHECK_EQ(port_WeaponReadBank(bank, room, sizeof(room)), BANK_SIZE);
    CHECK(test_BytesEqual(room, g_made_bank, BANK_SIZE));
    CHECK_EQ(port_WeaponReadBank(bank, room, BANK_SIZE - 1), 0);
    CHECK_EQ(port_WeaponReadBank(0, room, sizeof(room)), 0);
    CHECK_EQ(port_WeaponReadBank(99, room, sizeof(room)), 0);
    /* the yari that stands in has none */
    CHECK_EQ(port_WeaponBank(1, WEAPON_ID_YARI), 0);
    g_port_weapons.chosen[1] = NULL;
}

/* A replay's playback holds the --weapons its recording had (replay.c):
 * a key no mod has holds nothing; the kanabo held for the second side in
 * place of the run's own long katana for the first; held again with none;
 * and the run's own put back, once. `mods` is the mods' hash alone. */
static void test_Hold(u64 mods) {
    const char *wrong[PORT_WEAPON_SIDES] = {"nothing", "kanabo"};
    const char *kanabo[PORT_WEAPON_SIDES] = {NULL, "kanabo"};
    const char *none[PORT_WEAPON_SIDES] = {"", NULL};
    const PortWeapon *long_katana = test_Weapon("katana-long");
    u64 session = port_WeaponsSessionHash();

    CHECK(!port_WeaponsHoldChosen(wrong));
    CHECK(port_WeaponOf(0, WEAPON_ID_KATANA) == long_katana);
    CHECK(port_WeaponOf(1, WEAPON_ID_KATANA) == NULL);
    CHECK(port_WeaponsHoldChosen(kanabo));
    CHECK(port_WeaponOf(0, WEAPON_ID_KATANA) == NULL);
    CHECK(port_WeaponOf(1, WEAPON_ID_KATANA) == test_Weapon("kanabo"));
    CHECK(port_WeaponChosenKey(0) == NULL);
    CHECK(test_StringsEqual(port_WeaponChosenKey(1), "kanabo"));
    CHECK(port_WeaponsModsHash() == mods);
    CHECK(port_WeaponsSessionHash() != session);
    CHECK(port_WeaponsSessionHash() != mods);
    CHECK(port_WeaponsHoldChosen(none));
    CHECK(port_WeaponOf(1, WEAPON_ID_KATANA) == NULL);
    CHECK(port_WeaponsSessionHash() == mods);
    port_WeaponsReleaseChosen();
    CHECK(port_WeaponOf(0, WEAPON_ID_KATANA) == long_katana);
    CHECK(port_WeaponOf(1, WEAPON_ID_KATANA) == NULL);
    CHECK(port_WeaponsSessionHash() == session);
    port_WeaponsReleaseChosen();
    CHECK(port_WeaponOf(0, WEAPON_ID_KATANA) == long_katana);
}

static void test_Run(void) {
    const PortWeapon *long_katana;
    const PortWeapon *yari;
    SVECTOR *points;
    u64 mods;

    CHECK(!port_WeaponsChoose("3=katana-long"));
    CHECK(!port_WeaponsChoose("1:katana-long"));
    CHECK(!port_WeaponsChoose("1="));
    CHECK(port_WeaponsChoose("2=nothing"));
    CHECK(port_WeaponsChoose("1=KATANA-LONG"));
    port_ModsSetFolder("mods");
    port_ModsStart("ignored");
    CHECK_EQ(port_ModsCount(PORT_MOD_WEAPONS), 8);
    CHECK_EQ(port_ModsCount(PORT_MOD_MOTIONS), 3);
    CHECK_EQ(port_ModsCount(PORT_MOD_SOUNDS), 2);
    port_WeaponsStart();
    /* broken.txt is left out: a naginata has three points; huge.txt: its
     * motions are larger than the disc's largest set's file; bad-bank.txt:
     * its bank has no VH; and no-bank.txt: no mod has its bank */
    CHECK_EQ(port_WeaponsCount(), 4);
    CHECK(test_Weapon("bad-bank") == NULL && test_Weapon("no-bank") == NULL);
    long_katana = test_Weapon("katana-long");
    yari = test_Weapon("heavy-yari");
    CHECK(test_Weapon("huge") == NULL);
    CHECK(long_katana != NULL && yari != NULL && test_Weapon("kanabo"));
    CHECK(test_StringsEqual(long_katana->key, "katana-long"));
    CHECK(test_StringsEqual(yari->name, "heavy-yari"));
    /* the new slot is the first fighter's, and only with a katana */
    CHECK(port_WeaponOf(0, WEAPON_ID_KATANA) == long_katana);
    CHECK(port_WeaponOf(1, WEAPON_ID_KATANA) == NULL);
    CHECK(port_WeaponOf(0, WEAPON_ID_LONG_SWORD) == NULL);
    /* the yari that stands in for the game's is everybody's */
    CHECK(port_WeaponOf(0, WEAPON_ID_YARI) == yari);
    CHECK(port_WeaponOf(1, WEAPON_ID_YARI) == yari);
    CHECK(port_WeaponOf(1, WEAPON_ID_COUNT) == NULL);
    points = port_WeaponPoints(0, WEAPON_ID_KATANA, g_own_points);
    CHECK(points != g_own_points && points[0].vz == 1250);
    CHECK(port_WeaponPoints(1, WEAPON_ID_KATANA, g_own_points) == g_own_points);
    /* the yari gives no points of its own */
    CHECK(port_WeaponPoints(1, WEAPON_ID_YARI, g_own_points) == g_own_points);
    CHECK_EQ(port_WeaponSpeed(0, WEAPON_ID_KATANA, 0x1000), 0xE00);
    CHECK_EQ(port_WeaponSpeed(1, WEAPON_ID_KATANA, 0x1000), 0x1000);
    CHECK_EQ(port_WeaponPower(0, WEAPON_ID_KATANA, 0x1000), 0x1400);
    CHECK_EQ(port_WeaponPower(1, WEAPON_ID_YARI, 0xC00), 0x1800);
    /* the models by which of the game's it was: the clans' change, the
     * practice one and the story's stay */
    CHECK_EQ(port_WeaponModel(0, WEAPON_ID_KATANA, 0), 2);
    CHECK_EQ(port_WeaponModel(0, WEAPON_ID_KATANA, 1), 3);
    CHECK_EQ(port_WeaponModel(0, WEAPON_ID_KATANA, 51), 51);
    CHECK_EQ(port_WeaponModel(0, WEAPON_ID_KATANA, 50), 50);
    CHECK_EQ(port_WeaponModel(1, WEAPON_ID_YARI, 8), 8);
    CHECK_EQ(port_WeaponDefaultStance(0, WEAPON_ID_KATANA, 0), 2);
    CHECK_EQ(port_WeaponDefaultStance(1, WEAPON_ID_YARI, 1), 1);
    CHECK_EQ(port_WeaponCpuReach(0, WEAPON_ID_KATANA, 0), 300);
    CHECK_EQ(port_WeaponCpuRange(0, WEAPON_ID_KATANA, 0), 0);
    CHECK_EQ(port_WeaponCpuRange(1, WEAPON_ID_YARI, 936), -16);
    CHECK_EQ(port_WeaponCpuReach(1, WEAPON_ID_YARI, 36), 36);
    /* the session's hash: the weapons' and the motion's files, not the
     * texture, and the one --weapon that found its weapon */
    mods =
        test_FileHash(PORT_MOD_WEAPONS, "katana-long", g_made_tree[3].text) +
        test_FileHash(PORT_MOD_WEAPONS, "heavy-yari", g_made_tree[4].text) +
        test_FileHash(PORT_MOD_WEAPONS, "broken", g_made_tree[5].text) +
        test_FileHash(PORT_MOD_MOTIONS, "u123", g_made_tree[9].text) +
        test_FileHash(PORT_MOD_WEAPONS, "kanabo",
                      test_Text("mods/blades/weapons/kanabo.txt")) +
        test_FileHash(PORT_MOD_WEAPONS, "huge",
                      test_Text("mods/blades/weapons/huge.txt")) +
        test_FileBytesHash(
            PORT_MOD_MOTIONS, "kanabo",
            (const u8 *)test_Text("mods/blades/motions/kanabo.bbm"),
            test_Size("mods/blades/motions/kanabo.bbm")) +
        test_FileHash(PORT_MOD_MOTIONS, "huge",
                      test_Text("mods/blades/motions/huge.bbm")) +
        test_FileHash(PORT_MOD_WEAPONS, "club",
                      test_Text("mods/blades/weapons/club.txt")) +
        test_FileHash(PORT_MOD_WEAPONS, "bad-bank",
                      test_Text("mods/blades/weapons/bad-bank.txt")) +
        test_FileHash(PORT_MOD_WEAPONS, "no-bank",
                      test_Text("mods/blades/weapons/no-bank.txt"));
    CHECK(port_ModsGameplayHash() == mods);
    /* and the session's, the kanabo's own model in it too, and the club's
     * own bank */
    mods += test_FileHash(
        PORT_MOD_MODELS, "kanabo", test_Text("mods/blades/models/kanabo.glb"));
    mods += test_FileBytesHash(PORT_MOD_SOUNDS, "club", g_made_bank, BANK_SIZE);
    CHECK(port_WeaponsSessionHash() != mods);
    /* the mods alone, which a replay is held to, leave the --weapon out;
     * and the replay names the one that found its weapon */
    CHECK(port_WeaponsModsHash() == mods);
    CHECK(port_WeaponChosenKey(0) != NULL &&
          test_StringsEqual(port_WeaponChosenKey(0), "katana-long"));
    CHECK(port_WeaponChosenKey(1) == NULL);
    CHECK(port_WeaponChosenKey(2) == NULL);
    test_Hold(mods);
    g_port_weapons.chosen[0] = NULL;
    CHECK(port_WeaponsSessionHash() == mods);
    /* the long katana was --weapon's; the kanabo is no one's until it is
     * picked */
    CHECK(port_WeaponOf(0, WEAPON_ID_KATANA) == NULL);
    test_Club();
}

/* The weapon select: the katana's two new slots, gone round with L1 and
 * R1 (the game's own among them), picked with Cross, and what each
 * fighter then fights with; the kanabo's own motion set, its file read
 * into the game's room, and its base's rules kept. */
static void test_Pick(void) {
    const PortWeapon *kanabo = test_Weapon("kanabo");
    const PortWeapon *first = port_WeaponVariant(WEAPON_ID_KATANA, 1);
    const PortWeapon *second = port_WeaponVariant(WEAPON_ID_KATANA, 2);
    static u8 room[512];
    const char *shown;
    s32 count;
    s32 set;

    CHECK_EQ(port_WeaponVariantCount(WEAPON_ID_KATANA), 2);
    CHECK_EQ(port_WeaponVariantCount(WEAPON_ID_YARI), 0); /* it replaces */
    CHECK_EQ(port_WeaponVariantCount(WEAPON_ID_NODACHI), 0);
    CHECK(first != NULL && second != NULL && first != second);
    CHECK(first == kanabo || second == kanabo);
    CHECK(port_WeaponVariant(WEAPON_ID_KATANA, 3) == NULL);
    CHECK(port_WeaponVariant(WEAPON_ID_KATANA, 0) == NULL);
    port_WeaponPickReset();
    g_made_sounds = 0;
    g_disp_frame_count = 100;
    /* nothing pressed: the game's own, and nothing picked */
    CHECK(!port_WeaponPickStep(0, WEAPON_ID_KATANA, FALSE, FALSE));
    CHECK(port_WeaponPickShown(0, &count) == NULL);
    CHECK_EQ(count, 2);
    /* R1 twice: the second variant; L1 three times: round to it again */
    CHECK(port_WeaponPickStep(0, WEAPON_ID_KATANA, FALSE, TRUE));
    CHECK(port_WeaponPickStep(0, WEAPON_ID_KATANA, FALSE, TRUE));
    CHECK_EQ(g_port_weapon_pick.variant[0], 2);
    CHECK(port_WeaponPickStep(0, WEAPON_ID_KATANA, TRUE, FALSE));
    CHECK(port_WeaponPickStep(0, WEAPON_ID_KATANA, TRUE, FALSE));
    CHECK(port_WeaponPickStep(0, WEAPON_ID_KATANA, TRUE, FALSE));
    CHECK_EQ(g_port_weapon_pick.variant[0], 2);
    CHECK_EQ(g_made_sounds, 5);
    shown = port_WeaponPickShown(0, &count);
    CHECK(shown != NULL && test_StringsEqual(shown, second->name));
    /* a weapon with none: nothing to go round, and the cursor's move
     * takes the variant back to the game's own */
    CHECK(!port_WeaponPickStep(0, WEAPON_ID_NODACHI, FALSE, TRUE));
    CHECK_EQ(g_port_weapon_pick.variant[0], 0);
    CHECK(port_WeaponPickShown(0, &count) == NULL && count == 0);
    /* the kanabo picked by the first side; the second takes the katana */
    port_WeaponPickStep(0, WEAPON_ID_KATANA, FALSE, FALSE);
    while (port_WeaponVariant(
               WEAPON_ID_KATANA, g_port_weapon_pick.variant[0]) != kanabo) {
        port_WeaponPickStep(0, WEAPON_ID_KATANA, FALSE, TRUE);
    }
    port_WeaponPickTake(0, WEAPON_ID_KATANA);
    port_WeaponPickStep(1, WEAPON_ID_KATANA, FALSE, FALSE);
    port_WeaponPickTake(1, WEAPON_ID_KATANA);
    CHECK(port_WeaponOf(0, WEAPON_ID_KATANA) == kanabo);
    CHECK(port_WeaponOf(1, WEAPON_ID_KATANA) == NULL);
    /* the pick is the katana's alone */
    CHECK(port_WeaponOf(0, WEAPON_ID_LONG_SWORD) == NULL);
    /* its sounds are the character's with the broadsword, in both tables;
     * it falls as the clan's nodachi; the second side's are the game's */
    CHECK_EQ(port_WeaponSoundKind(0, WEAPON_ID_KATANA, 1, FALSE, 2), 8);
    CHECK_EQ(port_WeaponSoundKind(0, WEAPON_ID_KATANA, 0, FALSE, 0), 9);
    CHECK_EQ(port_WeaponSoundKind(0, WEAPON_ID_KATANA, 1, TRUE, 1), 5);
    CHECK_EQ(port_WeaponSoundKind(1, WEAPON_ID_KATANA, 1, FALSE, 2), 2);
    CHECK_EQ(port_WeaponDropped(0, WEAPON_ID_KATANA, 0, 18), 22);
    CHECK_EQ(port_WeaponDropped(0, WEAPON_ID_KATANA, 1, 19), 23);
    CHECK_EQ(port_WeaponDropped(1, WEAPON_ID_KATANA, 1, 19), 19);
    shown = port_WeaponPickShown(0, &count);
    CHECK(shown != NULL && test_StringsEqual(shown, "Kanabo"));
    /* the row is gone three frames on */
    g_disp_frame_count += 3;
    CHECK(port_WeaponPickShown(0, &count) == NULL && count == 0);
    /* its own motion set: class 8 with the base's stance kinds */
    set = port_WeaponMotionSet(0, WEAPON_ID_KATANA, 0x0124);
    CHECK_EQ(set, 0x8124);
    CHECK_EQ(port_WeaponMotionSet(1, WEAPON_ID_KATANA, 0x0124), 0x0124);
    CHECK_EQ(port_WeaponMotionClass(set), WEAPON_ID_KATANA);
    CHECK_EQ(port_WeaponMotionClass(0x3123), 3);
    CHECK_EQ(port_WeaponMotionClass(0x9123), 9); /* no weapon's */
    /* a motion file's header held to its format */
    CHECK(port_WeaponMotionProblem(
              (const u8 *)test_Text("mods/blades/motions/kanabo.bbm"), 20,
              147) == NULL);
    CHECK(port_WeaponMotionProblem((const u8 *)"MC ", 4, 147) != NULL);
    CHECK(port_WeaponMotionProblem(
              (const u8 *)test_Text("mods/blades/motions/kanabo.bbm"), 20,
              0x40) != NULL);
    CHECK(!port_WeaponReadMotions(0x0124, room));
    CHECK(port_WeaponReadMotions(set, room));
    CHECK(test_BytesEqual(room, test_Text("mods/blades/motions/kanabo.bbm"),
                          test_Size("mods/blades/motions/kanabo.bbm")));
    /* choosing again: nothing picked while the side chooses */
    port_WeaponPickStep(0, WEAPON_ID_KATANA, FALSE, FALSE);
    CHECK(port_WeaponOf(0, WEAPON_ID_KATANA) == NULL);
    /* and the select screen loaded again: nothing at all */
    port_WeaponPickTake(0, WEAPON_ID_KATANA);
    CHECK(port_WeaponOf(0, WEAPON_ID_KATANA) == kanabo);
    port_WeaponPickReset();
    CHECK(port_WeaponOf(0, WEAPON_ID_KATANA) == NULL);
}

/* A weapon's file mutated (tests/port/fuzz.h): the reader comes back
 * from each, and a weapon it takes has its key. */
static void test_Fuzz(void) {
    static char mutated[FUZZ_BYTES + 1];
    const char *text = g_made_tree[3].text;
    PortWeapon weapon;
    char problem[128];
    u32 n;

    for (n = 0; n < FUZZ_MUTATIONS; n++) {
        u32 length = fuzz_Mutate(text, port_TextLength(text), n, mutated);

        test_Copy(weapon.key, "test", 5);
        if (port_WeaponParse(
                mutated, length, &weapon, problem, sizeof(problem))) {
            CHECK(weapon.key[0] != 0);
        }
    }
}

void test_Main(void) {
    test_Fuzz();
    test_MakeBank(g_made_bank);
    test_MakeBank(g_made_bad_bank);
    g_made_bad_bank[BANK_VH] = 'x';
    test_File();
    test_Bank();
    test_None();
    test_Run();
    test_Pick();
}
