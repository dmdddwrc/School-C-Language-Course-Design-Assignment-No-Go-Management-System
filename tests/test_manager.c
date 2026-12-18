#include "test_suites.h"

#include "index.h"
#include "manager.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Database *new_db(void)
{
    Database *db = (Database *)malloc(sizeof(*db));

    if (db != NULL) {
        manager_init(db);
    }
    return db;
}

static Player make_player(const char *id, PlayerRole role, const char *name)
{
    Player player;

    memset(&player, 0, sizeof(player));
    (void)snprintf(player.id, sizeof(player.id), "%s", id);
    player.role = role;
    (void)snprintf(player.name, sizeof(player.name), "%s", name);
    (void)snprintf(player.rank, sizeof(player.rank), "%s", "未定段");
    (void)snprintf(player.title, sizeof(player.title), "%s", "无");
    return player;
}

static Game make_game(const char *id, const char *player_a,
                      const char *player_b, const char *start,
                      const char *end, GameResult result)
{
    Game game;

    memset(&game, 0, sizeof(game));
    (void)snprintf(game.id, sizeof(game.id), "%s", id);
    (void)snprintf(game.player_a, sizeof(game.player_a), "%s", player_a);
    (void)snprintf(game.player_b, sizeof(game.player_b), "%s", player_b);
    (void)model_parse_datetime(start, &game.start);
    if (strcmp(end, "#") == 0) {
        game.has_end = 0;
    } else {
        game.has_end = 1;
        (void)model_parse_datetime(end, &game.end);
    }
    game.result = result;
    return game;
}

static ManagerStatus add_player(Database *db, const char *id, PlayerRole role,
                                const char *name)
{
    Player player = make_player(id, role, name);
    return manager_add_player(db, &player, NULL, 0);
}

static ManagerStatus add_game(Database *db, const char *id, const char *player_a,
                              const char *player_b, const char *start,
                              const char *end, GameResult result)
{
    Game game = make_game(id, player_a, player_b, start, end, result);
    return manager_add_game(db, &game, NULL, 0);
}

static void test_player_insert_lookup_duplicate(TestContext *ctx)
{
    Database *db = new_db();
    ManagerStatus status;

    TEST_CHECK(ctx, db != NULL);
    if (db == NULL) {
        return;
    }
    TEST_CHECK_INT(ctx, add_player(db, "P003", PLAYER_ROLE_PRO, "战鹰"),
                   MANAGER_OK);
    TEST_CHECK_INT(ctx, add_player(db, "P001", PLAYER_ROLE_PRO, "柯洁"),
                   MANAGER_OK);
    TEST_CHECK_INT(ctx, add_player(db, "P002", PLAYER_ROLE_AMATEUR, "小陈"),
                   MANAGER_OK);
    TEST_CHECK_INT(ctx, db->player_count, 3);
    TEST_CHECK_STRING(ctx, db->players[0].id, "P001");
    TEST_CHECK_STRING(ctx, db->players[1].id, "P002");
    TEST_CHECK_STRING(ctx, db->players[2].id, "P003");
    TEST_CHECK_INT(ctx, manager_find_player_index(db, "P001"), 0);
    TEST_CHECK_INT(ctx, manager_find_player_index(db, "P002"), 1);
    TEST_CHECK_INT(ctx, manager_find_player_index(db, "P003"), 2);
    TEST_CHECK_INT(ctx, manager_find_player_index(db, "P999"), -1);
    status = add_player(db, "P002", PLAYER_ROLE_PRO, "重复记录");
    TEST_CHECK_INT(ctx, status, MANAGER_ERR_DUPLICATE_ID);
    TEST_CHECK_INT(ctx, db->player_count, 3);
    TEST_CHECK_STRING(ctx, db->players[1].name, "小陈");
    TEST_CHECK_INT(ctx, add_player(db, "P000", PLAYER_ROLE_PRO, "非法编号"),
                   MANAGER_ERR_INVALID_FIELD);
    TEST_CHECK_INT(ctx, add_player(db, "P004", PLAYER_ROLE_INVALID, "非法身份"),
                   MANAGER_ERR_INVALID_FIELD);
    free(db);
}

