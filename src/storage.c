#include "storage.h"

#include "manager.h"

#include <ctype.h>
#include <errno.h>
#include <string.h>

static void report_message(FILE *report, const char *file, int line,
                           const char *reason)
{
    if (report == NULL) {
        return;
    }
    if (line > 0) {
        (void)fprintf(report, "%s:%d: %s\n", file, line, reason);
    } else {
        (void)fprintf(report, "%s: %s\n", file, reason);
    }
}

static void report_open_error(FILE *report, const char *file)
{
    if (report == NULL) {
        return;
    }
    (void)fprintf(report, "%s: 无法打开文件（%s）\n", file, strerror(errno));
}

static int read_line(FILE *file, char *buffer, int *too_long)
{
    size_t length;
    int ch;

    *too_long = 0;
    if (fgets(buffer, NOGO_LINE_SIZE, file) == NULL) {
        return 0;
    }
    length = strlen(buffer);
    if (length == (size_t)(NOGO_LINE_SIZE - 1) &&
        buffer[length - 1] != '\n' && !feof(file)) {
        ch = fgetc(file);
        if (ch != '\n' && ch != '\r' && ch != EOF) {
            *too_long = 1;
        }
        while (ch != '\n' && ch != EOF) {
            ch = fgetc(file);
        }
    }
    while (length > 0 &&
           (buffer[length - 1] == '\n' || buffer[length - 1] == '\r')) {
        buffer[--length] = '\0';
    }
    return 1;
}

static void strip_utf8_bom(char *buffer, int line_number)
{
    const unsigned char *bytes = (const unsigned char *)buffer;

    if (line_number == 1 && bytes[0] == 0xEF && bytes[1] == 0xBB &&
        bytes[2] == 0xBF) {
        memmove(buffer, buffer + 3, strlen(buffer + 3) + 1);
    }
}

static int split_fields(char *line, char *fields[], int max_fields)
{
    int count = 0;
    char *cursor = line;

    while (*cursor != '\0') {
        while (*cursor != '\0' && isspace((unsigned char)*cursor)) {
            ++cursor;
        }
        if (*cursor == '\0') {
            break;
        }
        if (count < max_fields) {
            fields[count] = cursor;
        }
        ++count;
        while (*cursor != '\0' && !isspace((unsigned char)*cursor)) {
            ++cursor;
        }
        if (*cursor != '\0') {
            *cursor = '\0';
            ++cursor;
        }
    }
    return count;
}

static int copy_field(char *destination, size_t destination_size,
                      const char *source, const char *label,
                      char *reason, size_t reason_size)
{
    if (strlen(source) >= destination_size) {
        if (reason != NULL && reason_size > 0) {
            (void)snprintf(reason, reason_size, "%s字段过长", label);
        }
        return 0;
    }
    memcpy(destination, source, strlen(source) + 1);
    return 1;
}

static int parse_player_fields(char *fields[], Player *player,
                               char *reason, size_t reason_size)
{
    memset(player, 0, sizeof(*player));
    if (!copy_field(player->id, sizeof(player->id), fields[0],
                    "棋手编号", reason, reason_size) ||
        !copy_field(player->name, sizeof(player->name), fields[2],
                    "姓名", reason, reason_size) ||
        !copy_field(player->rank, sizeof(player->rank), fields[3],
                    "段位", reason, reason_size) ||
        !copy_field(player->title, sizeof(player->title), fields[4],
                    "最高头衔", reason, reason_size)) {
        return 0;
    }
    player->role = (PlayerRole)model_role_from_text(fields[1]);
    return 1;
}

static int parse_game_fields(char *fields[], Game *game,
                             char *reason, size_t reason_size)
{
    memset(game, 0, sizeof(*game));
    if (!copy_field(game->id, sizeof(game->id), fields[0],
                    "棋局编号", reason, reason_size) ||
        !copy_field(game->player_a, sizeof(game->player_a), fields[1],
                    "棋手A编号", reason, reason_size) ||
        !copy_field(game->player_b, sizeof(game->player_b), fields[2],
                    "棋手B编号", reason, reason_size)) {
        return 0;
    }
    (void)model_parse_datetime(fields[3], &game->start);
    game->result = (GameResult)model_result_from_text(fields[5]);
    if (strcmp(fields[4], "#") == 0) {
        game->has_end = 0;
    } else {
        game->has_end = 1;
        (void)model_parse_datetime(fields[4], &game->end);
    }
    return 1;
}

