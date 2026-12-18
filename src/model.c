#include "model.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define NOGO_ID_LENGTH (NOGO_ID_SIZE - 1)

static void set_reason(char *reason, size_t reason_size, const char *message)
{
    if (reason != NULL && reason_size > 0) {
        (void)snprintf(reason, reason_size, "%s", message);
    }
}

static void set_text_reason(char *reason, size_t reason_size,
                            const char *label, const char *suffix)
{
    if (reason != NULL && reason_size > 0) {
        (void)snprintf(reason, reason_size, "%s%s", label, suffix);
    }
}

static int fixed_id_valid(const char *id, char prefix)
{
    int value = 0;
    int i;

    if (id == NULL || strlen(id) != (size_t)NOGO_ID_LENGTH) {
        return 0;
    }
    if (id[0] != prefix) {
        return 0;
    }
    for (i = 1; i < NOGO_ID_SIZE - 1; ++i) {
        if (!isdigit((unsigned char)id[i])) {
            return 0;
        }
        value = value * 10 + (id[i] - '0');
    }
    return value >= 1 && value <= NOGO_ID_MAX_NUMBER;
}

int model_player_id_valid(const char *id)
{
    return fixed_id_valid(id, 'P');
}

int model_game_id_valid(const char *id)
{
    return fixed_id_valid(id, 'G');
}

int model_role_from_text(const char *text)
{
    if (text == NULL) {
        return PLAYER_ROLE_INVALID;
    }
    if (strcmp(text, "职业") == 0) {
        return PLAYER_ROLE_PRO;
    }
    if (strcmp(text, "业余") == 0) {
        return PLAYER_ROLE_AMATEUR;
    }
    return PLAYER_ROLE_INVALID;
}

const char *model_role_text(PlayerRole role)
{
    if (role == PLAYER_ROLE_PRO) {
        return "职业";
    }
    if (role == PLAYER_ROLE_AMATEUR) {
        return "业余";
    }
    return "未知";
}

int model_result_from_text(const char *text)
{
    if (text == NULL || strlen(text) != 1) {
        return GAME_RESULT_INVALID;
    }
    if (text[0] == '0') {
        return GAME_RESULT_ONGOING;
    }
    if (text[0] == '1') {
        return GAME_RESULT_A_WIN;
    }
    if (text[0] == '2') {
        return GAME_RESULT_B_WIN;
    }
    return GAME_RESULT_INVALID;
}

const char *model_result_text(GameResult result)
{
    if (result == GAME_RESULT_ONGOING) {
        return "进行中";
    }
    if (result == GAME_RESULT_A_WIN) {
        return "棋手A胜";
    }
    if (result == GAME_RESULT_B_WIN) {
        return "棋手B胜";
    }
    return "未知";
}

static int digits_valid(const char *text)
{
    return isdigit((unsigned char)text[0]) && isdigit((unsigned char)text[1]) &&
           isdigit((unsigned char)text[2]) && isdigit((unsigned char)text[3]);
}

static int parse_digits(const char *text, int offset, int length, int *value)
{
    int result = 0;
    int i;

    for (i = 0; i < length; ++i) {
        unsigned char ch = (unsigned char)text[offset + i];
        if (!isdigit(ch)) {
            return 0;
        }
        result = result * 10 + (ch - '0');
    }
    *value = result;
    return 1;
}

