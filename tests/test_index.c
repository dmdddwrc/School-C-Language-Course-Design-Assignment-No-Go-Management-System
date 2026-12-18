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

static int start_before(const Database *db, int left, int right)
{
    int order = model_compare_datetime(&db->games[left].start,
                                       &db->games[right].start);

    if (order != 0) {
        return order < 0;
    }
    return strcmp(db->games[left].id, db->games[right].id) < 0;
}

static int linear_by_start(const Database *db, int *out)
{
    int i;

    for (i = 0; i < db->game_count; ++i) {
        out[i] = i;
    }
    for (i = 1; i < db->game_count; ++i) {
        int value = out[i];
        int j = i;

        while (j > 0 && start_before(db, value, out[j - 1])) {
            out[j] = out[j - 1];
            --j;
        }
        out[j] = value;
    }
    return db->game_count;
}

static int linear_by_a(const Database *db, const char *player_id, int *out)
{
    int i;
    int count = 0;

    for (i = 0; i < db->game_count; ++i) {
        if (strcmp(db->games[i].player_a, player_id) == 0) {
            out[count++] = i;
        }
    }
    return count;
}

static int linear_by_b(const Database *db, const char *player_id, int *out)
{
    int i;
    int count = 0;

    for (i = 0; i < db->game_count; ++i) {
        if (strcmp(db->games[i].player_b, player_id) == 0) {
            out[count++] = i;
        }
    }
    return count;
}

static int linear_by_a_result(const Database *db, const char *player_id,
                              GameResult result, int *out)
{
    int i;
    int count = 0;

    for (i = 0; i < db->game_count; ++i) {
        if (strcmp(db->games[i].player_a, player_id) == 0 &&
            db->games[i].result == result) {
            out[count++] = i;
        }
    }
    return count;
}

static void check_indices(TestContext *ctx, const char *label,
                          const int *actual, int actual_count,
                          const int *expected, int expected_count)
{
    int i;

    test_check(ctx, actual_count == expected_count, label, __FILE__, __LINE__);
    if (actual_count != expected_count) {
        return;
    }
    for (i = 0; i < expected_count; ++i) {
        test_check(ctx, actual[i] == expected[i], label, __FILE__, __LINE__);
    }
}

static void verify_table_sorted(TestContext *ctx, const Database *db)
{
    int i;

    for (i = 1; i < db->game_count; ++i) {
        TEST_CHECK(ctx, strcmp(db->games[i - 1].id, db->games[i].id) < 0);
    }
}

static void verify_all_index_queries(TestContext *ctx, Database *db)
{
    static const char *const player_ids[] = {"P001", "P002", "P003"};
    int actual[NOGO_GAME_MAX];
    int expected[NOGO_GAME_MAX];
    int actual_count;
    int expected_count;
    int p;
    int result;

    actual_count = game_index_list_by_start(&db->index, db->games,
                                            db->game_count, actual,
                                            NOGO_GAME_MAX);
    expected_count = linear_by_start(db, expected);
    check_indices(ctx, "开始时间索引与线性扫描", actual, actual_count,
                  expected, expected_count);
    for (p = 0; p < 3; ++p) {
        actual_count = game_index_find_by_a(&db->index, db->games,
                                            db->game_count, player_ids[p],
                                            actual, NOGO_GAME_MAX);
        expected_count = linear_by_a(db, player_ids[p], expected);
        check_indices(ctx, "棋手A索引与线性扫描", actual, actual_count,
                      expected, expected_count);
        actual_count = game_index_find_by_b(&db->index, db->games,
                                            db->game_count, player_ids[p],
                                            actual, NOGO_GAME_MAX);
        expected_count = linear_by_b(db, player_ids[p], expected);
        check_indices(ctx, "棋手B索引与线性扫描", actual, actual_count,
                      expected, expected_count);
        for (result = 0; result <= 2; ++result) {
            actual_count = game_index_find_by_a_result(
                &db->index, db->games, db->game_count, player_ids[p],
                (GameResult)result, actual, NOGO_GAME_MAX);
            expected_count = linear_by_a_result(db, player_ids[p],
                                                (GameResult)result, expected);
            check_indices(ctx, "复合索引与线性扫描", actual, actual_count,
                          expected, expected_count);
        }
    }
    TEST_CHECK(ctx, !game_index_is_dirty(&db->index));
    TEST_CHECK_INT(ctx, game_index_get_count(&db->index), db->game_count);
    verify_table_sorted(ctx, db);
}

