#include "test_suites.h"

#include "manager.h"
#include "storage.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TEST_TEXT_SIZE 8192

static int write_text(const char *path, const char *text)
{
    FILE *file = fopen(path, "wb");

    if (file == NULL) {
        return 0;
    }
    if (fputs(text, file) == EOF) {
        (void)fclose(file);
        return 0;
    }
    return fclose(file) == 0;
}

static int read_text(const char *path, char *buffer, size_t buffer_size)
{
    FILE *file = fopen(path, "rb");
    size_t length;

    if (file == NULL) {
        return 0;
    }
    length = fread(buffer, 1, buffer_size - 1, file);
    buffer[length] = '\0';
    (void)fclose(file);
    return 1;
}

static Database *new_db(void)
{
    Database *db = (Database *)malloc(sizeof(*db));

    if (db != NULL) {
        manager_init(db);
    }
    return db;
}

static int text_contains(const char *text, const char *needle)
{
    return strstr(text, needle) != NULL;
}

static const char *const BAD_PLAYERS =
    "P001 职业 柯洁 九段 棋圣\n"
    "P002 业余 连笑 九段 天元\n"
    "P002 职业 重复 九段 无\n"
    "P003 职业 战鹰 二段\n"
    "P004 职业 小 陈 九段 无\n"
    "P005 其他 战鹰 二段 无\n"
    "P006 职业 战鹰 二段 无 extra\n"
    "P000 职业 非法 九段 无\n"
    "\n"
    "P007 职业 战鹰 二段 无\n";

static const char *const BAD_GAMES =
    "G001 P001 P002 2026/11/28/15 # 0\n"
    "G002 P002 P007 2026/11/29/10 2026/11/29/12 1\n"
    "G003 P001 P007 2026/11/29/15 2026/11/29/17 2\n"
    "G001 P001 P007 2026/11/29/15 # 0\n"
    "G004 P001 P999 2026/11/29/15 # 0\n"
    "G005 P001 P001 2026/11/29/15 # 0\n"
    "G006 P001 P002 2026/11/29/15 2026/11/29/16 0\n"
    "G007 P001 P002 2026/11/29/15 # 1\n"
    "G008 P001 P002 2026/11/29/15 2026/11/29/14 1\n"
    "G009 P001 P002 2026/02/30/15 # 0\n"
    "G010 P001 P002 2026/11/29/24 # 0\n"
    "G011 P001 P002 2026/11/29/15 2026/11/29/16 3\n"
    "G012 P001 P002 2026/11/29/15 2026/11/29/16\n"
    "G013 P001 P002 2026/11/29/15 2026/11/29/16 1 extra\n"
    "\n"
    "G015 P002 P001 2026/11/30/09 2026/11/30/09 1\n"
    "G016 P001 P003 2026/11/29/15 # 0\n";

static const char *const VALID_PLAYERS =
    "P001 职业 柯洁 九段 棋圣\n"
    "P002 职业 连笑 九段 天元\n"
    "P003 职业 战鹰 二段 无\n"
    "P004 业余 小陈 未定段 无\n";

static const char *const VALID_GAMES =
    "G001 P001 P002 2026/11/28/15 # 0\n"
    "G002 P002 P003 2026/11/29/10 2026/11/29/12 1\n"
    "G003 P001 P004 2026/11/29/15 2026/11/29/17 2\n";

