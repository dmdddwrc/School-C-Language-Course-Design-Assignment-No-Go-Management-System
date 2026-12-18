#include "ui.h"

#include <string.h>

#ifdef _WIN32
#include <windows.h>

/* 只有真正的控制台句柄才需要设置代码页。重定向的管道不读取代码页，
 * 而修改共享控制台的输入代码页会影响后续进程（尤其是测试中的管道输入）。 */
static int ui_handle_is_console(DWORD std_handle)
{
    HANDLE handle = GetStdHandle(std_handle);
    DWORD mode = 0;

    return handle != NULL && handle != INVALID_HANDLE_VALUE &&
           GetConsoleMode(handle, &mode) != 0;
}
#endif

#define UI_PLAYER_COLUMNS NOGO_PLAYER_FIELDS
#define UI_GAME_COLUMNS NOGO_GAME_FIELDS

void ui_enable_utf8_console(void)
{
#ifdef _WIN32
    if (ui_handle_is_console(STD_OUTPUT_HANDLE)) {
        (void)SetConsoleOutputCP(CP_UTF8);
    }
    if (ui_handle_is_console(STD_INPUT_HANDLE)) {
        (void)SetConsoleCP(CP_UTF8);
    }
#endif
}

static int utf8_next(const unsigned char *text, unsigned int *codepoint)
{
    unsigned int first = text[0];

    if (first < 0x80U) {
        *codepoint = first;
        return 1;
    }
    if ((first & 0xE0U) == 0xC0U && (text[1] & 0xC0U) == 0x80U) {
        *codepoint = ((first & 0x1FU) << 6) | (text[1] & 0x3FU);
        return 2;
    }
    if ((first & 0xF0U) == 0xE0U && (text[1] & 0xC0U) == 0x80U &&
        (text[2] & 0xC0U) == 0x80U) {
        *codepoint = ((first & 0x0FU) << 12) |
                     ((text[1] & 0x3FU) << 6) | (text[2] & 0x3FU);
        return 3;
    }
    if ((first & 0xF8U) == 0xF0U && (text[1] & 0xC0U) == 0x80U &&
        (text[2] & 0xC0U) == 0x80U && (text[3] & 0xC0U) == 0x80U) {
        *codepoint = ((first & 0x07U) << 18) |
                     ((text[1] & 0x3FU) << 12) |
                     ((text[2] & 0x3FU) << 6) | (text[3] & 0x3FU);
        return 4;
    }
    *codepoint = 0xFFFDU;
    return 1;
}

static int codepoint_width(unsigned int codepoint)
{
    if (codepoint == 0U || codepoint < 0x20U || codepoint == 0x7FU) {
        return 0;
    }
    if ((codepoint >= 0x0300U && codepoint <= 0x036FU) ||
        (codepoint >= 0x1AB0U && codepoint <= 0x1AFFU) ||
        (codepoint >= 0x1DC0U && codepoint <= 0x1DFFU) ||
        (codepoint >= 0x20D0U && codepoint <= 0x20FFU) ||
        (codepoint >= 0xFE20U && codepoint <= 0xFE2FU)) {
        return 0;
    }
    if ((codepoint >= 0x1100U && codepoint <= 0x115FU) ||
        (codepoint >= 0x2E80U && codepoint <= 0xA4CFU) ||
        (codepoint >= 0xAC00U && codepoint <= 0xD7A3U) ||
        (codepoint >= 0xF900U && codepoint <= 0xFAFFU) ||
        (codepoint >= 0xFE30U && codepoint <= 0xFE4FU) ||
        (codepoint >= 0xFF00U && codepoint <= 0xFF60U) ||
        (codepoint >= 0xFFE0U && codepoint <= 0xFFE6U) ||
        (codepoint >= 0x1F300U && codepoint <= 0x1FAFFU) ||
        (codepoint >= 0x20000U && codepoint <= 0x3FFFD)) {
        return 2;
    }
    return 1;
}

int ui_display_width(const char *text)
{
    const unsigned char *cursor;
    int width = 0;

    if (text == NULL) {
        return 0;
    }
    cursor = (const unsigned char *)text;
    while (*cursor != '\0') {
        unsigned int codepoint;

        cursor += utf8_next(cursor, &codepoint);
        width += codepoint_width(codepoint);
    }
    return width;
}