static void test_start_order_keeps_main_table(TestContext *ctx)
{
    Database *db = new_db();
    int indices[NOGO_GAME_MAX];
    int count;

    TEST_CHECK(ctx, db != NULL);
    if (db == NULL) {
        return;
    }
    (void)add_player(db, "P001", PLAYER_ROLE_PRO, "柯洁");
    (void)add_player(db, "P002", PLAYER_ROLE_PRO, "连笑");
    (void)add_game(db, "G003", "P001", "P002", "2026/11/29/15",
                   "#", GAME_RESULT_ONGOING);
    (void)add_game(db, "G001", "P001", "P002", "2026/11/30/10",
                   "#", GAME_RESULT_ONGOING);
    (void)add_game(db, "G004", "P001", "P002", "2026/11/28/09",
                   "#", GAME_RESULT_ONGOING);
    (void)add_game(db, "G002", "P001", "P002", "2026/11/29/15",
                   "#", GAME_RESULT_ONGOING);
    TEST_CHECK(ctx, game_index_is_dirty(&db->index));
    TEST_CHECK_INT(ctx, game_index_get_count(&db->index), 0);
    count = manager_list_games_by_start(db, indices, NOGO_GAME_MAX);
    TEST_CHECK_INT(ctx, count, 4);
    TEST_CHECK_INT(ctx, indices[0], 3);
    TEST_CHECK_INT(ctx, indices[1], 1);
    TEST_CHECK_INT(ctx, indices[2], 2);
    TEST_CHECK_INT(ctx, indices[3], 0);
    TEST_CHECK(ctx, !game_index_is_dirty(&db->index));
    TEST_CHECK_INT(ctx, game_index_get_count(&db->index), 4);
    TEST_CHECK_STRING(ctx, db->games[0].id, "G001");
    TEST_CHECK_STRING(ctx, db->games[1].id, "G002");
    TEST_CHECK_STRING(ctx, db->games[2].id, "G003");
    TEST_CHECK_STRING(ctx, db->games[3].id, "G004");
    free(db);
}