static void report_manager_failure(FILE *report, const char *file,
                                   int line, ManagerStatus status,
                                   const char *reason)
{
    if (status == MANAGER_OK) {
        return;
    }
    if (reason != NULL && reason[0] != '\0') {
        report_message(report, file, line, reason);
    } else {
        (void)status;
        report_message(report, file, line, "记录非法");
    }
}

static StorageStatus load_players(Database *db, const char *path,
                                  FILE *report, LoadSummary *summary)
{
    FILE *file;
    char line[NOGO_LINE_SIZE];
    char reason[NOGO_REASON_SIZE];
    char *fields[NOGO_GAME_FIELDS + 1];
    int line_number = 0;
    int too_long;

    file = fopen(path, "rb");
    if (file == NULL) {
        report_open_error(report, path);
        return STORAGE_ERR_OPEN_PLAYERS;
    }
    while (read_line(file, line, &too_long)) {
        Player player;
        ManagerStatus status;
        int field_count;

        ++line_number;
        if (too_long) {
            report_message(report, path, line_number,
                           "行过长，无法解析，已跳过");
            summary->player_skipped += 1;
            continue;
        }
        strip_utf8_bom(line, line_number);
        field_count = split_fields(line, fields, NOGO_GAME_FIELDS);
        if (field_count == 0) {
            continue;
        }
        if (field_count != NOGO_PLAYER_FIELDS) {
            (void)snprintf(reason, sizeof(reason),
                           "字段数量错误（应为 %d 个，实际 %d 个）",
                           NOGO_PLAYER_FIELDS, field_count);
            report_message(report, path, line_number, reason);
            summary->player_skipped += 1;
            continue;
        }
        if (!parse_player_fields(fields, &player, reason, sizeof(reason))) {
            report_message(report, path, line_number, reason);
            summary->player_skipped += 1;
            continue;
        }
        status = manager_add_player(db, &player, reason, sizeof(reason));
        if (status != MANAGER_OK) {
            report_manager_failure(report, path, line_number, status, reason);
            summary->player_skipped += 1;
            continue;
        }
        summary->player_loaded += 1;
    }
    if (ferror(file)) {
        if (report != NULL) {
            report_message(report, path, line_number + 1,
                           "读取文件时发生错误");
        }
        (void)fclose(file);
        return STORAGE_ERR_READ_PLAYERS;
    }
    (void)fclose(file);
    return STORAGE_OK;
}

static StorageStatus load_games(Database *db, const char *path,
                                FILE *report, LoadSummary *summary)
{
    FILE *file;
    char line[NOGO_LINE_SIZE];
    char reason[NOGO_REASON_SIZE];
    char *fields[NOGO_GAME_FIELDS + 1];
    int line_number = 0;
    int too_long;

    file = fopen(path, "rb");
    if (file == NULL) {
        report_open_error(report, path);
        return STORAGE_ERR_OPEN_GAMES;
    }
    while (read_line(file, line, &too_long)) {
        Game game;
        ManagerStatus status;
        int field_count;

        ++line_number;
        if (too_long) {
            report_message(report, path, line_number,
                           "行过长，无法解析，已跳过");
            summary->game_skipped += 1;
            continue;
        }
        strip_utf8_bom(line, line_number);
        field_count = split_fields(line, fields, NOGO_GAME_FIELDS);
        if (field_count == 0) {
            continue;
        }
        if (field_count != NOGO_GAME_FIELDS) {
            (void)snprintf(reason, sizeof(reason),
                           "字段数量错误（应为 %d 个，实际 %d 个）",
                           NOGO_GAME_FIELDS, field_count);
            report_message(report, path, line_number, reason);
            summary->game_skipped += 1;
            continue;
        }
        if (!parse_game_fields(fields, &game, reason, sizeof(reason))) {
            report_message(report, path, line_number, reason);
            summary->game_skipped += 1;
            continue;
        }
        status = manager_add_game(db, &game, reason, sizeof(reason));
        if (status != MANAGER_OK) {
            report_manager_failure(report, path, line_number, status, reason);
            summary->game_skipped += 1;
            continue;
        }
        summary->game_loaded += 1;
    }
    if (ferror(file)) {
        if (report != NULL) {
            report_message(report, path, line_number + 1,
                           "读取文件时发生错误");
        }
        (void)fclose(file);
        return STORAGE_ERR_READ_GAMES;
    }
    (void)fclose(file);
    return STORAGE_OK;
}

