#include "test_suites.h"

#include "model.h"

#include <stdio.h>
#include <string.h>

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

static void test_ids_and_text_enums(TestContext *ctx)
{
    TEST_CHECK(ctx, model_player_id_valid("P001"));
    TEST_CHECK(ctx, model_player_id_valid("P999"));
    TEST_CHECK(ctx, !model_player_id_valid("P000"));
    TEST_CHECK(ctx, !model_player_id_valid("P1000"));
    TEST_CHECK(ctx, !model_player_id_valid("p001"));
    TEST_CHECK(ctx, !model_player_id_valid("P01a"));
    TEST_CHECK(ctx, !model_player_id_valid(NULL));
    TEST_CHECK(ctx, model_game_id_valid("G001"));
    TEST_CHECK(ctx, model_game_id_valid("G999"));
    TEST_CHECK(ctx, !model_game_id_valid("G000"));
    TEST_CHECK(ctx, !model_game_id_valid("P001"));
    TEST_CHECK_INT(ctx, model_role_from_text("职业"), PLAYER_ROLE_PRO);
    TEST_CHECK_INT(ctx, model_role_from_text("业余"), PLAYER_ROLE_AMATEUR);
    TEST_CHECK_INT(ctx, model_role_from_text("其他"), PLAYER_ROLE_INVALID);
    TEST_CHECK_STRING(ctx, model_role_text(PLAYER_ROLE_PRO), "职业");
    TEST_CHECK_STRING(ctx, model_role_text(PLAYER_ROLE_AMATEUR), "业余");
    TEST_CHECK_INT(ctx, model_result_from_text("0"), GAME_RESULT_ONGOING);
    TEST_CHECK_INT(ctx, model_result_from_text("1"), GAME_RESULT_A_WIN);
    TEST_CHECK_INT(ctx, model_result_from_text("2"), GAME_RESULT_B_WIN);
    TEST_CHECK_INT(ctx, model_result_from_text("3"), GAME_RESULT_INVALID);
    TEST_CHECK_INT(ctx, model_result_from_text("01"), GAME_RESULT_INVALID);
    TEST_CHECK_STRING(ctx, model_result_text(GAME_RESULT_A_WIN), "棋手A胜");
}

static void test_datetime_validation(TestContext *ctx)
{
    DateTime first;
    DateTime second;
    DateTime parsed;
    char text[NOGO_TIME_SIZE];

    TEST_CHECK(ctx, model_parse_datetime("2026/11/28/15", &first));
    TEST_CHECK_INT(ctx, first.year, 2026);
    TEST_CHECK_INT(ctx, first.month, 11);
    TEST_CHECK_INT(ctx, first.day, 28);
    TEST_CHECK_INT(ctx, first.hour, 15);
    TEST_CHECK(ctx, model_parse_datetime("2024/02/29/00", &parsed));
    TEST_CHECK(ctx, !model_parse_datetime("2025/02/29/00", &parsed));
    TEST_CHECK(ctx, !model_parse_datetime("2026/13/01/10", &parsed));
    TEST_CHECK(ctx, !model_parse_datetime("2026/00/01/10", &parsed));
    TEST_CHECK(ctx, !model_parse_datetime("2026/11/31/10", &parsed));
    TEST_CHECK(ctx, !model_parse_datetime("2026/11/28/24", &parsed));
    TEST_CHECK(ctx, !model_parse_datetime("2026/11/28/-1", &parsed));
    TEST_CHECK(ctx, !model_parse_datetime("2026-11-28/15", &parsed));
    TEST_CHECK(ctx, !model_parse_datetime("2026/11/28", &parsed));
    TEST_CHECK(ctx, model_parse_datetime("2026/11/28/15", &second));
    TEST_CHECK_INT(ctx, model_compare_datetime(&first, &second), 0);
    TEST_CHECK(ctx, model_parse_datetime("2026/11/29/15", &second));
    TEST_CHECK(ctx, model_compare_datetime(&first, &second) < 0);
    TEST_CHECK(ctx, model_compare_datetime(&second, &first) > 0);
    model_format_datetime(&first, text, sizeof(text));
    TEST_CHECK_STRING(ctx, text, "2026/11/28/15");
}