void ui_print_padded(FILE *out, const char *text, int width)
{
    int used;
    int padding;
    int i;

    if (out == NULL || text == NULL) {
        return;
    }
    (void)fputs(text, out);
    used = ui_display_width(text);
    padding = width - used;
    for (i = 0; i < padding; ++i) {
        (void)fputc(' ', out);
    }
}

static void player_cells(const Player *player,
                         const char *cells[UI_PLAYER_COLUMNS])
{
    cells[0] = player->id;
    cells[1] = model_role_text(player->role);
    cells[2] = player->name;
    cells[3] = player->rank;
    cells[4] = player->title;
}

static void game_cells(const Game *game, char start[NOGO_TIME_SIZE],
                       char end[NOGO_TIME_SIZE],
                       const char *cells[UI_GAME_COLUMNS])
{
    model_format_datetime(&game->start, start, NOGO_TIME_SIZE);
    if (game->has_end) {
        model_format_datetime(&game->end, end, NOGO_TIME_SIZE);
    } else {
        (void)snprintf(end, NOGO_TIME_SIZE, "%s", "#");
    }
    cells[0] = game->id;
    cells[1] = game->player_a;
    cells[2] = game->player_b;
    cells[3] = start;
    cells[4] = end;
    cells[5] = model_result_text(game->result);
}

static void print_header(FILE *out, const char *headers[], int widths[],
                         int columns)
{
    int column;

    for (column = 0; column < columns; ++column) {
        ui_print_padded(out, headers[column], widths[column]);
        (void)fputs(column + 1 == columns ? "\n" : "  ", out);
    }
}

static void print_rule(FILE *out, const int widths[], int columns)
{
    int column;
    int i;

    for (column = 0; column < columns; ++column) {
        for (i = 0; i < widths[column]; ++i) {
            (void)fputc('-', out);
        }
        (void)fputs(column + 1 == columns ? "\n" : "  ", out);
    }
}

static void print_cells(FILE *out, const char *cells[], const int widths[],
                        int columns)
{
    int column;

    for (column = 0; column < columns; ++column) {
        ui_print_padded(out, cells[column], widths[column]);
        (void)fputs(column + 1 == columns ? "\n" : "  ", out);
    }
}

static void measure_cells(const char *cells[], int widths[], int columns)
{
    int column;
    int width;

    for (column = 0; column < columns; ++column) {
        width = ui_display_width(cells[column]);
        if (width > widths[column]) {
            widths[column] = width;
        }
    }
}

void ui_print_players_order(FILE *out, const Database *db,
                            const int *indices, int count)
{
    static const char *headers[UI_PLAYER_COLUMNS] = {
        "编号", "身份", "姓名", "段位", "最高头衔"
    };
    int widths[UI_PLAYER_COLUMNS];
    int row;
    int column;

    if (out == NULL || db == NULL || indices == NULL || count <= 0) {
        if (out != NULL) {
            (void)fputs("没有符合条件的棋手记录。\n", out);
        }
        return;
    }
    for (column = 0; column < UI_PLAYER_COLUMNS; ++column) {
        widths[column] = ui_display_width(headers[column]);
    }
    for (row = 0; row < count; ++row) {
        const char *cells[UI_PLAYER_COLUMNS];

        player_cells(&db->players[indices[row]], cells);
        measure_cells(cells, widths, UI_PLAYER_COLUMNS);
    }
    print_header(out, headers, widths, UI_PLAYER_COLUMNS);
    print_rule(out, widths, UI_PLAYER_COLUMNS);
    for (row = 0; row < count; ++row) {
        const char *cells[UI_PLAYER_COLUMNS];

        player_cells(&db->players[indices[row]], cells);
        print_cells(out, cells, widths, UI_PLAYER_COLUMNS);
    }
}

void ui_print_players(FILE *out, const Database *db)
{
    int indices[NOGO_PLAYER_MAX];
    int i;

    if (out == NULL || db == NULL) {
        return;
    }
    if (db->player_count == 0) {
        (void)fputs("棋手表为空。\n", out);
        return;
    }
    for (i = 0; i < db->player_count; ++i) {
        indices[i] = i;
    }
    ui_print_players_order(out, db, indices, db->player_count);
}

