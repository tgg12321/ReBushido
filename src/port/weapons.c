/* The native port's weapons as data (port_weapons.h; docs/MODS.md,
 * "Weapons and motions"): the mods' `weapons/NAME.txt` read and checked as
 * the program starts, the run's `--weapon`s, and the answers to what the
 * game asks of a fighter's weapon. With no mod's weapon every answer is
 * the game's own value, given back as it came.
 *
 * Nothing here is the game's state (config/port_state.txt): the weapons
 * are read once and only read after, and which one a fighter has is
 * worked out from the game's state each time it is asked. */
#include "common.h"
#include "port_discfiles.h"
#include "port_host.h"
#include "port_mods.h"
#include "port_text.h"
#include "bb2.h"

#define TEXT_END 0
#define LINE_VALUE_SIZE 128
#define PROBLEM_SIZE 160
/* a weapon's file is not larger than this */
#define FILE_BYTES_MAX 0x4000
/* a motion file is its head (the sections' offsets and the first row of
 * stances, docs/formats/BBM.md) at the least */
#define MOTION_FILE_LEAST 0x80
/* a motion set's stance kinds, below its weapon class (MOTION_SET) */
#define MOTION_SET_KINDS 0xFFF
#define MOTION_SET_CLASS_SHIFT 12
/* a point's coordinates, from the hand: the yari's tip is 1,930 out */
#define POINT_MAX 8192
/* the CPU's numbers (cpu_data.c): a reach is kept in units of 2 and a
 * range in units of 8, signed */
#define CPU_REACH_UNIT 2
#define CPU_REACH_MAX (255 * CPU_REACH_UNIT)
#define CPU_RANGE_UNIT 8
#define CPU_RANGE_MIN (-128 * CPU_RANGE_UNIT)
#define CPU_RANGE_MAX (127 * CPU_RANGE_UNIT)
/* the stances a fight can begin in: the first, second or third */
#define STANCE_LAST 2
/* a factor's fraction: four digits after the point at most, its scale
 * stopping short of this */
#define FRACTION_SCALE_MAX 10000
/* a point is three numbers, and a weapon has two at least */
#define POINT_COORDS 3
#define POINTS_MIN 2
#define DECIMAL 10
#define FNV_OFFSET 0xCBF29CE484222325ULL
#define FNV_PRIME 0x100000001B3ULL
#define CLANS 2

static const char * const g_port_weapon_id_names[WEAPON_ID_COUNT] = {
    "katana",   "long_sword", "nodachi",  "broadsword",
    "naginata", "yari",       "long_gun", "short_gun"};

static struct {
    s32 count;
    PortWeapon weapons[PORT_WEAPONS_MAX];
    /* the one that stands in for each of the game's weapons, or NULL */
    const PortWeapon *replacing[WEAPON_ID_COUNT];
    /* `--weapon`: what each side was told, and the weapon it is */
    char chosen_key[PORT_WEAPON_SIDES][PORT_WEAPON_KEY_SIZE];
    const PortWeapon *chosen[PORT_WEAPON_SIDES];
} g_port_weapons;

/* ---- text ---- */

static void port_WeaponSay(char *out, u32 room, const char *format, ...) {
    PortArgs args;

    if (out == NULL || room == 0) {
        return;
    }
    PORT_ARGS_START(args, format);
    port_FormatText(out, room, format, args);
    PORT_ARGS_END(args);
}

/* Whether the `length` characters at `text` are `word`, letters of
 * either case, `-` the same as `_`. */
static s32 port_WeaponWordIs(const char *text, u32 length, const char *word) {
    u32 i;

    for (i = 0; i < length; i++) {
        char character = port_TextLower(text[i]);

        if (character == '-') {
            character = '_';
        }
        if (word[i] == TEXT_END || character != word[i]) {
            return FALSE;
        }
    }
    return word[length] == TEXT_END;
}

static void port_WeaponCopy(char *out, u32 room, const char *text, u32 length) {
    u32 i;

    for (i = 0; i < length && i + 1 < room; i++) {
        out[i] = text[i];
    }
    out[i] = TEXT_END;
}

s32 port_WeaponIdOf(const char *name, u32 length) {
    s32 id;

    for (id = 0; id < WEAPON_ID_COUNT; id++) {
        if (port_WeaponWordIs(name, length, g_port_weapon_id_names[id])) {
            return id;
        }
    }
    return -1;
}

const char *port_WeaponIdName(s32 weapon_id) {
    return weapon_id >= 0 && weapon_id < WEAPON_ID_COUNT
               ? g_port_weapon_id_names[weapon_id]
               : "none";
}

/* The whole numbers of a value, separated by spaces or commas, into
 * `numbers` (`room` of them): how many, or -1 for something that is not
 * one, or for more than there is room for. */
static s32 port_WeaponNumbers(
    const char *value, u32 length, s32 *numbers, s32 room) {
    char word[LINE_VALUE_SIZE];
    s32 count = 0;
    u32 at = 0;

    while (at < length) {
        u32 start;

        while (
            at < length && (port_TextIsSpace(value[at]) || value[at] == ',')) {
            at++;
        }
        if (at == length) {
            break;
        }
        start = at;
        while (
            at < length && !port_TextIsSpace(value[at]) && value[at] != ',') {
            at++;
        }
        if (count >= room || at - start >= sizeof(word)) {
            return -1;
        }
        port_WeaponCopy(word, sizeof(word), value + start, at - start);
        if (!port_ParseNumber(word, &numbers[count])) {
            return -1;
        }
        count++;
    }
    return count;
}

/* A factor such as `1`, `1.25` or `0.875`, as so many
 * PORT_WEAPON_SCALE_ONEs (rounded down): TRUE, or FALSE for anything
 * else. */
static s32 port_WeaponFactor(const char *value, u32 length, s32 *factor) {
    u32 whole = 0;
    u32 fraction = 0;
    u32 scale = 1;
    u32 digits = 0;
    u32 at = 0;

    if (length == 0) {
        return FALSE;
    }
    while (at < length && value[at] >= '0' && value[at] <= '9') {
        whole = whole * DECIMAL + (u32)(value[at] - '0');
        if (whole > PORT_WEAPON_SCALE_MAX / PORT_WEAPON_SCALE_ONE) {
            return FALSE;
        }
        at++;
        digits++;
    }
    if (at < length && value[at] == '.') {
        at++;
        while (at < length && value[at] >= '0' && value[at] <= '9') {
            if (scale >= FRACTION_SCALE_MAX) {
                return FALSE;
            }
            fraction = fraction * DECIMAL + (u32)(value[at] - '0');
            scale *= DECIMAL;
            at++;
            digits++;
        }
    }
    if (at != length || digits == 0) {
        return FALSE;
    }
    *factor = (s32)(whole * PORT_WEAPON_SCALE_ONE +
                    fraction * PORT_WEAPON_SCALE_ONE / scale);
    return TRUE;
}