static void test_dirty_lazy_rebuild(TestContext *ctx)
{
    Database *db = new_db();
    Game updated;
    int indices[NOGO_GAME_MAX];
    int count;

    TEST_CHECK(ctx, db != NULL);
    if (db == NULL) {
        return;
    }
    (void)add_player(db, "P001", PLAYER_ROLE_PRO, "柯洁");
    (void)add_player(db, "P002", PLAYER_ROLE_PRO, "连笑");
    (void)add_game(db, "G001", "P001", "P002", "2026/11/29/15",
                   "#", GAME_RESULT_ONGOING);
    (void)add_game(db, "G002", "P002", "P001", "2026/11/29/16",
                   "#", GAME_RESULT_ONGOING);
    TEST_CHECK(ctx, game_index_is_dirty(&db->index));
    TEST_CHECK_INT(ctx, game_index_get_count(&db->index), 0);
    count = game_index_find_by_a(&db->index, db->games, db->game_count,
                                 "P001", indices, NOGO_GAME_MAX);
    TEST_CHECK_INT(ctx, count, 1);
    TEST_CHECK_INT(ctx, indices[0], 0);
    TEST_CHECK(ctx, !game_index_is_dirty(&db->index));
    TEST_CHECK_INT(ctx, game_index_get_count(&db->index), 2);
    count = game_index_find_by_b(&db->index, db->games, db->game_count,
                                 "P001", indices, NOGO_GAME_MAX);
    TEST_CHECK_INT(ctx, count, 1);
    TEST_CHECK_INT(ctx, indices[0], 1);
    TEST_CHECK_INT(ctx, add_game(db, "G003", "P001", "P002", "2026/11/29/17",
                                 "#", GAME_RESULT_ONGOING), MANAGER_OK);
    TEST_CHECK(ctx, game_index_is_dirty(&db->index));
    TEST_CHECK_INT(ctx, game_index_get_count(&db->index), 2);
    count = game_index_find_by_a(&db->index, db->games, db->game_count,
                                 "P001", indices, NOGO_GAME_MAX);
    TEST_CHECK_INT(ctx, count, 2);
    TEST_CHECK(ctx, !game_index_is_dirty(&db->index));
    TEST_CHECK_INT(ctx, game_index_get_count(&db->index), 3);
    updated = db->games[2];
    updated.result = GAME_RESULT_A_WIN;
    updated.has_end = 1;
    updated.end = updated.start;
    TEST_CHECK_INT(ctx, manager_update_game(db, "G003", &updated, NULL, 0),
                   MANAGER_OK);
    TEST_CHECK(ctx, game_index_is_dirty(&db->index));
    TEST_CHECK_INT(ctx, game_index_find_by_a_result(
                           &db->index, db->games, db->game_count, "P001",
                           GAME_RESULT_A_WIN, indices, NOGO_GAME_MAX), 1);
    TEST_CHECK(ctx, !game_index_is_dirty(&db->index));
    TEST_CHECK_INT(ctx, manager_delete_game(db, "G002", NULL, 0), MANAGER_OK);
    TEST_CHECK(ctx, game_index_is_dirty(&db->index));
    count = game_index_list_by_start(&db->index, db->games, db->game_count,
                                     indices, NOGO_GAME_MAX);
    TEST_CHECK_INT(ctx, count, 2);
    TEST_CHECK(ctx, !game_index_is_dirty(&db->index));
    TEST_CHECK_INT(ctx, game_index_get_count(&db->index), 2);
    free(db);
}