void ui_print_player(FILE *out, const Player *player)
{
    if (out == NULL || player == NULL) {
        return;
    }
    (void)fprintf(out, "棋手编号: %s\n", player->id);
    (void)fprintf(out, "身份: %s\n", model_role_text(player->role));
    (void)fprintf(out, "姓名: %s\n", player->name);
    (void)fprintf(out, "段位: %s\n", player->rank);
    (void)fprintf(out, "最高头衔: %s\n", player->title);
}

void ui_print_games_order(FILE *out, const Database *db,
                          const int *indices, int count)
{
    static const char *headers[UI_GAME_COLUMNS] = {
        "编号", "棋手A", "棋手B", "开始时间", "结束时间", "战况"
    };
    int widths[UI_GAME_COLUMNS];
    int row;
    int column;

    if (out == NULL || db == NULL || indices == NULL || count <= 0) {
        if (out != NULL) {
            (void)fputs("没有符合条件的棋局记录。\n", out);
        }
        return;
    }
    for (column = 0; column < UI_GAME_COLUMNS; ++column) {
        widths[column] = ui_display_width(headers[column]);
    }
    for (row = 0; row < count; ++row) {
        const char *cells[UI_GAME_COLUMNS];
        char start[NOGO_TIME_SIZE];
        char end[NOGO_TIME_SIZE];

        game_cells(&db->games[indices[row]], start, end, cells);
        measure_cells(cells, widths, UI_GAME_COLUMNS);
    }
    print_header(out, headers, widths, UI_GAME_COLUMNS);
    print_rule(out, widths, UI_GAME_COLUMNS);
    for (row = 0; row < count; ++row) {
        const char *cells[UI_GAME_COLUMNS];
        char start[NOGO_TIME_SIZE];
        char end[NOGO_TIME_SIZE];

        game_cells(&db->games[indices[row]], start, end, cells);
        print_cells(out, cells, widths, UI_GAME_COLUMNS);
    }
}

void ui_print_games(FILE *out, const Database *db)
{
    int indices[NOGO_GAME_MAX];
    int i;

    if (out == NULL || db == NULL) {
        return;
    }
    if (db->game_count == 0) {
        (void)fputs("棋局表为空。\n", out);
        return;
    }
    for (i = 0; i < db->game_count; ++i) {
        indices[i] = i;
    }
    ui_print_games_order(out, db, indices, db->game_count);
}

void ui_print_game(FILE *out, const Game *game)
{
    char start[NOGO_TIME_SIZE];
    char end[NOGO_TIME_SIZE];

    if (out == NULL || game == NULL) {
        return;
    }
    model_format_datetime(&game->start, start, sizeof(start));
    if (game->has_end) {
        model_format_datetime(&game->end, end, sizeof(end));
    } else {
        (void)snprintf(end, sizeof(end), "%s", "#");
    }
    (void)fprintf(out, "棋局编号: %s\n", game->id);
    (void)fprintf(out, "棋手A（黑方先手）: %s\n", game->player_a);
    (void)fprintf(out, "棋手B（白方后手）: %s\n", game->player_b);
    (void)fprintf(out, "开始时间: %s\n", start);
    (void)fprintf(out, "结束时间: %s\n", end);
    (void)fprintf(out, "战况: %s\n", model_result_text(game->result));
}

void ui_print_game_refs(FILE *out, const GameRefList *refs)
{
    int i;

    if (out == NULL || refs == NULL) {
        return;
    }
    (void)fprintf(out, "该棋手仍被以下 %d 局棋引用：", refs->count);
    for (i = 0; i < refs->count; ++i) {
        (void)fprintf(out, "%s%s", i == 0 ? "" : "、", refs->ids[i]);
    }
    (void)fputs("\n", out);
}

void ui_print_player_stats(FILE *out, const char *player_id,
                           const PlayerGameReport *report)
{
    if (out == NULL || player_id == NULL || report == NULL) {
        return;
    }
    (void)fprintf(out, "棋手 %s 参赛统计：总场次 %d，胜场 %d，进行中 %d\n",
                  player_id, report->total, report->wins, report->ongoing);
}
