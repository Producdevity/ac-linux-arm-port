#ifndef PC_TOWN_MAP_H
#define PC_TOWN_MAP_H

#ifdef __cplusplus
extern "C" {
#endif

#define PC_TOWN_MAP_ACRES_X 5
#define PC_TOWN_MAP_ACRES_Z 6
#define PC_TOWN_MAP_LABELS 4

/* How the map menu colours an acre's label line. */
enum { PC_TOWN_MAP_RESIDENT = 1, PC_TOWN_MAP_FREE_HOUSE, PC_TOWN_MAP_BUILDING };

/* What the second screen's town map shows, read on the game thread. Texture pointers point at
   the game's own loaded art (GX tiled layouts, as the map menu loads them). */
typedef struct pc_town_map_state {
    int valid; /* in the player's town, outside the title demo */
    const unsigned char* acre_tex[PC_TOWN_MAP_ACRES_Z][PC_TOWN_MAP_ACRES_X]; /* CI4 32x32 */
    const unsigned short* acre_pal[PC_TOWN_MAP_ACRES_Z][PC_TOWN_MAP_ACRES_X]; /* 16 RGB5A3 */
    int player_acre_x, player_acre_z; /* 0-based, -1 when unknown */
    /* The map menu's label for each acre: residents' names or a building's name, padded with
       spaces to 8 characters. */
    unsigned char label[PC_TOWN_MAP_ACRES_Z][PC_TOWN_MAP_ACRES_X][PC_TOWN_MAP_LABELS][8];
    unsigned char label_kind[PC_TOWN_MAP_ACRES_Z][PC_TOWN_MAP_ACRES_X][PC_TOWN_MAP_LABELS];
    unsigned char town[8];
    unsigned char player[8];
    int year, month, day, weekday, hour, minute;
    unsigned int bells;
} pc_town_map_state;

typedef struct pc_town_map_art {
    const unsigned char* font;       /* I4 192x256, 16x16 glyphs of 12x16 */
    const unsigned char* frame;      /* IA4 32x32, the map window's wood */
    const unsigned char* cursor;     /* I4 16x16, mirrored to 32x32 */
    const unsigned char* numbers[5]; /* IA4 16x16 acre column labels 1-5 */
    const unsigned char* letters[6]; /* IA4 16x16 acre row labels A-F */
} pc_town_map_art;

/* Game thread. dump_title_demo also reads the title demo's town (development captures only). */
void pc_town_map_read(pc_town_map_state* out, int dump_title_demo);
void pc_town_map_get_art(pc_town_map_art* out);
/* Any thread: the game's glyph advance for a character code. */
int pc_town_map_char_width(unsigned char c);

#ifdef __cplusplus
}
#endif

#endif