static void test_index_queries_match_linear_scan(TestContext *ctx)
{
    Database *db = new_db();
    Game updated;

    TEST_CHECK(ctx, db != NULL);
    if (db == NULL) {
        return;
    }
    (void)add_player(db, "P001", PLAYER_ROLE_PRO, "柯洁");
    (void)add_player(db, "P002", PLAYER_ROLE_PRO, "连笑");
    (void)add_player(db, "P003", PLAYER_ROLE_PRO, "战鹰");
    (void)add_game(db, "G005", "P001", "P002", "2026/11/27/08",
                   "#", GAME_RESULT_ONGOING);
    (void)add_game(db, "G002", "P002", "P003", "2026/11/29/10",
                   "2026/11/29/12", GAME_RESULT_A_WIN);
    (void)add_game(db, "G004", "P001", "P003", "2026/11/29/15",
                   "2026/11/29/17", GAME_RESULT_B_WIN);
    (void)add_game(db, "G001", "P001", "P002", "2026/11/28/15",
                   "#", GAME_RESULT_ONGOING);
    (void)add_game(db, "G003", "P003", "P001", "2026/11/29/15",
                   "2026/11/29/16", GAME_RESULT_A_WIN);
    TEST_CHECK(ctx, game_index_is_dirty(&db->index));
    verify_all_index_queries(ctx, db);
    TEST_CHECK_INT(ctx, add_game(db, "G006", "P002", "P001",
                                 "2026/11/29/10", "#", GAME_RESULT_ONGOING),
                   MANAGER_OK);
    TEST_CHECK(ctx, game_index_is_dirty(&db->index));
    verify_all_index_queries(ctx, db);
    updated = db->games[manager_find_game_index(db, "G002")];
    updated.result = GAME_RESULT_B_WIN;
    (void)model_parse_datetime("2026/11/29/11", &updated.start);
    TEST_CHECK_INT(ctx, manager_update_game(db, "G002", &updated, NULL, 0),
                   MANAGER_OK);
    TEST_CHECK(ctx, game_index_is_dirty(&db->index));
    verify_all_index_queries(ctx, db);
    TEST_CHECK_INT(ctx, manager_delete_game(db, "G004", NULL, 0), MANAGER_OK);
    TEST_CHECK(ctx, game_index_is_dirty(&db->index));
    verify_all_index_queries(ctx, db);
    updated = db->games[manager_find_game_index(db, "G003")];
    (void)snprintf(updated.player_a, sizeof(updated.player_a), "%s", "P002");
    (void)snprintf(updated.player_b, sizeof(updated.player_b), "%s", "P003");
    updated.result = GAME_RESULT_A_WIN;
    TEST_CHECK_INT(ctx, manager_update_game(db, "G003", &updated, NULL, 0),
                   MANAGER_OK);
    TEST_CHECK(ctx, game_index_is_dirty(&db->index));
    verify_all_index_queries(ctx, db);
    TEST_CHECK_INT(ctx, add_game(db, "G004", "P001", "P003",
                                 "2026/11/29/15", "2026/11/29/17",
                                 GAME_RESULT_B_WIN), MANAGER_OK);
    verify_all_index_queries(ctx, db);
    TEST_CHECK_INT(ctx, manager_delete_game(db, "G001", NULL, 0), MANAGER_OK);
    verify_all_index_queries(ctx, db);
    updated = db->games[manager_find_game_index(db, "G006")];
    updated.result = GAME_RESULT_A_WIN;
    updated.has_end = 1;
    updated.end = updated.start;
    updated.end.hour += 1;
    TEST_CHECK_INT(ctx, manager_update_game(db, "G006", &updated, NULL, 0),
                   MANAGER_OK);
    verify_all_index_queries(ctx, db);
    free(db);
}

static void test_full_index_capacity(TestContext *ctx)
{
    Database *db = new_db();
    int indices[NOGO_GAME_MAX];
    int count;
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
        (void)add_game(db, id, "P001", "P002", "2026/11/29/15",
                       "#", GAME_RESULT_ONGOING);
    }
    TEST_CHECK_INT(ctx, db->game_count, NOGO_GAME_MAX);
    TEST_CHECK_INT(ctx, game_index_ensure(&db->index, db->games,
                                         db->game_count), 0);
    TEST_CHECK_INT(ctx, game_index_get_count(&db->index), NOGO_GAME_MAX);
    count = game_index_list_by_start(&db->index, db->games, db->game_count,
                                     indices, NOGO_GAME_MAX);
    TEST_CHECK_INT(ctx, count, NOGO_GAME_MAX);
    TEST_CHECK_INT(ctx, indices[0], 0);
    TEST_CHECK_INT(ctx, indices[NOGO_GAME_MAX - 1], NOGO_GAME_MAX - 1);
    count = game_index_find_by_a(&db->index, db->games, db->game_count,
                                 "P001", indices, NOGO_GAME_MAX);
    TEST_CHECK_INT(ctx, count, NOGO_GAME_MAX);
    TEST_CHECK_INT(ctx, game_index_find_by_a(&db->index, db->games,
                                             db->game_count, "P001", indices,
                                             NOGO_GAME_MAX - 1), -1);
    TEST_CHECK_INT(ctx, add_game(db, "G001", "P002", "P001",
                                 "2026/11/29/16", "#", GAME_RESULT_ONGOING),
                   MANAGER_ERR_FULL);
    TEST_CHECK_INT(ctx, game_index_get_count(&db->index), NOGO_GAME_MAX);
    free(db);
}

void test_index_suite(TestContext *ctx)
{
    test_start_order_keeps_main_table(ctx);
    test_dirty_lazy_rebuild(ctx);
    test_index_queries_match_linear_scan(ctx);
    test_full_index_capacity(ctx);
}
