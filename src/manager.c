#include "manager.h"

#include "index.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static void set_reason(char *reason, size_t reason_size, const char *message)
{
    if (reason != NULL && reason_size > 0) {
        (void)snprintf(reason, reason_size, "%s", message);
    }
}

static void set_reason_format(char *reason, size_t reason_size,
                              const char *format, ...)
{
    va_list args;

    if (reason == NULL || reason_size == 0) {
        return;
    }
    va_start(args, format);
    (void)vsnprintf(reason, reason_size, format, args);
    va_end(args);
}

void manager_init(Database *db)
{
    if (db == NULL) {
        return;
    }
    memset(db, 0, sizeof(*db));
    game_index_init(&db->index);
}

static int player_lower_bound(const Database *db, const char *player_id)
{
    int low = 0;
    int high = db->player_count;

    while (low < high) {
        int mid = low + (high - low) / 2;

        if (strcmp(db->players[mid].id, player_id) < 0) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return low;
}

static int game_lower_bound(const Database *db, const char *game_id)
{
    int low = 0;
    int high = db->game_count;

    while (low < high) {
        int mid = low + (high - low) / 2;

        if (strcmp(db->games[mid].id, game_id) < 0) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return low;
}

int manager_find_player_index(const Database *db, const char *player_id)
{
    int position;

    if (db == NULL || player_id == NULL) {
        return -1;
    }
    position = player_lower_bound(db, player_id);
    if (position < db->player_count &&
        strcmp(db->players[position].id, player_id) == 0) {
        return position;
    }
    return -1;
}

int manager_find_game_index(const Database *db, const char *game_id)
{
    int position;

    if (db == NULL || game_id == NULL) {
        return -1;
    }
    position = game_lower_bound(db, game_id);
    if (position < db->game_count &&
        strcmp(db->games[position].id, game_id) == 0) {
        return position;
    }
    return -1;
}

ManagerStatus manager_add_player(Database *db, const Player *player,
                                 char *reason, size_t reason_size)
{
    int position;

    if (db == NULL || player == NULL) {
        set_reason(reason, reason_size, "数据库或棋手记录为空");
        return MANAGER_ERR_NULL;
    }
    if (db->player_count >= NOGO_PLAYER_MAX) {
        set_reason(reason, reason_size,
                   "棋手表已满（最多 999 名棋手），无法新增");
        return MANAGER_ERR_FULL;
    }
    if (!model_validate_player(player, reason, reason_size)) {
        return MANAGER_ERR_INVALID_FIELD;
    }
    position = player_lower_bound(db, player->id);
    if (position < db->player_count &&
        strcmp(db->players[position].id, player->id) == 0) {
        set_reason_format(reason, reason_size,
                          "棋手编号重复：%s", player->id);
        return MANAGER_ERR_DUPLICATE_ID;
    }
    if (position < db->player_count) {
        memmove(&db->players[position + 1], &db->players[position],
                (size_t)(db->player_count - position) * sizeof(Player));
    }
    db->players[position] = *player;
    db->player_count += 1;
    return MANAGER_OK;
}

ManagerStatus manager_update_player(Database *db, const char *player_id,
                                    const Player *updated,
                                    char *reason, size_t reason_size)
{
    int index;

    if (db == NULL || player_id == NULL || updated == NULL) {
        set_reason(reason, reason_size, "数据库、棋手编号或修改内容为空");
        return MANAGER_ERR_NULL;
    }
    index = manager_find_player_index(db, player_id);
    if (index < 0) {
        set_reason_format(reason, reason_size,
                          "未找到棋手：%s", player_id);
        return MANAGER_ERR_NOT_FOUND;
    }
    if (strcmp(updated->id, player_id) != 0) {
        set_reason(reason, reason_size,
                   "棋手编号禁止修改，编号必须与修改前一致");
        return MANAGER_ERR_ID_IMMUTABLE;
    }
    if (!model_validate_player(updated, reason, reason_size)) {
        return MANAGER_ERR_INVALID_FIELD;
    }
    db->players[index] = *updated;
    return MANAGER_OK;
}

ManagerStatus manager_add_game(Database *db, const Game *game,
                               char *reason, size_t reason_size)
{
    int position;

    if (db == NULL || game == NULL) {
        set_reason(reason, reason_size, "数据库或棋局记录为空");
        return MANAGER_ERR_NULL;
    }
    if (db->game_count >= NOGO_GAME_MAX) {
        set_reason(reason, reason_size,
                   "棋局表已满（最多 999 局），无法新增");
        return MANAGER_ERR_FULL;
    }
    if (!model_validate_game_record(game, reason, reason_size)) {
        return MANAGER_ERR_INVALID_FIELD;
    }
    position = game_lower_bound(db, game->id);
    if (position < db->game_count &&
        strcmp(db->games[position].id, game->id) == 0) {
        set_reason_format(reason, reason_size,
                          "棋局编号重复：%s", game->id);
        return MANAGER_ERR_DUPLICATE_ID;
    }
    if (manager_find_player_index(db, game->player_a) < 0) {
        set_reason_format(reason, reason_size,
                          "棋局引用的棋手A不存在：%s", game->player_a);
        return MANAGER_ERR_INVALID_REFERENCE;
    }
    if (manager_find_player_index(db, game->player_b) < 0) {
        set_reason_format(reason, reason_size,
                          "棋局引用的棋手B不存在：%s", game->player_b);
        return MANAGER_ERR_INVALID_REFERENCE;
    }
    if (position < db->game_count) {
        memmove(&db->games[position + 1], &db->games[position],
                (size_t)(db->game_count - position) * sizeof(Game));
    }
    db->games[position] = *game;
    db->game_count += 1;
    game_index_mark_dirty(&db->index);
    return MANAGER_OK;
}

ManagerStatus manager_update_game(Database *db, const char *game_id,
                                  const Game *updated,
                                  char *reason, size_t reason_size)
{
    int index;

    if (db == NULL || game_id == NULL || updated == NULL) {
        set_reason(reason, reason_size, "数据库、棋局编号或修改内容为空");
        return MANAGER_ERR_NULL;
    }
    index = manager_find_game_index(db, game_id);
    if (index < 0) {
        set_reason_format(reason, reason_size,
                          "未找到棋局：%s", game_id);
        return MANAGER_ERR_NOT_FOUND;
    }
    if (strcmp(updated->id, game_id) != 0) {
        set_reason(reason, reason_size,
                   "棋局编号禁止修改，编号必须与修改前一致");
        return MANAGER_ERR_ID_IMMUTABLE;
    }
    if (!model_validate_game_record(updated, reason, reason_size)) {
        return MANAGER_ERR_INVALID_FIELD;
    }
    if (manager_find_player_index(db, updated->player_a) < 0) {
        set_reason_format(reason, reason_size,
                          "棋局引用的棋手A不存在：%s", updated->player_a);
        return MANAGER_ERR_INVALID_REFERENCE;
    }
    if (manager_find_player_index(db, updated->player_b) < 0) {
        set_reason_format(reason, reason_size,
                          "棋局引用的棋手B不存在：%s", updated->player_b);
        return MANAGER_ERR_INVALID_REFERENCE;
    }
    db->games[index] = *updated;
    game_index_mark_dirty(&db->index);
    return MANAGER_OK;
}

ManagerStatus manager_delete_game(Database *db, const char *game_id,
                                  char *reason, size_t reason_size)
{
    int index;

    if (db == NULL || game_id == NULL) {
        set_reason(reason, reason_size, "数据库或棋局编号为空");
        return MANAGER_ERR_NULL;
    }
    index = manager_find_game_index(db, game_id);
    if (index < 0) {
        set_reason_format(reason, reason_size,
                          "未找到棋局：%s", game_id);
        return MANAGER_ERR_NOT_FOUND;
    }
    if (index < db->game_count - 1) {
        memmove(&db->games[index], &db->games[index + 1],
                (size_t)(db->game_count - index - 1) * sizeof(Game));
    }
    db->game_count -= 1;
    game_index_mark_dirty(&db->index);
    return MANAGER_OK;
}

ManagerStatus manager_delete_player(Database *db, const char *player_id,
                                    GameRefList *refs,
                                    char *reason, size_t reason_size)
{
    int index;
    int i;

    if (refs != NULL) {
        refs->count = 0;
    }
    if (db == NULL || player_id == NULL) {
        set_reason(reason, reason_size, "数据库或棋手编号为空");
        return MANAGER_ERR_NULL;
    }
    index = manager_find_player_index(db, player_id);
    if (index < 0) {
        set_reason_format(reason, reason_size,
                          "未找到棋手：%s", player_id);
        return MANAGER_ERR_NOT_FOUND;
    }
    for (i = 0; i < db->game_count; ++i) {
        const Game *game = &db->games[i];
        if (strcmp(game->player_a, player_id) == 0 ||
            strcmp(game->player_b, player_id) == 0) {
            if (refs != NULL) {
                (void)snprintf(refs->ids[refs->count], NOGO_ID_SIZE,
                               "%s", game->id);
                refs->count += 1;
            }
            if (refs == NULL) {
                /* 仍需拒绝删除，只是不向调用方返回编号列表。 */
                i = db->game_count;
            }
        }
    }
    if (refs != NULL && refs->count > 0) {
        set_reason_format(reason, reason_size,
                          "该棋手仍被 %d 局棋引用，拒绝删除", refs->count);
        return MANAGER_ERR_REFERENCED;
    }
    if (refs == NULL) {
        for (i = 0; i < db->game_count; ++i) {
            const Game *game = &db->games[i];
            if (strcmp(game->player_a, player_id) == 0 ||
                strcmp(game->player_b, player_id) == 0) {
                set_reason(reason, reason_size,
                           "该棋手仍被棋局引用，拒绝删除");
                return MANAGER_ERR_REFERENCED;
            }
        }
    }
    if (index < db->player_count - 1) {
        memmove(&db->players[index], &db->players[index + 1],
                (size_t)(db->player_count - index - 1) * sizeof(Player));
    }
    db->player_count -= 1;
    return MANAGER_OK;
}

int manager_find_players_by_role(const Database *db, PlayerRole role,
                                 int *indices, int capacity)
{
    int i;
    int count = 0;

    if (db == NULL || indices == NULL || capacity < 0 ||
        (role != PLAYER_ROLE_PRO && role != PLAYER_ROLE_AMATEUR)) {
        return -1;
    }
    for (i = 0; i < db->player_count; ++i) {
        if (db->players[i].role == role) {
            if (count < capacity) {
                indices[count] = i;
            }
            count += 1;
        }
    }
    return count <= capacity ? count : -1;
}

int manager_find_players_by_name(const Database *db, const char *name,
                                 int *indices, int capacity)
{
    int i;
    int count = 0;

    if (db == NULL || name == NULL || name[0] == '\0' || indices == NULL ||
        capacity < 0) {
        return -1;
    }
    for (i = 0; i < db->player_count; ++i) {
        if (strcmp(db->players[i].name, name) == 0) {
            if (count < capacity) {
                indices[count] = i;
            }
            count += 1;
        }
    }
    return count <= capacity ? count : -1;
}

int manager_list_games_by_start(Database *db, int *indices, int capacity)
{
    if (db == NULL) {
        return -1;
    }
    return game_index_list_by_start(&db->index, db->games, db->game_count,
                                    indices, capacity);
}

static void sort_indices_ascending(int *indices, int count)
{
    int i;

    for (i = 1; i < count; ++i) {
        int value = indices[i];
        int j = i;

        while (j > 0 && indices[j - 1] > value) {
            indices[j] = indices[j - 1];
            --j;
        }
        indices[j] = value;
    }
}

ManagerStatus manager_report_player_games(Database *db, const char *player_id,
                                          PlayerGameReport *report)
{
    int from_a[NOGO_GAME_MAX];
    int from_b[NOGO_GAME_MAX];
    int count_a;
    int count_b;
    int i;

    if (db == NULL || player_id == NULL || report == NULL) {
        return MANAGER_ERR_NULL;
    }
    memset(report, 0, sizeof(*report));
    if (manager_find_player_index(db, player_id) < 0) {
        return MANAGER_ERR_NOT_FOUND;
    }
    count_a = game_index_find_by_a(&db->index, db->games, db->game_count,
                                   player_id, from_a, NOGO_GAME_MAX);
    count_b = game_index_find_by_b(&db->index, db->games, db->game_count,
                                   player_id, from_b, NOGO_GAME_MAX);
    if (count_a < 0 || count_b < 0 ||
        count_a + count_b > NOGO_GAME_MAX) {
        return MANAGER_ERR_INTERNAL;
    }
    for (i = 0; i < count_a; ++i) {
        report->indices[report->total] = from_a[i];
        report->total += 1;
    }
    for (i = 0; i < count_b; ++i) {
        report->indices[report->total] = from_b[i];
        report->total += 1;
    }
    sort_indices_ascending(report->indices, report->total);
    for (i = 0; i < report->total; ++i) {
        const Game *game = &db->games[report->indices[i]];
        int is_a = strcmp(game->player_a, player_id) == 0;
        int is_b = strcmp(game->player_b, player_id) == 0;

        if (game->result == GAME_RESULT_ONGOING) {
            report->ongoing += 1;
        } else if ((is_a && game->result == GAME_RESULT_A_WIN) ||
                   (is_b && game->result == GAME_RESULT_B_WIN)) {
            report->wins += 1;
        }
    }
    return MANAGER_OK;
}

ManagerStatus manager_check_consistency(const Database *db,
                                        char *detail, size_t detail_size)
{
    char reason[NOGO_REASON_SIZE];
    int i;

    if (db == NULL) {
        set_reason(detail, detail_size, "数据库为空");
        return MANAGER_ERR_NULL;
    }
    if (db->player_count < 0 || db->player_count > NOGO_PLAYER_MAX ||
        db->game_count < 0 || db->game_count > NOGO_GAME_MAX) {
        set_reason(detail, detail_size, "记录数量越界");
        return MANAGER_ERR_INCONSISTENT;
    }
    for (i = 0; i < db->player_count; ++i) {
        if (!model_validate_player(&db->players[i], reason, sizeof(reason))) {
            set_reason_format(detail, detail_size,
                              "棋手表第 %d 条记录非法：%s", i + 1, reason);
            return MANAGER_ERR_INCONSISTENT;
        }
        if (i > 0 &&
            strcmp(db->players[i - 1].id, db->players[i].id) >= 0) {
            set_reason_format(detail, detail_size,
                              "棋手表编号未严格升序或有重复：%s",
                              db->players[i].id);
            return MANAGER_ERR_INCONSISTENT;
        }
    }
    for (i = 0; i < db->game_count; ++i) {
        const Game *game = &db->games[i];

        if (!model_validate_game_record(game, reason, sizeof(reason))) {
            set_reason_format(detail, detail_size,
                              "棋局表第 %d 条记录非法：%s", i + 1, reason);
            return MANAGER_ERR_INCONSISTENT;
        }
        if (i > 0 && strcmp(db->games[i - 1].id, game->id) >= 0) {
            set_reason_format(detail, detail_size,
                              "棋局表编号未严格升序或有重复：%s", game->id);
            return MANAGER_ERR_INCONSISTENT;
        }
        if (manager_find_player_index(db, game->player_a) < 0) {
            set_reason_format(detail, detail_size,
                              "棋局 %s 引用了不存在的棋手A：%s",
                              game->id, game->player_a);
            return MANAGER_ERR_INCONSISTENT;
        }
        if (manager_find_player_index(db, game->player_b) < 0) {
            set_reason_format(detail, detail_size,
                              "棋局 %s 引用了不存在的棋手B：%s",
                              game->id, game->player_b);
            return MANAGER_ERR_INCONSISTENT;
        }
    }
    return MANAGER_OK;
}