static void test_player_update_immutable_and_delete(TestContext *ctx)
{
    Database *db = new_db();
    Player updated;
    char reason[NOGO_REASON_SIZE];
    ManagerStatus status;

    TEST_CHECK(ctx, db != NULL);
    if (db == NULL) {
        return;
    }
    (void)add_player(db, "P001", PLAYER_ROLE_PRO, "柯洁");
    (void)add_player(db, "P002", PLAYER_ROLE_AMATEUR, "小陈");
    updated = db->players[1];
    (void)snprintf(updated.name, sizeof(updated.name), "%s", "连笑");
    status = manager_update_player(db, "P002", &updated, reason, sizeof(reason));
    TEST_CHECK_INT(ctx, status, MANAGER_OK);
    TEST_CHECK_STRING(ctx, db->players[1].name, "连笑");
    updated.id[0] = 'P';
    updated.id[3] = '9';
    status = manager_update_player(db, "P002", &updated, reason, sizeof(reason));
    TEST_CHECK_INT(ctx, status, MANAGER_ERR_ID_IMMUTABLE);
    TEST_CHECK(ctx, strstr(reason, "禁止修改") != NULL);
    (void)snprintf(updated.id, sizeof(updated.id), "%s", "P002");
    (void)snprintf(updated.name, sizeof(updated.name), "%s", "有 空格");
    status = manager_update_player(db, "P002", &updated, reason, sizeof(reason));
    TEST_CHECK_INT(ctx, status, MANAGER_ERR_INVALID_FIELD);
    TEST_CHECK_STRING(ctx, db->players[1].name, "连笑");
    status = manager_delete_player(db, "P002", NULL, reason, sizeof(reason));
    TEST_CHECK_INT(ctx, status, MANAGER_OK);
    TEST_CHECK_INT(ctx, db->player_count, 1);
    TEST_CHECK_STRING(ctx, db->players[0].id, "P001");
    TEST_CHECK_INT(ctx, manager_find_player_index(db, "P002"), -1);
    status = manager_delete_player(db, "P999", NULL, reason, sizeof(reason));
    TEST_CHECK_INT(ctx, status, MANAGER_ERR_NOT_FOUND);
    TEST_CHECK_INT(ctx, manager_check_consistency(db, reason, sizeof(reason)),
                   MANAGER_OK);
    free(db);
}

static void test_game_insert_lookup_duplicate(TestContext *ctx)
{
    Database *db = new_db();
    char reason[NOGO_REASON_SIZE];
    ManagerStatus status;

    TEST_CHECK(ctx, db != NULL);
    if (db == NULL) {
        return;
    }
    (void)add_player(db, "P001", PLAYER_ROLE_PRO, "柯洁");
    (void)add_player(db, "P002", PLAYER_ROLE_PRO, "连笑");
    (void)add_player(db, "P003", PLAYER_ROLE_AMATEUR, "小陈");
    (void)add_player(db, "P004", PLAYER_ROLE_AMATEUR, "小张");
    TEST_CHECK_INT(ctx, add_game(db, "G003", "P001", "P002",
                                 "2026/11/29/15", "#", GAME_RESULT_ONGOING),
                   MANAGER_OK);
    TEST_CHECK_INT(ctx, add_game(db, "G001", "P003", "P004",
                                 "2026/11/28/09", "#", GAME_RESULT_ONGOING),
                   MANAGER_OK);
    TEST_CHECK_INT(ctx, add_game(db, "G002", "P001", "P004",
                                 "2026/11/29/15", "2026/11/29/16",
                                 GAME_RESULT_A_WIN), MANAGER_OK);
    TEST_CHECK_INT(ctx, db->game_count, 3);
    TEST_CHECK_STRING(ctx, db->games[0].id, "G001");
    TEST_CHECK_STRING(ctx, db->games[1].id, "G002");
    TEST_CHECK_STRING(ctx, db->games[2].id, "G003");
    TEST_CHECK_INT(ctx, manager_find_game_index(db, "G001"), 0);
    TEST_CHECK_INT(ctx, manager_find_game_index(db, "G002"), 1);
    TEST_CHECK_INT(ctx, manager_find_game_index(db, "G003"), 2);
    TEST_CHECK_INT(ctx, manager_find_game_index(db, "G999"), -1);
    status = add_game(db, "G002", "P002", "P003", "2026/11/30/10",
                      "#", GAME_RESULT_ONGOING);
    TEST_CHECK_INT(ctx, status, MANAGER_ERR_DUPLICATE_ID);
    {
        Game bad = make_game("G004", "P001", "P001", "2026/11/29/15",
                             "#", GAME_RESULT_ONGOING);

        status = manager_add_game(db, &bad, reason, sizeof(reason));
        TEST_CHECK_INT(ctx, status, MANAGER_ERR_INVALID_FIELD);
        TEST_CHECK(ctx, strstr(reason, "不能相同") != NULL);
    }
    status = add_game(db, "G005", "P001", "P999", "2026/11/29/15",
                      "#", GAME_RESULT_ONGOING);
    TEST_CHECK_INT(ctx, status, MANAGER_ERR_INVALID_REFERENCE);
    TEST_CHECK_INT(ctx, db->game_count, 3);
    free(db);
}