static void test_player_validation(TestContext *ctx)
{
    Player player = make_player("P001", PLAYER_ROLE_PRO, "柯洁", "九段", "棋圣");
    char reason[NOGO_REASON_SIZE];

    TEST_CHECK(ctx, model_validate_player(&player, reason, sizeof(reason)));
    (void)snprintf(player.id, sizeof(player.id), "%s", "P000");
    TEST_CHECK(ctx, !model_validate_player(&player, reason, sizeof(reason)));
    TEST_CHECK(ctx, strstr(reason, "编号格式非法") != NULL);
    player = make_player("P001", PLAYER_ROLE_PRO, "柯 洁", "九段", "棋圣");
    TEST_CHECK(ctx, !model_validate_player(&player, reason, sizeof(reason)));
    TEST_CHECK(ctx, strstr(reason, "不能包含空白字符") != NULL);
    player = make_player("P001", PLAYER_ROLE_PRO, "", "九段", "棋圣");
    TEST_CHECK(ctx, !model_validate_player(&player, reason, sizeof(reason)));
    player = make_player("P001", PLAYER_ROLE_INVALID, "柯洁", "九段", "棋圣");
    TEST_CHECK(ctx, !model_validate_player(&player, reason, sizeof(reason)));
    player = make_player("P001", PLAYER_ROLE_AMATEUR, "小陈", "未定段", "无");
    TEST_CHECK(ctx, model_validate_player(&player, reason, sizeof(reason)));
}

static void test_game_linkage_validation(TestContext *ctx)
{
    Game game = make_game("G001", "P001", "P002", "2026/11/29/15",
                          "2026/11/29/15", GAME_RESULT_A_WIN);
    char reason[NOGO_REASON_SIZE];

    TEST_CHECK(ctx, model_validate_game_record(&game, reason, sizeof(reason)));
    game.result = GAME_RESULT_ONGOING;
    TEST_CHECK(ctx, !model_validate_game_record(&game, reason, sizeof(reason)));
    TEST_CHECK(ctx, strstr(reason, "结束时间必须为 #") != NULL);
    game.has_end = 0;
    TEST_CHECK(ctx, model_validate_game_record(&game, reason, sizeof(reason)));
    game.result = GAME_RESULT_A_WIN;
    TEST_CHECK(ctx, !model_validate_game_record(&game, reason, sizeof(reason)));
    game.has_end = 1;
    game.end = game.start;
    game.end.hour = game.start.hour - 1;
    TEST_CHECK(ctx, !model_validate_game_record(&game, reason, sizeof(reason)));
    TEST_CHECK(ctx, strstr(reason, "不能早于开始时间") != NULL);
    game.end = game.start;
    game.result = GAME_RESULT_B_WIN;
    TEST_CHECK(ctx, model_validate_game_record(&game, reason, sizeof(reason)));
}

static void test_game_field_validation(TestContext *ctx)
{
    Game game = make_game("G001", "P001", "P002", "2026/11/29/15",
                          "#", GAME_RESULT_ONGOING);
    char reason[NOGO_REASON_SIZE];

    game.player_b[3] = '1';
    TEST_CHECK(ctx, !model_validate_game_record(&game, reason, sizeof(reason)));
    TEST_CHECK(ctx, strstr(reason, "不能相同") != NULL);
    game = make_game("G000", "P001", "P002", "2026/11/29/15",
                     "#", GAME_RESULT_ONGOING);
    TEST_CHECK(ctx, !model_validate_game_record(&game, reason, sizeof(reason)));
    game = make_game("G001", "P001", "P002", "2026/02/30/15",
                     "#", GAME_RESULT_ONGOING);
    TEST_CHECK(ctx, !model_validate_game_record(&game, reason, sizeof(reason)));
    game = make_game("G001", "P001", "P002", "2026/11/29/15",
                     "#", (GameResult)3);
    TEST_CHECK(ctx, !model_validate_game_record(&game, reason, sizeof(reason)));
    TEST_CHECK(ctx, strstr(reason, "战况只能为") != NULL);
    game = make_game("G001", "P001", "P002", "2026/11/29/15",
                     "2026/11/29/16", GAME_RESULT_ONGOING);
    TEST_CHECK(ctx, !model_validate_game_record(&game, reason, sizeof(reason)));
    game = make_game("G001", "P001", "P002", "2026/11/29/15",
                     "#", GAME_RESULT_A_WIN);
    TEST_CHECK(ctx, !model_validate_game_record(&game, reason, sizeof(reason)));
}

void test_model_suite(TestContext *ctx)
{
    test_ids_and_text_enums(ctx);
    test_datetime_validation(ctx);
    test_player_validation(ctx);
    test_game_linkage_validation(ctx);
    test_game_field_validation(ctx);
}