StorageStatus storage_load(Database *db, const char *players_path,
                           const char *games_path, FILE *report,
                           LoadSummary *summary)
{
    LoadSummary local_summary = {0, 0, 0, 0};
    StorageStatus player_status;
    StorageStatus game_status;
    StorageStatus result = STORAGE_OK;

    if (db == NULL || players_path == NULL || games_path == NULL) {
        return STORAGE_ERR_NULL;
    }
    if (summary == NULL) {
        summary = &local_summary;
    } else {
        memset(summary, 0, sizeof(*summary));
    }
    manager_init(db);
    player_status = load_players(db, players_path, report, summary);
    game_status = load_games(db, games_path, report, summary);
    if (player_status != STORAGE_OK) {
        result = player_status;
    } else if (game_status != STORAGE_OK) {
        result = game_status;
    }
    return result;
}

static StorageStatus save_players(const Database *db, const char *path)
{
    FILE *file;
    int i;
    int failed = 0;

    file = fopen(path, "wb");
    if (file == NULL) {
        return STORAGE_ERR_WRITE_PLAYERS;
    }
    for (i = 0; i < db->player_count; ++i) {
        const Player *player = &db->players[i];

        if (fprintf(file, "%s %s %s %s %s\n", player->id,
                    model_role_text(player->role), player->name,
                    player->rank, player->title) < 0) {
            failed = 1;
            break;
        }
    }
    if (fclose(file) != 0) {
        failed = 1;
    }
    return failed ? STORAGE_ERR_WRITE_PLAYERS : STORAGE_OK;
}

static StorageStatus save_games(const Database *db, const char *path)
{
    FILE *file;
    int i;
    int failed = 0;

    file = fopen(path, "wb");
    if (file == NULL) {
        return STORAGE_ERR_WRITE_GAMES;
    }
    for (i = 0; i < db->game_count; ++i) {
        const Game *game = &db->games[i];
        char end_text[NOGO_TIME_SIZE];

        if (game->has_end) {
            model_format_datetime(&game->end, end_text, sizeof(end_text));
        } else {
            (void)snprintf(end_text, sizeof(end_text), "#");
        }
        if (fprintf(file, "%s %s %s ", game->id, game->player_a,
                    game->player_b) < 0 ||
            fprintf(file, "%04d/%02d/%02d/%02d ", game->start.year,
                    game->start.month, game->start.day, game->start.hour) < 0 ||
            fprintf(file, "%s %d\n", end_text, (int)game->result) < 0) {
            failed = 1;
            break;
        }
    }
    if (fclose(file) != 0) {
        failed = 1;
    }
    return failed ? STORAGE_ERR_WRITE_GAMES : STORAGE_OK;
}

StorageStatus storage_save(const Database *db, const char *players_path,
                           const char *games_path)
{
    StorageStatus status;

    if (db == NULL || players_path == NULL || games_path == NULL) {
        return STORAGE_ERR_NULL;
    }
    status = save_players(db, players_path);
    if (status != STORAGE_OK) {
        return status;
    }
    return save_games(db, games_path);
}

const char *storage_status_text(StorageStatus status)
{
    switch (status) {
    case STORAGE_OK:
        return "成功";
    case STORAGE_ERR_NULL:
        return "参数为空";
    case STORAGE_ERR_OPEN_PLAYERS:
        return "无法打开 players.txt";
    case STORAGE_ERR_OPEN_GAMES:
        return "无法打开 games.txt";
    case STORAGE_ERR_READ_PLAYERS:
        return "读取 players.txt 时发生错误";
    case STORAGE_ERR_READ_GAMES:
        return "读取 games.txt 时发生错误";
    case STORAGE_ERR_WRITE_PLAYERS:
        return "写入 players.txt 失败";
    case STORAGE_ERR_WRITE_GAMES:
        return "写入 games.txt 失败";
    default:
        return "未知错误";
    }
}