static void test_game_update_and_delete(TestContext *ctx)
{
    Database *db = new_db();
    Game updated;
    char reason[NOGO_REASON_SIZE];
    ManagerStatus status;

    TEST_CHECK(ctx, db != NULL);
    if (db == NULL) {
        return;
    }
    (void)add_player(db, "P001", PLAYER_ROLE_PRO, "柯洁");
    (void)add_player(db, "P002", PLAYER_ROLE_AMATEUR, "小陈");
    (void)add_player(db, "P003", PLAYER_ROLE_PRO, "战鹰");
    (void)add_game(db, "G001", "P001", "P002", "2026/11/29/15",
                   "2026/11/29/16", GAME_RESULT_A_WIN);
    (void)add_game(db, "G002", "P003", "P002", "2026/11/29/17",
                   "#", GAME_RESULT_ONGOING);
    TEST_CHECK(ctx, game_index_is_dirty(&db->index));
    updated = db->games[0];
    (void)snprintf(updated.id, sizeof(updated.id), "%s", "G009");
    status = manager_update_game(db, "G001", &updated, reason, sizeof(reason));
    TEST_CHECK_INT(ctx, status, MANAGER_ERR_ID_IMMUTABLE);
    TEST_CHECK_STRING(ctx, db->games[0].id, "G001");
    updated = db->games[0];
    updated.has_end = 0;
    status = manager_update_game(db, "G001", &updated, reason, sizeof(reason));
    TEST_CHECK_INT(ctx, status, MANAGER_ERR_INVALID_FIELD);
    TEST_CHECK(ctx, strstr(reason, "结束时间必须为合法时间") != NULL);
    TEST_CHECK_INT(ctx, db->games[0].has_end, 1);
    updated = db->games[0];
    updated.result = GAME_RESULT_B_WIN;
    updated.end = updated.start;
    status = manager_update_game(db, "G001", &updated, reason, sizeof(reason));
    TEST_CHECK_INT(ctx, status, MANAGER_OK);
    TEST_CHECK_INT(ctx, manager_find_game_index(db, "G001"), 0);
    TEST_CHECK(ctx, game_index_is_dirty(&db->index));
    updated = db->games[0];
    (void)snprintf(updated.player_b, sizeof(updated.player_b), "%s", "P999");
    status = manager_update_game(db, "G001", &updated, reason, sizeof(reason));
    TEST_CHECK_INT(ctx, status, MANAGER_ERR_INVALID_REFERENCE);
    TEST_CHECK_STRING(ctx, db->games[0].player_b, "P002");
    status = manager_delete_game(db, "G001", reason, sizeof(reason));
    TEST_CHECK_INT(ctx, status, MANAGER_OK);
    TEST_CHECK_INT(ctx, db->game_count, 1);
    TEST_CHECK_STRING(ctx, db->games[0].id, "G002");
    TEST_CHECK_INT(ctx, manager_find_game_index(db, "G001"), -1);
    TEST_CHECK(ctx, game_index_is_dirty(&db->index));
    TEST_CHECK_INT(ctx, manager_delete_game(db, "G999", reason, sizeof(reason)),
                   MANAGER_ERR_NOT_FOUND);
    free(db);
}