/* ---- a weapon's file ---- */

/* the names a file may say, each once */
enum {
    SAID_FORMAT = 1 << 0,
    SAID_NAME = 1 << 1,
    SAID_BASE = 1 << 2,
    SAID_REPLACES = 1 << 3,
    SAID_POINTS = 1 << 4,
    SAID_SPEED = 1 << 5,
    SAID_POWER = 1 << 6,
    SAID_MODELS = 1 << 7,
    SAID_PRACTICE = 1 << 8,
    SAID_STANCE = 1 << 9,
    SAID_CPU_REACH = 1 << 10,
    SAID_CPU_RANGE = 1 << 11,
    SAID_MODEL = 1 << 12,
    SAID_MOTIONS = 1 << 13,
    SAID_SOUNDS = 1 << 14,
    SAID_DROPPED = 1 << 15,
    SAID_BANK = 1 << 16
};

/* Whether `model` is one a weapon in a hand can be: one of the models the
 * game gives a weapon of the same sort as `base`, blade or gun (in team
 * battles and practice, `practice`). Every other model is a sub-weapon's,
 * a scabbard's or the story's, which the game loads otherwise. */
static s32 port_WeaponModelFits(s32 base, s32 practice, s32 model) {
    s32 weapon;
    s32 clan;

    for (weapon = 0; weapon < WEAPON_ID_COUNT; weapon++) {
        if (WEAPON_IS_GUN(weapon) != WEAPON_IS_GUN(base)) {
            continue;
        }
        if (practice) {
            if (g_fighter_practice_weapon_models[weapon] == model) {
                return TRUE;
            }
            continue;
        }
        for (clan = 0; clan < CLANS; clan++) {
            if (g_fighter_clan_weapon_models[weapon][clan] == model) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

/* A mod's file's key, as the mods' table has it (port_mods.h): the name
 * in small letters, without an ending or a folder. FALSE for none, one
 * too long, or one with a folder in it. */
static s32 port_WeaponTakeKey(char *out, const char *value, u32 length) {
    u32 i;

    if (length == 0 || length >= PORT_WEAPON_KEY_SIZE) {
        return FALSE;
    }
    for (i = 0; i < length; i++) {
        if (value[i] == '/' || value[i] == '\\' || value[i] == '.' ||
            value[i] < ' ') {
            return FALSE;
        }
        out[i] = port_TextLower(value[i]);
    }
    out[length] = TEXT_END;
    return TRUE;
}

/* One line's name and value into the weapon: NULL, or why it cannot be. */
static const char *port_WeaponTakeLine(
    PortWeapon *weapon, u32 *said, const char *name, u32 name_length,
    const char *value, u32 value_length) {
    s32 numbers[PORT_WEAPON_POINTS_MAX * POINT_COORDS + 1];
    u32 bit;
    s32 count;
    s32 i;

    if (port_WeaponWordIs(name, name_length, "format")) {
        bit = SAID_FORMAT;
    } else if (port_WeaponWordIs(name, name_length, "name")) {
        bit = SAID_NAME;
    } else if (port_WeaponWordIs(name, name_length, "base")) {
        bit = SAID_BASE;
    } else if (port_WeaponWordIs(name, name_length, "replaces")) {
        bit = SAID_REPLACES;
    } else if (port_WeaponWordIs(name, name_length, "points")) {
        bit = SAID_POINTS;
    } else if (port_WeaponWordIs(name, name_length, "speed")) {
        bit = SAID_SPEED;
    } else if (port_WeaponWordIs(name, name_length, "power")) {
        bit = SAID_POWER;
    } else if (port_WeaponWordIs(name, name_length, "models")) {
        bit = SAID_MODELS;
    } else if (port_WeaponWordIs(name, name_length, "practice_model")) {
        bit = SAID_PRACTICE;
    } else if (port_WeaponWordIs(name, name_length, "default_stance")) {
        bit = SAID_STANCE;
    } else if (port_WeaponWordIs(name, name_length, "cpu_reach")) {
        bit = SAID_CPU_REACH;
    } else if (port_WeaponWordIs(name, name_length, "cpu_range")) {
        bit = SAID_CPU_RANGE;
    } else if (port_WeaponWordIs(name, name_length, "model")) {
        bit = SAID_MODEL;
    } else if (port_WeaponWordIs(name, name_length, "motions")) {
        bit = SAID_MOTIONS;
    } else if (port_WeaponWordIs(name, name_length, "sounds")) {
        bit = SAID_SOUNDS;
    } else if (port_WeaponWordIs(name, name_length, "dropped")) {
        bit = SAID_DROPPED;
    } else if (port_WeaponWordIs(name, name_length, "bank")) {
        bit = SAID_BANK;
    } else if (port_WeaponWordIs(name, name_length, "author") ||
               port_WeaponWordIs(name, name_length, "about")) {
        return NULL;
    } else {
        return "a name a weapon's file does not have";
    }
    if (*said & bit) {
        return "said twice";
    }
    *said |= bit;
    count = port_WeaponNumbers(
        value, value_length, numbers, sizeof(numbers) / sizeof(numbers[0]));
    switch (bit) {
    case SAID_FORMAT:
        if (count != 1 || numbers[0] < 1) {
            return "format takes the format's number, 1";
        }
        if (numbers[0] > PORT_WEAPON_FORMAT) {
            return "a later format than this program reads (4): a later "
                   "ReBushido is needed";
        }
        weapon->format = numbers[0];
        break;
    case SAID_NAME:
        port_WeaponCopy(
            weapon->name, sizeof(weapon->name), value, value_length);
        break;
    case SAID_BASE:
        weapon->base = port_WeaponIdOf(value, value_length);
        if (weapon->base < 0) {
            return "base is one of katana, long_sword, nodachi, broadsword, "
                   "naginata, yari, long_gun, short_gun";
        }
        break;
    case SAID_REPLACES:
        if (port_WeaponWordIs(value, value_length, "yes")) {
            weapon->replaces = TRUE;
        } else if (port_WeaponWordIs(value, value_length, "no")) {
            weapon->replaces = FALSE;
        } else {
            return "replaces is yes or no";
        }
        break;
    case SAID_POINTS:
        if (count < POINTS_MIN * POINT_COORDS || count % POINT_COORDS != 0) {
            return "points takes x y z of each point, from the tip to the "
                   "hand";
        }
        for (i = 0; i < count; i++) {
            if (numbers[i] < -POINT_MAX || numbers[i] > POINT_MAX) {
                return "a point's x, y and z are from -8192 to 8192";
            }
        }
        weapon->point_count = count / POINT_COORDS;
        for (i = 0; i < weapon->point_count; i++) {
            weapon->points[i].vx = (s16)numbers[i * POINT_COORDS];
            weapon->points[i].vy = (s16)numbers[i * POINT_COORDS + 1];
            weapon->points[i].vz = (s16)numbers[i * POINT_COORDS + 2];
            weapon->points[i].pad = 0;
        }
        break;
    case SAID_SPEED:
    case SAID_POWER:
        if (!port_WeaponFactor(value, value_length, &i) ||
            i < PORT_WEAPON_SCALE_MIN || i > PORT_WEAPON_SCALE_MAX) {
            return "speed and power are factors such as 1.25, from 0.0625 "
                   "to 4";
        }
        if (bit == SAID_SPEED) {
            weapon->speed = i;
        } else {
            weapon->power = i;
        }
        break;
    case SAID_MODELS:
        if (count != CLANS) {
            return "models takes two models' numbers, the Narukagami's and "
                   "the Shainto's";
        }
        weapon->models[0] = numbers[0];
        weapon->models[1] = numbers[1];
        break;
    case SAID_PRACTICE:
        if (count != 1) {
            return "practice_model takes a model's number";
        }
        weapon->practice_model = numbers[0];
        break;
    case SAID_STANCE:
        if (count != 1 || numbers[0] < 0 || numbers[0] > STANCE_LAST) {
            return "default_stance is 0, 1 or 2";
        }
        weapon->default_stance = numbers[0];
        break;
    case SAID_MODEL:
    case SAID_MOTIONS:
        if (!port_WeaponTakeKey(
                bit == SAID_MODEL ? weapon->model_key : weapon->motions_key,
                value, value_length)) {
            return bit == SAID_MODEL
                       ? "model takes the name of a mod's models/NAME.glb"
                       : "motions takes the name of a mod's motions/NAME.bbm";
        }
        break;
    case SAID_BANK:
        if (!port_WeaponTakeKey(weapon->bank_key, value, value_length)) {
            return "bank takes the name of a mod's sounds/NAME.se";
        }
        break;
    case SAID_SOUNDS:
    case SAID_DROPPED:
        i = port_WeaponIdOf(value, value_length);
        if (i < 0) {
            return bit == SAID_SOUNDS
                       ? "sounds is the weapon whose sounds it makes: katana, "
                         "long_sword, nodachi, broadsword, naginata, yari, "
                         "long_gun, short_gun"
                       : "dropped is the weapon whose dropped weapon it "
                         "becomes: katana, long_sword, nodachi, broadsword, "
                         "naginata, yari, long_gun, short_gun";
        }
        if (bit == SAID_SOUNDS) {
            weapon->sounds = i;
        } else {
            weapon->dropped = i;
        }
        break;
    case SAID_CPU_REACH:
        if (count != 1 || numbers[0] < 0 || numbers[0] > CPU_REACH_MAX ||
            numbers[0] % CPU_REACH_UNIT != 0) {
            return "cpu_reach is an even number from 0 to 510";
        }
        weapon->cpu_reach = numbers[0];
        break;
    default:
        if (count != 1 || numbers[0] < CPU_RANGE_MIN ||
            numbers[0] > CPU_RANGE_MAX || numbers[0] % CPU_RANGE_UNIT != 0) {
            return "cpu_range is a number of eights from -1024 to 1016";
        }
        weapon->cpu_range = numbers[0];
        break;
    }
    return NULL;
}

/* What the whole file said, checked together: NULL, or why it cannot be
 * used. */
static const char *port_WeaponCheck(const PortWeapon *weapon, u32 said) {
    if (!(said & SAID_FORMAT)) {
        return "no `format = 1`";
    }
    if (!(said & SAID_BASE)) {
        return "no `base =`: the weapon whose model and motions it has";
    }
    if ((said & (SAID_MODEL | SAID_MOTIONS)) &&
        weapon->format < PORT_WEAPON_FORMAT_OWN_FILES) {
        return "model and motions are format 2's: say `format = 2`";
    }
    if ((said & (SAID_SOUNDS | SAID_DROPPED)) &&
        weapon->format < PORT_WEAPON_FORMAT_SOUNDS) {
        return "sounds and dropped are format 3's: say `format = 3`";
    }
    if ((said & SAID_BANK) && weapon->format < PORT_WEAPON_FORMAT_BANK) {
        return "bank is format 4's: say `format = 4`";
    }
    /* a blade's sounds are a blade's, a gun's a gun's: the team battles'
     * table has the blades' alone */
    if (weapon->sounds != PORT_WEAPON_UNSET && weapon->base >= 0 &&
        WEAPON_IS_GUN(weapon->sounds) != WEAPON_IS_GUN(weapon->base)) {
        return WEAPON_IS_GUN(weapon->base)
                   ? "sounds: a gun's sounds are a gun's, long_gun or "
                     "short_gun"
                   : "sounds: a blade's sounds are a blade's, katana to "
                     "yari";
    }
    if (weapon->point_count != 0 &&
        weapon->point_count != g_fighter_weapon_point_counts[weapon->base]) {
        return g_fighter_weapon_point_counts[weapon->base] == 2
                   ? "points: this base's weapon has two points, the tip "
                     "and the hand's end"
                   : "points: this base's weapon has three points, the "
                     "tip, where the blade meets the shaft and the butt";
    }
    if (weapon->models[0] != PORT_WEAPON_UNSET &&
        (!port_WeaponModelFits(weapon->base, FALSE, weapon->models[0]) ||
         !port_WeaponModelFits(weapon->base, FALSE, weapon->models[1]))) {
        return WEAPON_IS_GUN(weapon->base)
                   ? "models: a gun's are 46 and 47"
                   : "models: a blade's are 0 to 9 (two a weapon)";
    }
    if (weapon->practice_model != PORT_WEAPON_UNSET &&
        !port_WeaponModelFits(weapon->base, TRUE, weapon->practice_model)) {
        return "practice_model: one of 51 to 56";
    }
    return NULL;
}

/* A weapon's file a line at a time (port_weapons.h): the first line
 * that is wrong ends it. */
s32 port_WeaponParse(
    const char *text, u32 length, PortWeapon *weapon, char *problem, u32 room) {
    u32 said = 0;
    s32 line = 0;
    u32 at = 0;
    const char *why;

    if (problem != NULL && room > 0) {
        problem[0] = TEXT_END;
    }
    weapon->name[0] = TEXT_END;
    weapon->format = 0;
    weapon->base = -1;
    weapon->replaces = FALSE;
    weapon->point_count = 0;
    weapon->speed = PORT_WEAPON_SCALE_ONE;
    weapon->power = PORT_WEAPON_SCALE_ONE;
    weapon->models[0] = PORT_WEAPON_UNSET;
    weapon->models[1] = PORT_WEAPON_UNSET;
    weapon->practice_model = PORT_WEAPON_UNSET;
    weapon->default_stance = PORT_WEAPON_UNSET;
    weapon->cpu_reach = PORT_WEAPON_UNSET;
    weapon->cpu_range = PORT_WEAPON_CPU_UNSET;
    weapon->model_key[0] = TEXT_END;
    weapon->motions_key[0] = TEXT_END;
    weapon->motion_number = PORT_WEAPON_UNSET;
    weapon->sounds = PORT_WEAPON_UNSET;
    weapon->dropped = PORT_WEAPON_UNSET;
    weapon->bank_key[0] = TEXT_END;
    while (at < length) {
        u32 start = at;
        u32 end;
        u32 equals;
        u32 name_end;
        u32 value_start;

        line++;
        while (at < length && text[at] != '\n') {
            at++;
        }
        end = at;
        at++;
        /* a comment runs to the line's end */
        for (equals = start; equals < end; equals++) {
            if (text[equals] == '#') {
                end = equals;
                break;
            }
        }
        while (start < end && port_TextIsSpace(text[start])) {
            start++;
        }
        while (end > start && port_TextIsSpace(text[end - 1])) {
            end--;
        }
        if (start == end) {
            continue;
        }
        for (equals = start; equals < end && text[equals] != '='; equals++) {
        }
        name_end = equals;
        while (name_end > start && port_TextIsSpace(text[name_end - 1])) {
            name_end--;
        }
        value_start = equals + 1;
        while (value_start < end && port_TextIsSpace(text[value_start])) {
            value_start++;
        }
        if (equals == end || name_end == start) {
            why = "not NAME = VALUE";
        } else {
            why = port_WeaponTakeLine(
                weapon, &said, text + start, name_end - start,
                text + value_start, value_start < end ? end - value_start : 0);
        }
        if (why != NULL) {
            port_WeaponSay(problem, room, "line %d: %s", line, why);
            return FALSE;
        }
    }
    why = port_WeaponCheck(weapon, said);
    if (why != NULL) {
        port_WeaponSay(problem, room, "%s", why);
        return FALSE;
    }
    if (weapon->name[0] == TEXT_END) {
        port_WeaponCopy(weapon->name, sizeof(weapon->name), weapon->key,
                        port_TextLength(weapon->key));
    }
    return TRUE;
}

/* ---- the run's weapons ---- */

s32 port_WeaponsChoose(const char *side_and_key) {
    s32 side;
    u32 length;

    if ((side_and_key[0] != '1' && side_and_key[0] != '2') ||
        side_and_key[1] != '=' || side_and_key[2] == TEXT_END) {
        return FALSE;
    }
    side = side_and_key[0] - '1';
    length = port_TextLength(side_and_key + 2);
    if (length >= PORT_WEAPON_KEY_SIZE) {
        return FALSE;
    }
    port_WeaponCopy(
        g_port_weapons.chosen_key[side],
        sizeof(g_port_weapons.chosen_key[side]), side_and_key + 2, length);
    for (length = 0; g_port_weapons.chosen_key[side][length] != TEXT_END;
         length++) {
        g_port_weapons.chosen_key[side][length] =
            port_TextLower(g_port_weapons.chosen_key[side][length]);
    }
    return TRUE;
}

/* One mod's weapon's file, read and checked: kept, or left out with
 * the reason in the log. */
/* The room the game has for a fighter's motion file: the largest of the
 * disc's motion sets' files (every .BBM of MOTION/ but COMMON.BBM:
 * U123.BBM and the rest, docs/formats/BBM.md), which it reads into either
 * slot. */
static u32 port_WeaponMotionRoom(void) {
    static const char folder[] = "MOTION/";
    const PortDiscFile *file;
    u32 room = 0;
    u32 i;

    for (i = 0; (file = port_DiscFileNumber(i)) != NULL; i++) {
        const char *name = file->path + file->name_at;
        u32 at;

        for (at = 0; folder[at] != TEXT_END && port_TextLower(file->path[at]) ==
                                                   port_TextLower(folder[at]);
             at++) {
        }
        if (folder[at] != TEXT_END || at != file->name_at ||
            !port_TextEndsWith(name, ".BBM") ||
            port_WeaponWordIs(name, port_TextLength(name), "common.bbm")) {
            continue;
        }
        room = file->size > room ? file->size : room;
    }
    return room;
}

/* ---- a weapon's own bank of sounds ---- */

/* A VAB pack's head (docs/formats/SE.md): the offsets of the sounds'
 * table, the VH and the VB from the pack's start, and the VB's size; and
 * in the VH, its `pBAV`, where the count of programs is, and its size,
 * the programs' and the samples' tables around ps programs' tones. */
#define BANK_HEAD_WORDS 4
#define BANK_WORD 4
#define BANK_HEAD_BYTES (BANK_HEAD_WORDS * BANK_WORD)
#define BANK_VH_MAGIC 0x56414270 /* "pBAV" */
#define BANK_VH_PROGRAMS_AT 0x12
#define BANK_VH_FIXED_BYTES (0x20 + 0x800 + 0x200)
#define BANK_VH_PROGRAM_BYTES 0x200

static u32 port_WeaponWordAt(const u8 *bytes, u32 at) {
    return (u32)bytes[at] | ((u32)bytes[at + 1] << 8) |
           ((u32)bytes[at + 2] << 16) | ((u32)bytes[at + 3] << 24);
}

/* A fighter's motion file's header (docs/formats/BBM.md, "Layout"): `MW`,
 * a 0, its rows of per-stance moves, and the four sections' places, each
 * after the header and the one before it and inside the file. */
#define MOTION_HEAD 0x14
#define MOTION_ROWS_AT 3
#define MOTION_ROWS_MOST 32
#define MOTION_PLACES_AT 4
#define MOTION_PLACES 4
#define MOTION_PLACE_BYTES 4

/* (port_weapons.h) A motion file's header held to its layout. */
const char *port_WeaponMotionProblem(const u8 *head, u32 got, u32 size) {
    u32 last = MOTION_HEAD;
    s32 i;

    if (got < MOTION_HEAD || size < MOTION_HEAD) {
        return "shorter than a motion file's header";
    }
    if (head[0] != 'M' || head[1] != 'W' || head[2] != 0) {
        return "not a fighter's motion file (it does not begin MW)";
    }
    if (head[MOTION_ROWS_AT] == 0 || head[MOTION_ROWS_AT] > MOTION_ROWS_MOST) {
        return "its header's rows of moves are none, or too many";
    }
    for (i = 0; i < MOTION_PLACES; i++) {
        const u8 *at = head + MOTION_PLACES_AT + i * MOTION_PLACE_BYTES;
        u32 place =
            (u32)at[0] | (u32)at[1] << 8 | (u32)at[2] << 16 | (u32)at[3] << 24;

        if (place < last || place > size) {
            return "a section's place is before the one ahead of it, or "
                   "past the file's end";
        }
        last = place;
    }
    return NULL;
}

/* (port_weapons.h) The rules a bank is held to, in the order a file is
 * laid out: the head, the table, the VH, the samples. */
const char *port_WeaponBankProblem(const u8 *pack, u32 size) {
    u32 table;
    u32 head;
    u32 body;
    u32 body_size;
    u32 programs;

    if (size < BANK_HEAD_BYTES) {
        return "shorter than a bank's head";
    }
    table = port_WeaponWordAt(pack, 0);
    head = port_WeaponWordAt(pack, BANK_WORD);
    body = port_WeaponWordAt(pack, 2 * BANK_WORD);
    body_size = port_WeaponWordAt(pack, 3 * BANK_WORD);
    if (table < BANK_HEAD_BYTES || table % BANK_WORD != 0 ||
        head % BANK_WORD != 0 || body % BANK_WORD != 0 ||
        head < table + PORT_WEAPON_BANK_SOUNDS * BANK_WORD) {
        return "its head's offsets are not a bank's: the table of its "
               "sounds (16 at least), then the VH, each on a word";
    }
    if (body > PORT_WEAPON_BANK_KEPT_MAX || body > size ||
        head + BANK_VH_PROGRAMS_AT + 2 > body) {
        return "its sounds' table and VH are more than 4,096 bytes (one or "
               "two programs)";
    }
    if (port_WeaponWordAt(pack, head) != BANK_VH_MAGIC) {
        return "no VH (pBAV) where its head says";
    }
    programs = (u32)pack[head + BANK_VH_PROGRAMS_AT] |
               ((u32)pack[head + BANK_VH_PROGRAMS_AT + 1] << 8);
    if (programs == 0 ||
        head + BANK_VH_FIXED_BYTES + programs * BANK_VH_PROGRAM_BYTES > body) {
        return "its VH is not as long as its programs make it";
    }
    if (body_size == 0 || body_size > PORT_WEAPON_BANK_BODY_MAX) {
        return "its samples are more than 61,440 bytes, or none";
    }
    if (body + body_size > size ||
        size > body + body_size + PORT_WEAPON_BANK_TAIL_MAX) {
        return "its samples are not the rest of the file";
    }
    return NULL;
}

/* A weapon's `bank =` there and a bank, as the program starts: FALSE
 * and why where not. */
static s32 port_WeaponBankFound(
    const PortWeapon *weapon, char *problem, u32 room) {
    static u8 head[PORT_WEAPON_BANK_KEPT_MAX];
    const char *path = port_ModFind(PORT_MOD_SOUNDS, weapon->bank_key);
    const char *why;
    u32 size;
    u32 got;

    if (path == NULL) {
        port_WeaponSay(
            problem, room, "bank: no mod has sounds/%s.se", weapon->bank_key);
        return FALSE;
    }
    size = port_ModFileSize(path);
    if (size > PORT_WEAPON_BANK_BYTES) {
        port_WeaponSay(problem, room,
                       "bank: sounds/%s.se is %u bytes, more than a weapon's "
                       "bank may be (%u)",
                       weapon->bank_key, size, (u32)PORT_WEAPON_BANK_BYTES);
        return FALSE;
    }
    got = port_ModReadFile(path, head, sizeof(head));
    why = got == (size < sizeof(head) ? size : (u32)sizeof(head))
              ? port_WeaponBankProblem(head, size)
              : "cannot be read";
    if (why != NULL) {
        port_WeaponSay(
            problem, room, "bank: sounds/%s.se: %s", weapon->bank_key, why);
        return FALSE;
    }
    port_Log("weapons: %s: its own bank of sounds, sounds/%s.se, %u bytes, "
             "%u of samples\n",
             weapon->key, weapon->bank_key, size,
             port_WeaponWordAt(head, 3 * BANK_WORD));
    return TRUE;
}

/* A weapon's own files, as the program starts: its motion file there and
 * no larger than the game's room for one (it is read into the game's
 * memory, and is how the game plays), and a number of its own; its model
 * only said in the log if missing (it is the picture's). FALSE and why
 * where the weapon cannot be used. */
static s32 port_WeaponOwnFiles(PortWeapon *weapon, char *problem, u32 room) {
    const char *path;
    u32 size;
    u32 motion_room;
    s32 used = 0;
    s32 i;

    if (weapon->model_key[0] != TEXT_END &&
        port_ModFind(PORT_MOD_MODELS, weapon->model_key) == NULL) {
        port_Log("weapons: %s: no mod has models/%s.glb: the base's model is "
                 "drawn\n",
                 weapon->key, weapon->model_key);
    }
    if (weapon->bank_key[0] != TEXT_END &&
        !port_WeaponBankFound(weapon, problem, room)) {
        return FALSE;
    }
    if (weapon->motions_key[0] == TEXT_END) {
        return TRUE;
    }
    path = port_ModFind(PORT_MOD_MOTIONS, weapon->motions_key);
    if (path == NULL) {
        port_WeaponSay(problem, room, "motions: no mod has motions/%s.bbm",
                       weapon->motions_key);
        return FALSE;
    }
    size = port_ModFileSize(path);
    motion_room = port_WeaponMotionRoom();
    if (size < MOTION_FILE_LEAST || size > motion_room) {
        port_WeaponSay(
            problem, room,
            "motions: %s.bbm is %u bytes; a motion file is %u to "
            "%u (the game's room for one)",
            weapon->motions_key, size, MOTION_FILE_LEAST, motion_room);
        return FALSE;
    }
    {
        /* its header, before the game's reader trusts it */
        u8 head[MOTION_HEAD];
        u32 got = port_ModReadFile(path, head, sizeof(head));
        const char *why = port_WeaponMotionProblem(head, got, size);

        if (why != NULL) {
            port_WeaponSay(
                problem, room, "motions: %s.bbm: %s", weapon->motions_key, why);
            return FALSE;
        }
    }
    for (i = 0; i < g_port_weapons.count; i++) {
        used += g_port_weapons.weapons[i].motion_number != PORT_WEAPON_UNSET;
    }
    if (used >= PORT_WEAPON_MOTION_FILES) {
        port_WeaponSay(problem, room,
                       "motions: more than %d weapons have motions of their "
                       "own",
                       PORT_WEAPON_MOTION_FILES);
        return FALSE;
    }
    weapon->motion_number = used;
    return TRUE;
}

/* One mod's weapon file, read, checked and its own files found: into the
 * table, or left out with the reason in the log. */
static void port_WeaponsRead(const char *key, const char *path) {
    static char text[FILE_BYTES_MAX];
    char problem[PROBLEM_SIZE];
    PortWeapon *weapon;
    u32 size = port_ModFileSize(path);
    u32 got;

    if (g_port_weapons.count >= PORT_WEAPONS_MAX) {
        port_Log("weapons: %s (%s): more than %d weapons; left out\n", key,
                 path, PORT_WEAPONS_MAX);
        return;
    }
    if (size > sizeof(text)) {
        port_Log("weapons: %s (%s): %u bytes, more than a weapon's file may "
                 "be (%u); left out\n",
                 key, path, size, (u32)sizeof(text));
        return;
    }
    got = port_ModReadFile(path, text, sizeof(text));
    weapon = &g_port_weapons.weapons[g_port_weapons.count];
    port_WeaponCopy(
        weapon->key, sizeof(weapon->key), key, port_TextLength(key));
    if (got != size) {
        port_Log("weapons: %s (%s) cannot be read; left out\n", key, path);
        return;
    }
    if (!port_WeaponParse(text, got, weapon, problem, sizeof(problem)) ||
        !port_WeaponOwnFiles(weapon, problem, sizeof(problem))) {
        port_Log("weapons: %s (%s): %s; left out\n", key, path, problem);
        return;
    }
    g_port_weapons.count++;
}

/* Every mod's weapons (port_weapons.h), in the mods' order: which
 * stands in for which of the game's (the last in the order where two
 * do), and the weapon each --weapon names. */
void port_WeaponsStart(void) {
    const char *key;
    const char *path;
    s32 side;
    s32 i;

    for (i = 0; port_ModFileOf(PORT_MOD_WEAPONS, i, &key, &path); i++) {
        port_WeaponsRead(key, path);
    }
    for (i = 0; i < g_port_weapons.count; i++) {
        const PortWeapon *weapon = &g_port_weapons.weapons[i];

        port_Log("weapons: %s (\"%s\"): %s %s, %d points, speed %d/4096, "
                 "power %d/4096\n",
                 weapon->key, weapon->name,
                 weapon->replaces ? "stands in for the" : "a new slot on the",
                 port_WeaponIdName(weapon->base),
                 weapon->point_count != 0
                     ? weapon->point_count
                     : g_fighter_weapon_point_counts[weapon->base],
                 weapon->speed, weapon->power);
        if (weapon->sounds != PORT_WEAPON_UNSET ||
            weapon->dropped != PORT_WEAPON_UNSET) {
            port_Log("weapons: %s: the %s's sounds, dropped as the %s is\n",
                     weapon->key,
                     port_WeaponIdName(weapon->sounds != PORT_WEAPON_UNSET
                                           ? weapon->sounds
                                           : weapon->base),
                     port_WeaponIdName(weapon->dropped != PORT_WEAPON_UNSET
                                           ? weapon->dropped
                                           : weapon->base));
        }
        if (weapon->replaces) {
            if (g_port_weapons.replacing[weapon->base] != NULL) {
                port_Log("weapons: %s stands in for the %s over %s, which "
                         "comes before it\n",
                         weapon->key, port_WeaponIdName(weapon->base),
                         g_port_weapons.replacing[weapon->base]->key);
            }
            g_port_weapons.replacing[weapon->base] = weapon;
        }
    }
    for (side = 0; side < PORT_WEAPON_SIDES; side++) {
        if (g_port_weapons.chosen_key[side][0] == TEXT_END) {
            continue;
        }
        for (i = 0; i < g_port_weapons.count; i++) {
            if (port_TextsEqual(g_port_weapons.weapons[i].key,
                                g_port_weapons.chosen_key[side])) {
                g_port_weapons.chosen[side] = &g_port_weapons.weapons[i];
            }
        }
        if (g_port_weapons.chosen[side] == NULL) {
            port_Log("weapons: --weapon %d=%s: no mod has that weapon; the "
                     "fighter has the game's\n",
                     side + 1, g_port_weapons.chosen_key[side]);
        } else {
            port_Log("weapons: the fighter in place %d fights with %s when "
                     "his weapon is the %s\n",
                     side + 1, g_port_weapons.chosen[side]->key,
                     port_WeaponIdName(g_port_weapons.chosen[side]->base));
        }
    }
}

s32 port_WeaponsCount(void) { return g_port_weapons.count; }

const PortWeapon *port_WeaponAt(s32 index) {
    return index >= 0 && index < g_port_weapons.count
               ? &g_port_weapons.weapons[index]
               : NULL;
}

/* The mods' gameplay files, a weapon's own model and bank among them
 * (port_weapons.h). */
u64 port_WeaponsModsHash(void) {
    u64 hash = port_ModsGameplayHash();
    s32 i;

    /* a weapon's own model is the picture's, but it is part of the mod
     * both players must have the same of */
    for (i = 0; i < g_port_weapons.count; i++) {
        const PortWeapon *weapon = &g_port_weapons.weapons[i];
        const char *path =
            weapon->model_key[0] != TEXT_END
                ? port_ModFind(PORT_MOD_MODELS, weapon->model_key)
                : NULL;

        if (path != NULL) {
            hash += port_ModFileHash(PORT_MOD_MODELS, weapon->model_key, path);
        }
        /* and its own bank, which is what is heard and also how the
         * game's memory is laid out after it */
        path = weapon->bank_key[0] != TEXT_END
                   ? port_ModFind(PORT_MOD_SOUNDS, weapon->bank_key)
                   : NULL;
        if (path != NULL) {
            hash += port_ModFileHash(PORT_MOD_SOUNDS, weapon->bank_key, path);
        }
    }
    return hash;
}

/* ... and each --weapon that found its weapon, its place and key, summed
 * (port_weapons.h). */
u64 port_WeaponsSessionHash(void) {
    u64 hash = port_WeaponsModsHash();
    s32 side;

    for (side = 0; side < PORT_WEAPON_SIDES; side++) {
        const char *key = g_port_weapons.chosen[side] != NULL
                              ? g_port_weapons.chosen[side]->key
                              : "";
        u64 one = FNV_OFFSET;

        if (*key == TEXT_END) {
            continue;
        }
        one = (one ^ (u64)(side + 1)) * FNV_PRIME;
        for (; *key != TEXT_END; key++) {
            one = (one ^ (u8)*key) * FNV_PRIME;
        }
        hash += one;
    }
    return hash;
}

const char *port_WeaponChosenKey(s32 side) {
    return side >= 0 && side < PORT_WEAPON_SIDES &&
                   g_port_weapons.chosen[side] != NULL
               ? g_port_weapons.chosen[side]->key
               : NULL;
}

/* this run's own --weapons while a replay's are held */
static const PortWeapon *g_port_weapons_own[PORT_WEAPON_SIDES];
static s32 g_port_weapons_held;

/* A replay's playback: the --weapons its run was begun with held in place
 * of this run's own, which are put back after (port_weapons.h). */
s32 port_WeaponsHoldChosen(const char * const *keys) {
    const PortWeapon *found[PORT_WEAPON_SIDES];
    s32 side;
    s32 i;

    for (side = 0; side < PORT_WEAPON_SIDES; side++) {
        found[side] = NULL;
        if (keys[side] == NULL || keys[side][0] == TEXT_END) {
            continue;
        }
        for (i = 0; i < g_port_weapons.count; i++) {
            if (port_TextsEqual(g_port_weapons.weapons[i].key, keys[side])) {
                found[side] = &g_port_weapons.weapons[i];
            }
        }
        if (found[side] == NULL) {
            return FALSE;
        }
    }
    if (!g_port_weapons_held) {
        for (side = 0; side < PORT_WEAPON_SIDES; side++) {
            g_port_weapons_own[side] = g_port_weapons.chosen[side];
        }
        g_port_weapons_held = TRUE;
    }
    for (side = 0; side < PORT_WEAPON_SIDES; side++) {
        g_port_weapons.chosen[side] = found[side];
    }
    return TRUE;
}

void port_WeaponsReleaseChosen(void) {
    s32 side;

    if (!g_port_weapons_held) {
        return;
    }
    for (side = 0; side < PORT_WEAPON_SIDES; side++) {
        g_port_weapons.chosen[side] = g_port_weapons_own[side];
    }
    g_port_weapons_held = FALSE;
}

/* ---- what the game asks ---- */

const PortWeapon *port_WeaponOf(s32 index, s32 weapon_id) {
    const PortWeapon *chosen;
    s32 picked;

    if (g_port_weapons.count == 0 || weapon_id < 0 ||
        weapon_id >= WEAPON_ID_COUNT) {
        return NULL;
    }
    /* the one picked on the weapon select (the game's state), then the
     * run's --weapon, then the one that stands in for the weapon */
    picked = index >= 0 && index < PORT_WEAPON_SIDES
                 ? g_port_weapon_pick.picked[index]
                 : PORT_WEAPON_PICK_NONE;
    if (picked > PORT_WEAPON_PICK_NONE && picked <= g_port_weapons.count &&
        g_port_weapons.weapons[picked - 1].base == weapon_id) {
        return &g_port_weapons.weapons[picked - 1];
    }
    chosen = index >= 0 && index < PORT_WEAPON_SIDES
                 ? g_port_weapons.chosen[index]
                 : NULL;
    if (chosen != NULL && chosen->base == weapon_id) {
        return chosen;
    }
    return g_port_weapons.replacing[weapon_id];
}

SVECTOR *port_WeaponPoints(s32 index, s32 weapon_id, SVECTOR *own) {
    const PortWeapon *weapon = port_WeaponOf(index, weapon_id);

    return weapon != NULL && weapon->point_count != 0
               ? (SVECTOR *)weapon->points
               : own;
}

/* A value of the game's times a factor of PORT_WEAPON_SCALE_ONE. */
static s32 port_WeaponScale(s32 own, s32 factor) {
    return factor == PORT_WEAPON_SCALE_ONE
               ? own
               : (s32)(((s64)own * factor) / PORT_WEAPON_SCALE_ONE);
}

s32 port_WeaponSpeed(s32 index, s32 weapon_id, s32 own) {
    const PortWeapon *weapon = port_WeaponOf(index, weapon_id);

    return weapon != NULL ? port_WeaponScale(own, weapon->speed) : own;
}

s32 port_WeaponPower(s32 index, s32 weapon_id, s32 own) {
    const PortWeapon *weapon = port_WeaponOf(index, weapon_id);

    return weapon != NULL ? port_WeaponScale(own, weapon->power) : own;
}

/* The model of a mod's weapon in place of the one the game chose
 * (port_weapons.h). */
s32 port_WeaponModel(s32 index, s32 weapon_id, s32 own) {
    const PortWeapon *weapon = port_WeaponOf(index, weapon_id);
    s32 clan;

    if (weapon == NULL) {
        return own;
    }
    /* the model the game chose tells which of its own it was: a clan's,
     * team battles' and practice's, or the story's (which stays) */
    for (clan = 0; clan < CLANS; clan++) {
        if (own == g_fighter_clan_weapon_models[weapon_id][clan] &&
            weapon->models[clan] != PORT_WEAPON_UNSET) {
            return weapon->models[clan];
        }
    }
    if (own == g_fighter_practice_weapon_models[weapon_id] &&
        weapon->practice_model != PORT_WEAPON_UNSET) {
        return weapon->practice_model;
    }
    return own;
}

s32 port_WeaponDefaultStance(s32 index, s32 weapon_id, s32 own) {
    const PortWeapon *weapon = port_WeaponOf(index, weapon_id);

    return weapon != NULL && weapon->default_stance != PORT_WEAPON_UNSET
               ? weapon->default_stance
               : own;
}

s32 port_WeaponCpuReach(s32 index, s32 weapon_id, s32 own) {
    const PortWeapon *weapon = port_WeaponOf(index, weapon_id);

    return weapon != NULL && weapon->cpu_reach != PORT_WEAPON_UNSET
               ? weapon->cpu_reach
               : own;
}

s32 port_WeaponCpuRange(s32 index, s32 weapon_id, s32 own) {
    const PortWeapon *weapon = port_WeaponOf(index, weapon_id);

    return weapon != NULL && weapon->cpu_range != PORT_WEAPON_CPU_UNSET
               ? weapon->cpu_range
               : own;
}

s32 port_WeaponSoundKind(
    s32 index, s32 weapon_id, s32 character, s32 alt, s32 own) {
    const PortWeapon *weapon = port_WeaponOf(index, weapon_id);

    if (weapon == NULL || weapon->sounds == PORT_WEAPON_UNSET ||
        character < 0 || character >= CHARACTER_COUNT) {
        return own;
    }
    return alt ? g_resource_weapon_sound_kinds_alt[character][weapon->sounds]
               : g_resource_weapon_sound_kinds[character][weapon->sounds];
}

s32 port_WeaponBank(s32 index, s32 weapon_id) {
    const PortWeapon *weapon = port_WeaponOf(index, weapon_id);

    return weapon != NULL && weapon->bank_key[0] != TEXT_END
               ? (s32)(weapon - g_port_weapons.weapons) + 1
               : 0;
}

/* (port_weapons.h) The bank's file read whole and held to the rules
 * again: it is read into the game's memory, where a file changed since
 * the program started must not land. */
u32 port_WeaponReadBank(s32 bank, void *dest, u32 room) {
    const PortWeapon *weapon = port_WeaponAt(bank - 1);
    const char *path = weapon != NULL && weapon->bank_key[0] != TEXT_END
                           ? port_ModFind(PORT_MOD_SOUNDS, weapon->bank_key)
                           : NULL;
    u32 size = path != NULL ? port_ModFileSize(path) : 0;
    u32 got;

    if (path == NULL || size > room) {
        return 0;
    }
    got = port_ModReadFile(path, dest, size);
    if (got != size || port_WeaponBankProblem((const u8 *)dest, size) != NULL) {
        return 0;
    }
    port_Log("weapons: %s's own bank of sounds, sounds/%s.se: %u bytes\n",
             weapon->key, weapon->bank_key, size);
    return size;
}

s32 port_WeaponDropped(s32 index, s32 weapon_id, s32 clan, s32 own) {
    const PortWeapon *weapon = port_WeaponOf(index, weapon_id);

    if (weapon == NULL || weapon->dropped == PORT_WEAPON_UNSET || clan < 0 ||
        clan >= CLANS) {
        return own;
    }
    return g_object_dropped_weapon_kinds[clan][weapon->dropped];
}

/* ---- a weapon's own files ---- */

/* The mods' weapon whose motion set is `set`, or NULL for one of the
 * disc's. */
static const PortWeapon *port_WeaponOfSet(s32 set) {
    s32 number =
        (s32)((u32)set >> MOTION_SET_CLASS_SHIFT) - PORT_WEAPON_MOTION_CLASS;
    s32 i;

    if (number < 0) {
        return NULL;
    }
    for (i = 0; i < g_port_weapons.count; i++) {
        if (g_port_weapons.weapons[i].motion_number == number) {
            return &g_port_weapons.weapons[i];
        }
    }
    return NULL;
}

/* The set fighter `index` loads (port_weapons.h), said in the log where a
 * mod's weapon is his. */
s32 port_WeaponMotionSet(s32 index, s32 weapon_id, s32 set) {
    const PortWeapon *weapon = port_WeaponOf(index, weapon_id);

    if (weapon == NULL) {
        return set;
    }
    /* which of the disc's files it would have had: where a mod's own
     * motions start from (docs/formats/BBM.md, "File names and motion
     * sets") */
    port_Log(
        "weapons: the fighter in place %d fights with %s, whose base's "
        "motion set is %04x%s%s\n",
        index + 1, weapon->key, (u32)set,
        weapon->motion_number != PORT_WEAPON_UNSET ? "; its own: motions/" : "",
        weapon->motions_key);
    if (weapon->motion_number == PORT_WEAPON_UNSET) {
        return set;
    }
    return ((PORT_WEAPON_MOTION_CLASS + weapon->motion_number)
            << MOTION_SET_CLASS_SHIFT) |
           (set & MOTION_SET_KINDS);
}

s32 port_WeaponMotionClass(s32 set) {
    const PortWeapon *weapon = port_WeaponOfSet(set);

    return weapon != NULL ? weapon->base
                          : (s32)((u32)set >> MOTION_SET_CLASS_SHIFT);
}

/* A mod's weapon's own motion file into the game's room for it
 * (port_weapons.h). */
s32 port_WeaponReadMotions(s32 set, void *dest) {
    const PortWeapon *weapon;
    const char *path;
    u32 room;
    u32 got;

    if ((s32)((u32)set >> MOTION_SET_CLASS_SHIFT) < PORT_WEAPON_MOTION_CLASS) {
        return FALSE;
    }
    weapon = port_WeaponOfSet(set);
    path = weapon != NULL ? port_ModFind(PORT_MOD_MOTIONS, weapon->motions_key)
                          : NULL;
    room = port_WeaponMotionRoom();
    got = path != NULL ? port_ModReadFile(path, dest, room) : 0;
    port_Log("weapons: %s's motions, %s.bbm: %u bytes read into the "
             "fighter's motion file\n",
             weapon != NULL ? weapon->key : "?",
             weapon != NULL ? weapon->motions_key : "?", got);
    return TRUE;
}

/* The model key of the weapon in a slot's hand (port_weapons.h): his
 * own weapon's model alone, not a second weapon's. */
const char *port_WeaponHeldModel(s32 slot, s32 weapon_model) {
    return slot >= 0 && slot < PORT_WEAPON_SIDES
               ? port_WeaponModelOf(slot, &g_fighters[slot], weapon_model)
               : NULL;
}

/* (port_weapons.h) His own weapon's model alone, not a second
 * weapon's: the weapon model must be the one he holds. */
const char *port_WeaponModelOf(
    s32 side, const struct Fighter *fighter, s32 weapon_model) {
    const PortWeapon *weapon;

    if (side < 0 || side >= PORT_WEAPON_SIDES || fighter == NULL ||
        fighter->weapon_model != weapon_model) {
        return NULL;
    }
    weapon = port_WeaponOf(side, fighter->weapon_id);
    return weapon != NULL && weapon->model_key[0] != TEXT_END
               ? weapon->model_key
               : NULL;
}

/* ---- the weapon select's variants ---- */

s32 port_WeaponVariantCount(s32 weapon_id) {
    s32 count = 0;
    s32 i;

    for (i = 0; i < g_port_weapons.count; i++) {
        count += !g_port_weapons.weapons[i].replaces &&
                 g_port_weapons.weapons[i].base == weapon_id;
    }
    return count;
}

const PortWeapon *port_WeaponVariant(s32 weapon_id, s32 place) {
    s32 i;

    for (i = 0; i < g_port_weapons.count && place > 0; i++) {
        if (!g_port_weapons.weapons[i].replaces &&
            g_port_weapons.weapons[i].base == weapon_id && --place == 0) {
            return &g_port_weapons.weapons[i];
        }
    }
    return NULL;
}

s32 port_WeaponPlaceOf(const PortWeapon *weapon) {
    return weapon != NULL ? (s32)(weapon - g_port_weapons.weapons)
                          : PORT_WEAPON_UNSET;
}