static void test_load_reports_invalid_and_skips(TestContext *ctx)
{
    Database *db = new_db();
    LoadSummary summary;
    StorageStatus status;
    FILE *report;
    char report_text[TEST_TEXT_SIZE];
    size_t length;

    TEST_CHECK(ctx, db != NULL);
    if (db == NULL) {
        return;
    }
    TEST_CHECK(ctx, write_text("bad_players.txt", BAD_PLAYERS));
    TEST_CHECK(ctx, write_text("bad_games.txt", BAD_GAMES));
    report = tmpfile();
    TEST_CHECK(ctx, report != NULL);
    if (report == NULL) {
        free(db);
        return;
    }
    status = storage_load(db, "bad_players.txt", "bad_games.txt", report,
                          &summary);
    TEST_CHECK_INT(ctx, status, STORAGE_OK);
    TEST_CHECK_INT(ctx, summary.player_loaded, 3);
    TEST_CHECK_INT(ctx, summary.player_skipped, 6);
    TEST_CHECK_INT(ctx, summary.game_loaded, 4);
    TEST_CHECK_INT(ctx, summary.game_skipped, 12);
    TEST_CHECK_INT(ctx, db->player_count, 3);
    TEST_CHECK_INT(ctx, db->game_count, 4);
    TEST_CHECK_STRING(ctx, db->players[0].id, "P001");
    TEST_CHECK_STRING(ctx, db->players[1].id, "P002");
    TEST_CHECK_STRING(ctx, db->players[2].id, "P007");
    TEST_CHECK_STRING(ctx, db->games[0].id, "G001");
    TEST_CHECK_STRING(ctx, db->games[1].id, "G002");
    TEST_CHECK_STRING(ctx, db->games[2].id, "G003");
    TEST_CHECK_STRING(ctx, db->games[3].id, "G015");
    TEST_CHECK_INT(ctx, db->games[3].result, GAME_RESULT_A_WIN);
    TEST_CHECK_INT(ctx, manager_check_consistency(db, NULL, 0), MANAGER_OK);
    rewind(report);
    length = fread(report_text, 1, sizeof(report_text) - 1, report);
    report_text[length] = '\0';
    (void)fclose(report);
    TEST_CHECK(ctx, text_contains(report_text, "bad_players.txt:3:"));
    TEST_CHECK(ctx, text_contains(report_text, "bad_players.txt:4:"));
    TEST_CHECK(ctx, text_contains(report_text, "bad_players.txt:5:"));
    TEST_CHECK(ctx, text_contains(report_text, "bad_players.txt:6:"));
    TEST_CHECK(ctx, text_contains(report_text, "bad_players.txt:7:"));
    TEST_CHECK(ctx, text_contains(report_text, "bad_players.txt:8:"));
    TEST_CHECK(ctx, text_contains(report_text, "字段数量错误"));
    TEST_CHECK(ctx, text_contains(report_text, "bad_games.txt:4:"));
    TEST_CHECK(ctx, text_contains(report_text, "bad_games.txt:5:"));
    TEST_CHECK(ctx, text_contains(report_text, "bad_games.txt:6:"));
    TEST_CHECK(ctx, text_contains(report_text, "bad_games.txt:7:"));
    TEST_CHECK(ctx, text_contains(report_text, "bad_games.txt:8:"));
    TEST_CHECK(ctx, text_contains(report_text, "bad_games.txt:9:"));
    TEST_CHECK(ctx, text_contains(report_text, "bad_games.txt:10:"));
    TEST_CHECK(ctx, text_contains(report_text, "bad_games.txt:11:"));
    TEST_CHECK(ctx, text_contains(report_text, "bad_games.txt:12:"));
    TEST_CHECK(ctx, text_contains(report_text, "bad_games.txt:13:"));
    TEST_CHECK(ctx, text_contains(report_text, "bad_games.txt:14:"));
    TEST_CHECK(ctx, text_contains(report_text, "bad_games.txt:17:"));
    TEST_CHECK(ctx, text_contains(report_text, "不能相同"));
    TEST_CHECK(ctx, text_contains(report_text, "不存在"));
    TEST_CHECK(ctx, text_contains(report_text, "不能早于开始时间"));
    TEST_CHECK(ctx, text_contains(report_text, "结束时间必须为 #"));
    TEST_CHECK(ctx, text_contains(report_text, "结束时间必须为合法时间"));
    TEST_CHECK(ctx, text_contains(report_text, "战况只能为"));
    free(db);
    (void)remove("bad_players.txt");
    (void)remove("bad_games.txt");
}