static void test_queries_and_reports(TestContext *ctx)
{
    Database *db = new_db();
    PlayerGameReport report;
    int indices[NOGO_GAME_MAX];
    int count;

    TEST_CHECK(ctx, db != NULL);
    if (db == NULL) {
        return;
    }
    (void)add_player(db, "P001", PLAYER_ROLE_PRO, "柯洁");
    (void)add_player(db, "P002", PLAYER_ROLE_AMATEUR, "小陈");
    (void)add_player(db, "P003", PLAYER_ROLE_PRO, "战鹰");
    (void)add_player(db, "P004", PLAYER_ROLE_AMATEUR, "小陈");
    (void)add_game(db, "G001", "P001", "P002", "2026/11/28/15",
                   "#", GAME_RESULT_ONGOING);
    (void)add_game(db, "G002", "P002", "P003", "2026/11/29/10",
                   "2026/11/29/12", GAME_RESULT_A_WIN);
    (void)add_game(db, "G003", "P001", "P004", "2026/11/29/15",
                   "2026/11/29/17", GAME_RESULT_B_WIN);
    (void)add_game(db, "G004", "P001", "P003", "2026/11/30/09",
                   "2026/11/30/11", GAME_RESULT_A_WIN);
    count = manager_find_players_by_role(db, PLAYER_ROLE_PRO, indices,
                                         NOGO_PLAYER_MAX);
    TEST_CHECK_INT(ctx, count, 2);
    TEST_CHECK_INT(ctx, indices[0], 0);
    TEST_CHECK_INT(ctx, indices[1], 2);
    count = manager_find_players_by_role(db, PLAYER_ROLE_AMATEUR, indices,
                                         NOGO_PLAYER_MAX);
    TEST_CHECK_INT(ctx, count, 2);
    TEST_CHECK_INT(ctx, indices[0], 1);
    TEST_CHECK_INT(ctx, indices[1], 3);
    count = manager_find_players_by_name(db, "小陈", indices,
                                         NOGO_PLAYER_MAX);
    TEST_CHECK_INT(ctx, count, 2);
    TEST_CHECK_INT(ctx, indices[0], 1);
    TEST_CHECK_INT(ctx, indices[1], 3);
    TEST_CHECK_INT(ctx, manager_find_players_by_name(db, "小", indices,
                                                     NOGO_PLAYER_MAX),
                   0);
    TEST_CHECK_INT(ctx, manager_report_player_games(db, "P001", &report),
                   MANAGER_OK);
    TEST_CHECK_INT(ctx, report.total, 3);
    TEST_CHECK_INT(ctx, report.wins, 1);
    TEST_CHECK_INT(ctx, report.ongoing, 1);
    TEST_CHECK_INT(ctx, report.indices[0], 0);
    TEST_CHECK_INT(ctx, report.indices[1], 2);
    TEST_CHECK_INT(ctx, report.indices[2], 3);
    TEST_CHECK_INT(ctx, manager_report_player_games(db, "P002", &report),
                   MANAGER_OK);
    TEST_CHECK_INT(ctx, report.total, 2);
    TEST_CHECK_INT(ctx, report.wins, 1);
    TEST_CHECK_INT(ctx, report.ongoing, 1);
    TEST_CHECK_INT(ctx, manager_report_player_games(db, "P004", &report),
                   MANAGER_OK);
    TEST_CHECK_INT(ctx, report.total, 1);
    TEST_CHECK_INT(ctx, report.wins, 1);
    TEST_CHECK_INT(ctx, manager_report_player_games(db, "P999", &report),
                   MANAGER_ERR_NOT_FOUND);
    count = manager_list_games_by_start(db, indices, NOGO_GAME_MAX);
    TEST_CHECK_INT(ctx, count, 4);
    TEST_CHECK_INT(ctx, indices[0], 0);
    TEST_CHECK_INT(ctx, indices[1], 1);
    TEST_CHECK_INT(ctx, indices[2], 2);
    TEST_CHECK_INT(ctx, indices[3], 3);
    TEST_CHECK(ctx, !game_index_is_dirty(&db->index));
    free(db);
}