static int leap_year(int year)
{
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

static int days_in_month(int year, int month)
{
    static const int days[12] = {
        31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
    };

    if (month == 2 && leap_year(year)) {
        return 29;
    }
    return days[month - 1];
}

int model_validate_datetime(const DateTime *dt)
{
    if (dt == NULL) {
        return 0;
    }
    if (dt->year < 1 || dt->year > 9999 ||
        dt->month < 1 || dt->month > 12 ||
        dt->hour < 0 || dt->hour > 23) {
        return 0;
    }
    return dt->day >= 1 && dt->day <= days_in_month(dt->year, dt->month);
}

int model_parse_datetime(const char *text, DateTime *out)
{
    DateTime tmp = {0, 0, 0, 0};

    if (out == NULL) {
        return 0;
    }
    *out = tmp;
    if (text == NULL || strlen(text) != (size_t)(NOGO_TIME_SIZE - 1) ||
        !digits_valid(text) || text[4] != '/' || text[7] != '/' ||
        text[10] != '/') {
        return 0;
    }
    if (!parse_digits(text, 0, 4, &tmp.year) ||
        !parse_digits(text, 5, 2, &tmp.month) ||
        !parse_digits(text, 8, 2, &tmp.day) ||
        !parse_digits(text, 11, 2, &tmp.hour) ||
        !model_validate_datetime(&tmp)) {
        return 0;
    }
    *out = tmp;
    return 1;
}

int model_compare_datetime(const DateTime *a, const DateTime *b)
{
    if (a->year != b->year) {
        return a->year < b->year ? -1 : 1;
    }
    if (a->month != b->month) {
        return a->month < b->month ? -1 : 1;
    }
    if (a->day != b->day) {
        return a->day < b->day ? -1 : 1;
    }
    if (a->hour != b->hour) {
        return a->hour < b->hour ? -1 : 1;
    }
    return 0;
}

void model_format_datetime(const DateTime *dt, char *buffer, size_t buffer_size)
{
    if (buffer == NULL || buffer_size == 0 || dt == NULL) {
        return;
    }
    (void)snprintf(buffer, buffer_size, "%04d/%02d/%02d/%02d",
                   dt->year, dt->month, dt->day, dt->hour);
}

static int text_field_valid(const char *text, const char *label,
                            size_t max_size, char *reason, size_t reason_size)
{
    const char *p;

    if (text == NULL || text[0] == '\0') {
        set_text_reason(reason, reason_size, label, "不能为空");
        return 0;
    }
    if (strlen(text) >= max_size) {
        set_text_reason(reason, reason_size, label, "过长");
        return 0;
    }
    for (p = text; *p != '\0'; ++p) {
        if (isspace((unsigned char)*p)) {
            set_text_reason(reason, reason_size, label, "不能包含空白字符");
            return 0;
        }
    }
    return 1;
}

int model_validate_player(const Player *player, char *reason, size_t reason_size)
{
    if (player == NULL) {
        set_reason(reason, reason_size, "棋手记录为空");
        return 0;
    }
    if (!model_player_id_valid(player->id)) {
        set_reason(reason, reason_size,
                   "棋手编号格式非法（应为 P001-P999）");
        return 0;
    }
    if (player->role != PLAYER_ROLE_PRO && player->role != PLAYER_ROLE_AMATEUR) {
        set_reason(reason, reason_size, "身份必须为“职业”或“业余”");
        return 0;
    }
    if (!text_field_valid(player->name, "姓名", NOGO_NAME_SIZE,
                          reason, reason_size)) {
        return 0;
    }
    if (!text_field_valid(player->rank, "段位", NOGO_RANK_SIZE,
                          reason, reason_size)) {
        return 0;
    }
    if (!text_field_valid(player->title, "最高头衔", NOGO_TITLE_SIZE,
                          reason, reason_size)) {
        return 0;
    }
    return 1;
}

int model_validate_game_record(const Game *game, char *reason, size_t reason_size)
{
    if (game == NULL) {
        set_reason(reason, reason_size, "棋局记录为空");
        return 0;
    }
    if (!model_game_id_valid(game->id)) {
        set_reason(reason, reason_size,
                   "棋局编号格式非法（应为 G001-G999）");
        return 0;
    }
    if (!model_player_id_valid(game->player_a)) {
        set_reason(reason, reason_size,
                   "棋手A编号格式非法（应为 P001-P999）");
        return 0;
    }
    if (!model_player_id_valid(game->player_b)) {
        set_reason(reason, reason_size,
                   "棋手B编号格式非法（应为 P001-P999）");
        return 0;
    }
    if (strcmp(game->player_a, game->player_b) == 0) {
        set_reason(reason, reason_size, "棋手A与棋手B不能相同");
        return 0;
    }
    if (!model_validate_datetime(&game->start)) {
        set_reason(reason, reason_size,
                   "开始时间非法（应为 YYYY/MM/DD/HH，且日期、小时合法）");
        return 0;
    }
    if (game->result != GAME_RESULT_ONGOING &&
        game->result != GAME_RESULT_A_WIN &&
        game->result != GAME_RESULT_B_WIN) {
        set_reason(reason, reason_size, "战况只能为 0、1 或 2");
        return 0;
    }
    if (game->result == GAME_RESULT_ONGOING) {
        if (game->has_end != 0) {
            set_reason(reason, reason_size,
                       "战况为 0 时，结束时间必须为 #");
            return 0;
        }
        return 1;
    }
    if (game->has_end != 1) {
        set_reason(reason, reason_size,
                   "战况为 1 或 2 时，结束时间必须为合法时间");
        return 0;
    }
    if (!model_validate_datetime(&game->end)) {
        set_reason(reason, reason_size,
                   "结束时间非法（应为 YYYY/MM/DD/HH，且日期、小时合法）");
        return 0;
    }
    if (model_compare_datetime(&game->end, &game->start) < 0) {
        set_reason(reason, reason_size, "结束时间不能早于开始时间");
        return 0;
    }
    return 1;
}