static void test_load_does_not_modify_files(TestContext *ctx)
{
    Database *db = new_db();
    LoadSummary summary;
    char before_players[TEST_TEXT_SIZE];
    char after_players[TEST_TEXT_SIZE];
    char before_games[TEST_TEXT_SIZE];
    char after_games[TEST_TEXT_SIZE];

    TEST_CHECK(ctx, db != NULL);
    if (db == NULL) {
        return;
    }
    TEST_CHECK(ctx, write_text("readonly_players.txt", VALID_PLAYERS));
    TEST_CHECK(ctx, write_text("readonly_games.txt", VALID_GAMES));
    TEST_CHECK(ctx, read_text("readonly_players.txt", before_players,
                              sizeof(before_players)));
    TEST_CHECK(ctx, read_text("readonly_games.txt", before_games,
                              sizeof(before_games)));
    TEST_CHECK_INT(ctx, storage_load(db, "readonly_players.txt",
                                     "readonly_games.txt", NULL, &summary),
                   STORAGE_OK);
    TEST_CHECK(ctx, read_text("readonly_players.txt", after_players,
                              sizeof(after_players)));
    TEST_CHECK(ctx, read_text("readonly_games.txt", after_games,
                              sizeof(after_games)));
    TEST_CHECK_STRING(ctx, after_players, before_players);
    TEST_CHECK_STRING(ctx, after_games, before_games);
    TEST_CHECK_INT(ctx, summary.player_loaded, 4);
    TEST_CHECK_INT(ctx, summary.game_loaded, 3);
    free(db);
    (void)remove("readonly_players.txt");
    (void)remove("readonly_games.txt");
}

static void test_save_reload_roundtrip(TestContext *ctx)
{
    Database *db = new_db();
    Database *reloaded = new_db();
    LoadSummary load_summary;
    LoadSummary reload_summary;
    Player extra;
    Player player_update;
    Game extra_game;
    Game game_update;
    char buffer[TEST_TEXT_SIZE];
    char reason[NOGO_REASON_SIZE];

    TEST_CHECK(ctx, db != NULL && reloaded != NULL);
    if (db == NULL || reloaded == NULL) {
        free(db);
        free(reloaded);
        return;
    }
    TEST_CHECK(ctx, write_text("save_players_in.txt", VALID_PLAYERS));
    TEST_CHECK(ctx, write_text("save_games_in.txt", VALID_GAMES));
    TEST_CHECK_INT(ctx, storage_load(db, "save_players_in.txt",
                                     "save_games_in.txt", NULL, &load_summary),
                   STORAGE_OK);
    memset(&extra, 0, sizeof(extra));
    (void)snprintf(extra.id, sizeof(extra.id), "%s", "P005");
    extra.role = PLAYER_ROLE_AMATEUR;
    (void)snprintf(extra.name, sizeof(extra.name), "%s", "小张");
    (void)snprintf(extra.rank, sizeof(extra.rank), "%s", "未定段");
    (void)snprintf(extra.title, sizeof(extra.title), "%s", "无");
    TEST_CHECK_INT(ctx, manager_add_player(db, &extra, reason,
                                           sizeof(reason)), MANAGER_OK);
    player_update = db->players[2];
    (void)snprintf(player_update.rank, sizeof(player_update.rank), "%s", "三段");
    TEST_CHECK_INT(ctx, manager_update_player(db, "P003", &player_update, reason,
                                              sizeof(reason)), MANAGER_OK);
    memset(&extra_game, 0, sizeof(extra_game));
    (void)snprintf(extra_game.id, sizeof(extra_game.id), "%s", "G004");
    (void)snprintf(extra_game.player_a, sizeof(extra_game.player_a), "%s",
                   "P005");
    (void)snprintf(extra_game.player_b, sizeof(extra_game.player_b), "%s",
                   "P001");
    (void)model_parse_datetime("2026/12/01/09", &extra_game.start);
    extra_game.has_end = 0;
    extra_game.result = GAME_RESULT_ONGOING;
    TEST_CHECK_INT(ctx, manager_add_game(db, &extra_game, reason,
                                         sizeof(reason)), MANAGER_OK);
    game_update = db->games[1];
    game_update.result = GAME_RESULT_B_WIN;
    game_update.end = game_update.start;
    TEST_CHECK_INT(ctx, manager_update_game(db, "G002", &game_update, reason,
                                            sizeof(reason)), MANAGER_OK);
    TEST_CHECK_INT(ctx, manager_delete_game(db, "G003", reason,
                                            sizeof(reason)), MANAGER_OK);
    TEST_CHECK_INT(ctx, storage_save(db, "save_players_out.txt",
                                     "save_games_out.txt"), STORAGE_OK);
    TEST_CHECK(ctx, read_text("save_players_out.txt", buffer, sizeof(buffer)));
    TEST_CHECK(ctx, buffer[0] == 'P');
    TEST_CHECK(ctx, read_text("save_games_out.txt", buffer, sizeof(buffer)));
    TEST_CHECK(ctx, buffer[0] == 'G');
    TEST_CHECK(ctx, text_contains(buffer, "G004 P005 P001 2026/12/01/09 # 0"));
    TEST_CHECK_INT(ctx, storage_load(reloaded, "save_players_out.txt",
                                     "save_games_out.txt", NULL,
                                     &reload_summary), STORAGE_OK);
    TEST_CHECK_INT(ctx, reload_summary.player_loaded, 5);
    TEST_CHECK_INT(ctx, reload_summary.game_loaded, 3);
    TEST_CHECK_INT(ctx, reload_summary.player_skipped, 0);
    TEST_CHECK_INT(ctx, reload_summary.game_skipped, 0);
    TEST_CHECK_INT(ctx, reloaded->player_count, 5);
    TEST_CHECK_INT(ctx, reloaded->game_count, 3);
    TEST_CHECK_STRING(ctx, reloaded->players[4].id, "P005");
    TEST_CHECK_STRING(ctx, reloaded->players[2].rank, "三段");
    TEST_CHECK_STRING(ctx, reloaded->games[0].id, "G001");
    TEST_CHECK_STRING(ctx, reloaded->games[1].id, "G002");
    TEST_CHECK_STRING(ctx, reloaded->games[2].id, "G004");
    TEST_CHECK_INT(ctx, reloaded->games[1].result, GAME_RESULT_B_WIN);
    TEST_CHECK_INT(ctx, reloaded->games[1].end.hour, 10);
    TEST_CHECK_INT(ctx, manager_check_consistency(reloaded, reason,
                                                  sizeof(reason)), MANAGER_OK);
    free(db);
    free(reloaded);
    (void)remove("save_players_in.txt");
    (void)remove("save_games_in.txt");
    (void)remove("save_players_out.txt");
    (void)remove("save_games_out.txt");
}