static void test_delete_referenced_player(TestContext *ctx)
{
    Database *db = new_db();
    GameRefList refs;
    char reason[NOGO_REASON_SIZE];
    ManagerStatus status;

    TEST_CHECK(ctx, db != NULL);
    if (db == NULL) {
        return;
    }
    (void)add_player(db, "P001", PLAYER_ROLE_PRO, "柯洁");
    (void)add_player(db, "P002", PLAYER_ROLE_PRO, "连笑");
    (void)add_player(db, "P003", PLAYER_ROLE_PRO, "战鹰");
    (void)add_player(db, "P004", PLAYER_ROLE_AMATEUR, "小陈");
    (void)add_player(db, "P005", PLAYER_ROLE_AMATEUR, "小张");
    (void)add_game(db, "G001", "P001", "P002", "2026/11/29/15",
                   "#", GAME_RESULT_ONGOING);
    (void)add_game(db, "G002", "P003", "P001", "2026/11/29/16",
                   "#", GAME_RESULT_ONGOING);
    (void)add_game(db, "G003", "P002", "P004", "2026/11/29/17",
                   "#", GAME_RESULT_ONGOING);
    status = manager_delete_player(db, "P001", &refs, reason, sizeof(reason));
    TEST_CHECK_INT(ctx, status, MANAGER_ERR_REFERENCED);
    TEST_CHECK_INT(ctx, refs.count, 2);
    TEST_CHECK_STRING(ctx, refs.ids[0], "G001");
    TEST_CHECK_STRING(ctx, refs.ids[1], "G002");
    TEST_CHECK_INT(ctx, db->player_count, 5);
    TEST_CHECK_INT(ctx, db->game_count, 3);
    TEST_CHECK(ctx, manager_check_consistency(db, reason, sizeof(reason)) ==
                       MANAGER_OK);
    status = manager_delete_player(db, "P001", NULL, reason, sizeof(reason));
    TEST_CHECK_INT(ctx, status, MANAGER_ERR_REFERENCED);
    TEST_CHECK_INT(ctx, db->player_count, 5);
    status = manager_delete_player(db, "P005", &refs, reason, sizeof(reason));
    TEST_CHECK_INT(ctx, status, MANAGER_OK);
    TEST_CHECK_INT(ctx, db->player_count, 4);
    TEST_CHECK_INT(ctx, manager_find_player_index(db, "P005"), -1);
    TEST_CHECK(ctx, manager_check_consistency(db, reason, sizeof(reason)) ==
                       MANAGER_OK);
    (void)manager_delete_game(db, "G001", reason, sizeof(reason));
    (void)manager_delete_game(db, "G002", reason, sizeof(reason));
    status = manager_delete_player(db, "P001", &refs, reason, sizeof(reason));
    TEST_CHECK_INT(ctx, status, MANAGER_OK);
    TEST_CHECK_INT(ctx, manager_find_player_index(db, "P001"), -1);
    TEST_CHECK_INT(ctx, db->game_count, 1);
    free(db);
}

static void test_consistency_detects_bad_reference(TestContext *ctx)
{
    Database *db = new_db();
    char reason[NOGO_REASON_SIZE];
    ManagerStatus status;

    TEST_CHECK(ctx, db != NULL);
    if (db == NULL) {
        return;
    }
    (void)add_player(db, "P001", PLAYER_ROLE_PRO, "柯洁");
    (void)add_player(db, "P002", PLAYER_ROLE_PRO, "连笑");
    (void)add_game(db, "G001", "P001", "P002", "2026/11/29/15",
                   "#", GAME_RESULT_ONGOING);
    TEST_CHECK_INT(ctx, manager_check_consistency(db, reason, sizeof(reason)),
                   MANAGER_OK);
    (void)snprintf(db->games[0].player_b, sizeof(db->games[0].player_b),
                   "%s", "P999");
    status = manager_check_consistency(db, reason, sizeof(reason));
    TEST_CHECK_INT(ctx, status, MANAGER_ERR_INCONSISTENT);
    TEST_CHECK(ctx, strstr(reason, "不存在的棋手B") != NULL);
    (void)snprintf(db->games[0].player_b, sizeof(db->games[0].player_b),
                   "%s", "P002");
    TEST_CHECK_INT(ctx, manager_check_consistency(db, reason, sizeof(reason)),
                   MANAGER_OK);
    free(db);
}

