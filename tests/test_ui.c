#include "test_suites.h"

#include "manager.h"
#include "ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TEST_UI_TEXT_SIZE 8192

static Database *new_db(void)
{
    Database *db = (Database *)malloc(sizeof(*db));

    if (db != NULL) {
        manager_init(db);
    }
    return db;
}

static int read_stream(FILE *file, char *buffer, size_t size)
{
    size_t length;

    if (fflush(file) != 0) {
        return 0;
    }
    rewind(file);
    length = fread(buffer, 1, size - 1, file);
    buffer[length] = '\0';
    return 1;
}

static Player make_player(const char *id, PlayerRole role, const char *name,
                          const char *rank, const char *title)
{
    Player player;

    memset(&player, 0, sizeof(player));
    (void)snprintf(player.id, sizeof(player.id), "%s", id);
    player.role = role;
    (void)snprintf(player.name, sizeof(player.name), "%s", name);
    (void)snprintf(player.rank, sizeof(player.rank), "%s", rank);
    (void)snprintf(player.title, sizeof(player.title), "%s", title);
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

static int build_sample(Database *db)
{
    Player first = make_player("P001", PLAYER_ROLE_PRO, "柯洁", "九段", "棋圣");
    Player second = make_player("P002", PLAYER_ROLE_AMATEUR, "小陈", "未定段",
                                "无");
    Game first_game = make_game("G001", "P001", "P002", "2026/11/28/15",
                                "#", GAME_RESULT_ONGOING);
    Game second_game = make_game("G002", "P002", "P001", "2026/11/29/10",
                                 "2026/11/29/12", GAME_RESULT_A_WIN);

    if (manager_add_player(db, &first, NULL, 0) != MANAGER_OK ||
        manager_add_player(db, &second, NULL, 0) != MANAGER_OK ||
        manager_add_game(db, &first_game, NULL, 0) != MANAGER_OK ||
        manager_add_game(db, &second_game, NULL, 0) != MANAGER_OK) {
        return 0;
    }
    return 1;
}

static void test_width_and_padding(TestContext *ctx)
{
    FILE *out;
    char text[TEST_UI_TEXT_SIZE];

    TEST_CHECK_INT(ctx, ui_display_width("P001"), 4);
    TEST_CHECK_INT(ctx, ui_display_width("柯洁"), 4);
    TEST_CHECK_INT(ctx, (int)strlen("柯洁"), 6);
    TEST_CHECK_INT(ctx, ui_display_width("未定段"), 6);
    TEST_CHECK_INT(ctx, ui_display_width("棋手A胜"), 7);
    TEST_CHECK_INT(ctx, ui_display_width(""), 0);
    TEST_CHECK_INT(ctx, ui_display_width(NULL), 0);
    out = tmpfile();
    TEST_CHECK(ctx, out != NULL);
    if (out == NULL) {
        return;
    }
    ui_print_padded(out, "柯洁", 6);
    (void)fputs("|", out);
    ui_print_padded(out, "A", 1);
    (void)fputs("|", out);
    ui_print_padded(out, "P001", 2);
    TEST_CHECK(ctx, read_stream(out, text, sizeof(text)));
    TEST_CHECK_STRING(ctx, text, "柯洁  |A|P001");
    (void)fclose(out);
}

static void test_empty_messages(TestContext *ctx)
{
    Database *db = new_db();
    FILE *out;
    char text[TEST_UI_TEXT_SIZE];

    TEST_CHECK(ctx, db != NULL);
    if (db == NULL) {
        return;
    }
    out = tmpfile();
    TEST_CHECK(ctx, out != NULL);
    if (out != NULL) {
        ui_print_players(out, db);
        ui_print_games(out, db);
        ui_print_players_order(out, db, NULL, 0);
        ui_print_games_order(out, db, NULL, 0);
        TEST_CHECK(ctx, read_stream(out, text, sizeof(text)));
        TEST_CHECK(ctx, strstr(text, "棋手表为空。\n") != NULL);
        TEST_CHECK(ctx, strstr(text, "棋局表为空。\n") != NULL);
        TEST_CHECK(ctx, strstr(text, "没有符合条件的棋手记录。\n") != NULL);
        TEST_CHECK(ctx, strstr(text, "没有符合条件的棋局记录。\n") != NULL);
        TEST_CHECK(ctx, strstr(text, "编号") == NULL);
        (void)fclose(out);
    }
    free(db);
}

static void test_tables_and_details(TestContext *ctx)
{
    Database *db = new_db();
    FILE *out;
    char text[TEST_UI_TEXT_SIZE];
    GameRefList refs;
    PlayerGameReport report;

    TEST_CHECK(ctx, db != NULL);
    if (db == NULL) {
        return;
    }
    TEST_CHECK(ctx, build_sample(db));
    out = tmpfile();
    TEST_CHECK(ctx, out != NULL);
    if (out == NULL) {
        free(db);
        return;
    }
    ui_print_players(out, db);
    ui_print_games(out, db);
    ui_print_player(out, &db->players[0]);
    ui_print_game(out, &db->games[0]);
    refs.count = 2;
    (void)snprintf(refs.ids[0], sizeof(refs.ids[0]), "%s", "G001");
    (void)snprintf(refs.ids[1], sizeof(refs.ids[1]), "%s", "G002");
    ui_print_game_refs(out, &refs);
    report.total = 3;
    report.wins = 1;
    report.ongoing = 1;
    ui_print_player_stats(out, "P001", &report);
    TEST_CHECK(ctx, read_stream(out, text, sizeof(text)));
    TEST_CHECK(ctx, strstr(text, "编号  身份  姓名  段位    最高头衔\n") != NULL);
    TEST_CHECK(ctx, strstr(text, "P001  职业  柯洁  九段    棋圣    \n") != NULL);
    TEST_CHECK(ctx, strstr(text, "P002  业余  小陈  未定段  无      \n") !=
                       NULL);
    TEST_CHECK(ctx, strstr(text, "棋手A胜") != NULL);
    TEST_CHECK(ctx, strstr(text, "2026/11/29/10") != NULL);
    TEST_CHECK(ctx, strstr(text, "2026/11/29/12") != NULL);
    TEST_CHECK(ctx, strstr(text, "棋局编号: G001\n") != NULL);
    TEST_CHECK(ctx, strstr(text, "棋手A（黑方先手）: P001\n") != NULL);
    TEST_CHECK(ctx, strstr(text, "棋手B（白方后手）: P002\n") != NULL);
    TEST_CHECK(ctx, strstr(text, "结束时间: #\n") != NULL);
    TEST_CHECK(ctx, strstr(text, "战况: 进行中\n") != NULL);
    TEST_CHECK(ctx, strstr(text,
                           "该棋手仍被以下 2 局棋引用：G001、G002\n") != NULL);
    TEST_CHECK(ctx, strstr(text,
                           "棋手 P001 参赛统计：总场次 3，胜场 1，进行中 1\n") !=
                       NULL);
    (void)fclose(out);
    free(db);
}

static void test_subset_order_follows_indices(TestContext *ctx)
{
    Database *db = new_db();
    FILE *out;
    char text[TEST_UI_TEXT_SIZE];
    const char *first;
    const char *second;
    int indices[2];

    TEST_CHECK(ctx, db != NULL);
    if (db == NULL) {
        return;
    }
    TEST_CHECK(ctx, build_sample(db));
    out = tmpfile();
    TEST_CHECK(ctx, out != NULL);
    if (out == NULL) {
        free(db);
        return;
    }
    indices[0] = 1;
    indices[1] = 0;
    ui_print_players_order(out, db, indices, 2);
    TEST_CHECK(ctx, read_stream(out, text, sizeof(text)));
    first = strstr(text, "P002");
    second = strstr(text, "P001");
    TEST_CHECK(ctx, first != NULL && second != NULL && first < second);
    (void)fclose(out);
    free(db);
}

void test_ui_suite(TestContext *ctx)
{
    test_width_and_padding(ctx);
    test_empty_messages(ctx);
    test_tables_and_details(ctx);
    test_subset_order_follows_indices(ctx);
}