static void test_storage_error_statuses(TestContext *ctx)
{
    Database *db = new_db();
    LoadSummary summary;
    FILE *report;

    TEST_CHECK(ctx, db != NULL);
    if (db == NULL) {
        return;
    }
    TEST_CHECK(ctx, write_text("error_players.txt", VALID_PLAYERS));
    TEST_CHECK(ctx, write_text("error_games.txt", VALID_GAMES));
    report = tmpfile();
    TEST_CHECK(ctx, report != NULL);
    if (report != NULL) {
        TEST_CHECK_INT(ctx, storage_load(NULL, "error_players.txt",
                                         "error_games.txt", report, &summary),
                       STORAGE_ERR_NULL);
        TEST_CHECK_INT(ctx, storage_load(db, "missing_players.txt",
                                         "error_games.txt", report, &summary),
                       STORAGE_ERR_OPEN_PLAYERS);
        TEST_CHECK_INT(ctx, storage_load(db, "error_players.txt",
                                         "missing_games.txt", report, &summary),
                       STORAGE_ERR_OPEN_GAMES);
        (void)fclose(report);
    }
    TEST_CHECK_INT(ctx, storage_save(NULL, "error_players.txt",
                                     "error_games.txt"), STORAGE_ERR_NULL);
    TEST_CHECK_INT(ctx, storage_save(db, "no_such_directory/nogo_players.txt",
                                     "no_such_directory/nogo_games.txt"),
                   STORAGE_ERR_WRITE_PLAYERS);
    free(db);
    (void)remove("error_players.txt");
    (void)remove("error_games.txt");
}

void test_storage_suite(TestContext *ctx)
{
    test_load_reports_invalid_and_skips(ctx);
    test_load_does_not_modify_files(ctx);
    test_save_reload_roundtrip(ctx);
    test_storage_error_statuses(ctx);
}