static void test_player_capacity(TestContext *ctx)
{
    Database *db = new_db();
    ManagerStatus status = MANAGER_OK;
    int i;

    TEST_CHECK(ctx, db != NULL);
    if (db == NULL) {
        return;
    }
    for (i = 1; i <= NOGO_PLAYER_MAX; ++i) {
        char id[NOGO_ID_SIZE];

        (void)snprintf(id, sizeof(id), "P%03d", i);
        status = add_player(db, id, PLAYER_ROLE_PRO, "批量棋手");
        if (status != MANAGER_OK) {
            break;
        }
    }
    TEST_CHECK_INT(ctx, status, MANAGER_OK);
    TEST_CHECK_INT(ctx, db->player_count, NOGO_PLAYER_MAX);
    TEST_CHECK_STRING(ctx, db->players[NOGO_PLAYER_MAX - 1].id, "P999");
    TEST_CHECK_INT(ctx, add_player(db, "P001", PLAYER_ROLE_PRO, "超限"),
                   MANAGER_ERR_FULL);
    TEST_CHECK_INT(ctx, db->player_count, NOGO_PLAYER_MAX);
    TEST_CHECK_INT(ctx, manager_find_player_index(db, "P001"), 0);
    TEST_CHECK_INT(ctx, manager_find_player_index(db, "P500"), 499);
    TEST_CHECK_INT(ctx, manager_find_player_index(db, "P999"), 998);
    TEST_CHECK_INT(ctx, manager_find_player_index(db, "P000"), -1);
    free(db);
}

static void test_game_capacity(TestContext *ctx)
{
    Database *db = new_db();
    ManagerStatus status = MANAGER_OK;
    int i;

    TEST_CHECK(ctx, db != NULL);
    if (db == NULL) {
        return;
    }
    (void)add_player(db, "P001", PLAYER_ROLE_PRO, "柯洁");
    (void)add_player(db, "P002", PLAYER_ROLE_PRO, "连笑");
    for (i = 1; i <= NOGO_GAME_MAX; ++i) {
        char id[NOGO_ID_SIZE];

        (void)snprintf(id, sizeof(id), "G%03d", i);
        status = add_game(db, id, "P001", "P002", "2026/11/29/15",
                          "#", GAME_RESULT_ONGOING);
        if (status != MANAGER_OK) {
            break;
        }
    }
    TEST_CHECK_INT(ctx, status, MANAGER_OK);
    TEST_CHECK_INT(ctx, db->game_count, NOGO_GAME_MAX);
    TEST_CHECK_STRING(ctx, db->games[NOGO_GAME_MAX - 1].id, "G999");
    status = add_game(db, "G001", "P002", "P001", "2026/11/29/16",
                      "#", GAME_RESULT_ONGOING);
    TEST_CHECK_INT(ctx, status, MANAGER_ERR_FULL);
    TEST_CHECK_INT(ctx, db->game_count, NOGO_GAME_MAX);
    TEST_CHECK_INT(ctx, manager_find_game_index(db, "G001"), 0);
    TEST_CHECK_INT(ctx, manager_find_game_index(db, "G500"), 499);
    TEST_CHECK_INT(ctx, manager_find_game_index(db, "G999"), 998);
    TEST_CHECK_INT(ctx, manager_find_game_index(db, "G000"), -1);
    free(db);
}

void test_manager_suite(TestContext *ctx)
{
    test_player_insert_lookup_duplicate(ctx);
    test_player_update_immutable_and_delete(ctx);
    test_game_insert_lookup_duplicate(ctx);
    test_game_update_and_delete(ctx);
    test_queries_and_reports(ctx);
    test_delete_referenced_player(ctx);
    test_consistency_detects_bad_reference(ctx);
    test_player_capacity(ctx);
    test_game_capacity(ctx);
}
