#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "manager.h"
#include "model.h"
#include "storage.h"
#include "ui.h"

#define MENU_INPUT_SIZE NOGO_LINE_SIZE
#define MENU_TEXT_SIZE NOGO_RANK_SIZE

typedef enum {
    MENU_EXIT = 0,
    MENU_LIST_PLAYERS = 1,
    MENU_LIST_GAMES,
    MENU_FIND_PLAYER,
    MENU_FIND_GAME,
    MENU_ADD_PLAYER,
    MENU_ADD_GAME,
    MENU_UPDATE_PLAYER,
    MENU_UPDATE_GAME,
    MENU_DELETE_PLAYER,
    MENU_DELETE_GAME,
    MENU_QUERY_ROLE,
    MENU_QUERY_NAME,
    MENU_REPORT_PLAYER,
    MENU_SORT_BY_START,
    MENU_SAVE,
    MENU_CHECK_CONSISTENCY,
    MENU_RELOAD
} MenuChoice;

typedef enum {
    PLAYER_FIELD_ROLE = 1,
    PLAYER_FIELD_NAME = 2,
    PLAYER_FIELD_RANK = 3,
    PLAYER_FIELD_TITLE = 4
} PlayerFieldChoice;

typedef enum {
    GAME_FIELD_A = 1,
    GAME_FIELD_B = 2,
    GAME_FIELD_START = 3,
    GAME_FIELD_END = 4,
    GAME_FIELD_RESULT = 5
} GameFieldChoice;

static void trim_whitespace(char *text)
{
    char *start = text;
    size_t length;

    while (*start != '\0' && isspace((unsigned char)*start)) {
        ++start;
    }
    length = strlen(start);
    while (length > 0 && isspace((unsigned char)start[length - 1])) {
        --length;
    }
    memmove(text, start, length);
    text[length] = '\0';
}

static int read_line(const char *prompt, char *buffer, size_t size)
{
    size_t length;
    int ch;

    for (;;) {
        (void)fputs(prompt, stdout);
        (void)fflush(stdout);
        if (fgets(buffer, (int)size, stdin) == NULL) {
            return 0;
        }
        length = strlen(buffer);
        if (length > 0 && buffer[length - 1] == '\n') {
            buffer[--length] = '\0';
            if (length > 0 && buffer[length - 1] == '\r') {
                buffer[--length] = '\0';
            }
            return 1;
        }
        if (feof(stdin)) {
            if (length > 0 && buffer[length - 1] == '\r') {
                buffer[--length] = '\0';
            }
            return 1;
        }
        ch = fgetc(stdin);
        while (ch != '\n' && ch != EOF) {
            ch = fgetc(stdin);
        }
        if (ch == EOF) {
            return 0;
        }
        (void)fputs("输入过长，请重新输入。\n", stdout);
    }
}

static int parse_int(const char *text, int *value)
{
    char *end = NULL;
    long parsed;

    errno = 0;
    parsed = strtol(text, &end, 10);
    if (text == end || end == NULL || *end != '\0' || errno == ERANGE ||
        parsed < INT_MIN || parsed > INT_MAX) {
        return 0;
    }
    *value = (int)parsed;
    return 1;
}

static int read_field(const char *prompt, char *destination,
                      size_t destination_size)
{
    char input[MENU_INPUT_SIZE];
    size_t length;

    if (!read_line(prompt, input, sizeof(input))) {
        return 0;
    }
    length = strlen(input);
    if (length >= destination_size) {
        (void)fputs("输入过长，操作已取消。\n", stdout);
        return 0;
    }
    memcpy(destination, input, length + 1);
    return 1;
}

static int ask_confirm(const char *prompt)
{
    char input[MENU_INPUT_SIZE];

    for (;;) {
        if (!read_line(prompt, input, sizeof(input))) {
            return 0;
        }
        trim_whitespace(input);
        if (strcmp(input, "y") == 0 || strcmp(input, "Y") == 0) {
            return 1;
        }
        if (strcmp(input, "n") == 0 || strcmp(input, "N") == 0) {
            return 0;
        }
        (void)fputs("请输入 y 或 n。\n", stdout);
    }
}

static void print_save_status(const Database *db, const char *players_path,
                              const char *games_path)
{
    StorageStatus status = storage_save(db, players_path, games_path);

    if (status == STORAGE_OK) {
        (void)fprintf(stdout, "保存成功：%s、%s\n", players_path, games_path);
    } else {
        (void)fprintf(stdout,
                      "保存失败：%s。内存中的修改尚未写入文件。\n",
                      storage_status_text(status));
    }
}

static void print_consistency(const Database *db)
{
    char detail[NOGO_REASON_SIZE];
    ManagerStatus status = manager_check_consistency(db, detail, sizeof(detail));

    if (status == MANAGER_OK) {
        (void)fputs("一致性检查通过：棋手与棋局关联有效，两张表按编号升序。\n",
                    stdout);
    } else {
        (void)fprintf(stdout, "一致性检查未通过：%s\n", detail);
    }
}

static void load_database(Database *db, const char *players_path,
                          const char *games_path)
{
    LoadSummary summary;
    StorageStatus status;

    status = storage_load(db, players_path, games_path, stderr, &summary);
    (void)fprintf(stdout,
                  "数据读入完成：棋手 %d 条（跳过 %d 条），棋局 %d 条（跳过 %d 条）。\n",
                  summary.player_loaded, summary.player_skipped,
                  summary.game_loaded, summary.game_skipped);
    if (status != STORAGE_OK) {
        (void)fprintf(stdout, "读入提示：%s。\n", storage_status_text(status));
    }
    print_consistency(db);
}

static void menu_list_players(Database *db)
{
    ui_print_players(stdout, db);
}

static void menu_list_games(Database *db)
{
    ui_print_games(stdout, db);
}

static void menu_find_player(Database *db)
{
    char player_id[NOGO_ID_SIZE];
    int index;

    if (!read_field("请输入棋手编号: ", player_id, sizeof(player_id))) {
        return;
    }
    index = manager_find_player_index(db, player_id);
    if (index < 0) {
        (void)fprintf(stdout, "未找到棋手：%s\n", player_id);
        return;
    }
    ui_print_player(stdout, &db->players[index]);
}

static void menu_find_game(Database *db)
{
    char game_id[NOGO_ID_SIZE];
    int index;

    if (!read_field("请输入棋局编号: ", game_id, sizeof(game_id))) {
        return;
    }
    index = manager_find_game_index(db, game_id);
    if (index < 0) {
        (void)fprintf(stdout, "未找到棋局：%s\n", game_id);
        return;
    }
    ui_print_game(stdout, &db->games[index]);
}

static void menu_add_player(Database *db, const char *players_path,
                            const char *games_path)
{
    Player player;
    char role_text[MENU_TEXT_SIZE];
    char reason[NOGO_REASON_SIZE];
    ManagerStatus status;

    memset(&player, 0, sizeof(player));
    if (!read_field("棋手编号（P001-P999）: ", player.id, sizeof(player.id)) ||
        !read_field("身份（职业/业余）: ", role_text, sizeof(role_text)) ||
        !read_field("姓名: ", player.name, sizeof(player.name)) ||
        !read_field("段位: ", player.rank, sizeof(player.rank)) ||
        !read_field("最高头衔: ", player.title, sizeof(player.title))) {
        return;
    }
    player.role = (PlayerRole)model_role_from_text(role_text);
    status = manager_add_player(db, &player, reason, sizeof(reason));
    if (status != MANAGER_OK) {
        (void)fprintf(stdout, "新增失败：%s\n", reason);
        return;
    }
    (void)fprintf(stdout, "新增棋手 %s 成功。\n", player.id);
    print_save_status(db, players_path, games_path);
}

static void menu_add_game(Database *db, const char *players_path,
                          const char *games_path)
{
    Game game;
    char start_text[NOGO_TIME_SIZE];
    char end_text[NOGO_TIME_SIZE];
    char result_text[MENU_TEXT_SIZE];
    char reason[NOGO_REASON_SIZE];
    ManagerStatus status;

    memset(&game, 0, sizeof(game));
    if (!read_field("棋局编号（G001-G999）: ", game.id, sizeof(game.id)) ||
        !read_field("棋手A编号（黑方先手）: ", game.player_a, sizeof(game.player_a)) ||
        !read_field("棋手B编号（白方后手）: ", game.player_b, sizeof(game.player_b)) ||
        !read_field("开始时间（YYYY/MM/DD/HH）: ", start_text, sizeof(start_text)) ||
        !read_field("结束时间（YYYY/MM/DD/HH 或 #）: ", end_text, sizeof(end_text)) ||
        !read_field("战况（0 进行中，1 棋手A胜，2 棋手B胜）: ",
                    result_text, sizeof(result_text))) {
        return;
    }
    (void)model_parse_datetime(start_text, &game.start);
    if (strcmp(end_text, "#") == 0) {
        game.has_end = 0;
    } else {
        game.has_end = 1;
        (void)model_parse_datetime(end_text, &game.end);
    }
    game.result = (GameResult)model_result_from_text(result_text);
    status = manager_add_game(db, &game, reason, sizeof(reason));
    if (status != MANAGER_OK) {
        (void)fprintf(stdout, "新增失败：%s\n", reason);
        return;
    }
    (void)fprintf(stdout, "新增棋局 %s 成功。\n", game.id);
    print_save_status(db, players_path, games_path);
}

static int ask_player_field(Player *updated)
{
    char text[MENU_TEXT_SIZE];
    char choice_text[16];
    int choice;

    (void)fputs("可修改字段：1 身份  2 姓名  3 段位  4 最高头衔  0 取消\n",
                stdout);
    if (!read_line("请选择字段: ", choice_text, sizeof(choice_text))) {
        return 0;
    }
    trim_whitespace(choice_text);
    if (!parse_int(choice_text, &choice) || choice == (int)MENU_EXIT) {
        return 0;
    }
    switch ((PlayerFieldChoice)choice) {
    case PLAYER_FIELD_ROLE:
        if (!read_field("新身份（职业/业余）: ", text, sizeof(text))) {
            return 0;
        }
        updated->role = (PlayerRole)model_role_from_text(text);
        return 1;
    case PLAYER_FIELD_NAME:
        return read_field("新姓名: ", updated->name, sizeof(updated->name));
    case PLAYER_FIELD_RANK:
        return read_field("新段位: ", updated->rank, sizeof(updated->rank));
    case PLAYER_FIELD_TITLE:
        return read_field("新最高头衔: ", updated->title,
                          sizeof(updated->title));
    default:
        (void)fputs("无效字段，已取消。\n", stdout);
        return 0;
    }
}

static void menu_update_player(Database *db, const char *players_path,
                               const char *games_path)
{
    char player_id[NOGO_ID_SIZE];
    char reason[NOGO_REASON_SIZE];
    Player updated;
    ManagerStatus status;
    int index;

    if (!read_field("请输入要修改的棋手编号: ", player_id, sizeof(player_id))) {
        return;
    }
    index = manager_find_player_index(db, player_id);
    if (index < 0) {
        (void)fprintf(stdout, "未找到棋手：%s\n", player_id);
        return;
    }
    updated = db->players[index];
    ui_print_player(stdout, &updated);
    if (!ask_confirm("确认修改该棋手？(y/n): ")) {
        (void)fputs("已取消修改。\n", stdout);
        return;
    }
    if (!ask_player_field(&updated)) {
        return;
    }
    status = manager_update_player(db, player_id, &updated, reason, sizeof(reason));
    if (status != MANAGER_OK) {
        (void)fprintf(stdout, "修改失败：%s\n", reason);
        return;
    }
    (void)fprintf(stdout, "棋手 %s 修改成功。\n", player_id);
    print_save_status(db, players_path, games_path);
}

static int change_result_and_end(Game *game)
{
    char result_text[MENU_TEXT_SIZE];
    char end_text[NOGO_TIME_SIZE];

    (void)fputs("修改战况或结束时间需同时设置这两个字段。\n", stdout);
    if (!read_field("新战况（0 进行中，1 棋手A胜，2 棋手B胜）: ",
                    result_text, sizeof(result_text)) ||
        !read_field("新结束时间（YYYY/MM/DD/HH 或 #）: ",
                    end_text, sizeof(end_text))) {
        return 0;
    }
    game->result = (GameResult)model_result_from_text(result_text);
    if (strcmp(end_text, "#") == 0) {
        game->has_end = 0;
    } else {
        game->has_end = 1;
        (void)model_parse_datetime(end_text, &game->end);
    }
    return 1;
}

static int change_game_field(Game *game)
{
    char choice_text[16];
    char start_text[NOGO_TIME_SIZE];
    int choice;

    (void)fputs("可修改字段：1 棋手A  2 棋手B  3 开始时间  "
                "4 结束时间  5 战况  0 取消\n", stdout);
    if (!read_line("请选择字段: ", choice_text, sizeof(choice_text))) {
        return 0;
    }
    trim_whitespace(choice_text);
    if (!parse_int(choice_text, &choice)) {
        return 0;
    }
    switch ((GameFieldChoice)choice) {
    case GAME_FIELD_A:
        return read_field("新棋手A编号: ", game->player_a,
                          sizeof(game->player_a));
    case GAME_FIELD_B:
        return read_field("新棋手B编号: ", game->player_b,
                          sizeof(game->player_b));
    case GAME_FIELD_START:
        if (!read_field("新开始时间（YYYY/MM/DD/HH）: ",
                        start_text, sizeof(start_text))) {
            return 0;
        }
        (void)model_parse_datetime(start_text, &game->start);
        return 1;
    case GAME_FIELD_END:
    case GAME_FIELD_RESULT:
        return change_result_and_end(game);
    default:
        (void)fputs("无效字段，已取消。\n", stdout);
        return 0;
    }
}

static void menu_update_game(Database *db, const char *players_path,
                             const char *games_path)
{
    char game_id[NOGO_ID_SIZE];
    char reason[NOGO_REASON_SIZE];
    Game updated;
    ManagerStatus status;
    int index;

    if (!read_field("请输入要修改的棋局编号: ", game_id, sizeof(game_id))) {
        return;
    }
    index = manager_find_game_index(db, game_id);
    if (index < 0) {
        (void)fprintf(stdout, "未找到棋局：%s\n", game_id);
        return;
    }
    updated = db->games[index];
    ui_print_game(stdout, &updated);
    if (!ask_confirm("确认修改该棋局？(y/n): ")) {
        (void)fputs("已取消修改。\n", stdout);
        return;
    }
    if (!change_game_field(&updated)) {
        return;
    }
    status = manager_update_game(db, game_id, &updated, reason, sizeof(reason));
    if (status != MANAGER_OK) {
        (void)fprintf(stdout, "修改失败：%s\n", reason);
        return;
    }
    (void)fprintf(stdout, "棋局 %s 修改成功。\n", game_id);
    print_save_status(db, players_path, games_path);
}

static void menu_delete_player(Database *db, const char *players_path,
                               const char *games_path)
{
    char player_id[NOGO_ID_SIZE];
    char reason[NOGO_REASON_SIZE];
    GameRefList refs;
    ManagerStatus status;
    int index;

    if (!read_field("请输入要删除的棋手编号: ", player_id, sizeof(player_id))) {
        return;
    }
    index = manager_find_player_index(db, player_id);
    if (index < 0) {
        (void)fprintf(stdout, "未找到棋手：%s\n", player_id);
        return;
    }
    ui_print_player(stdout, &db->players[index]);
    if (!ask_confirm("确认删除该棋手？(y/n): ")) {
        (void)fputs("已取消删除。\n", stdout);
        return;
    }
    memset(&refs, 0, sizeof(refs));
    status = manager_delete_player(db, player_id, &refs,
                                   reason, sizeof(reason));
    if (status == MANAGER_ERR_REFERENCED) {
        (void)fputs("删除被拒绝：该棋手仍被棋局引用。\n", stdout);
        ui_print_game_refs(stdout, &refs);
        (void)fputs("两张表及文件中的记录均保持不变。\n", stdout);
        return;
    }
    if (status != MANAGER_OK) {
        (void)fprintf(stdout, "删除失败：%s\n", reason);
        return;
    }
    (void)fprintf(stdout, "棋手 %s 已删除。\n", player_id);
    print_save_status(db, players_path, games_path);
}

static void menu_delete_game(Database *db, const char *players_path,
                             const char *games_path)
{
    char game_id[NOGO_ID_SIZE];
    char reason[NOGO_REASON_SIZE];
    ManagerStatus status;
    int index;

    if (!read_field("请输入要删除的棋局编号: ", game_id, sizeof(game_id))) {
        return;
    }
    index = manager_find_game_index(db, game_id);
    if (index < 0) {
        (void)fprintf(stdout, "未找到棋局：%s\n", game_id);
        return;
    }
    ui_print_game(stdout, &db->games[index]);
    if (!ask_confirm("确认删除该棋局？(y/n): ")) {
        (void)fputs("已取消删除。\n", stdout);
        return;
    }
    status = manager_delete_game(db, game_id, reason, sizeof(reason));
    if (status != MANAGER_OK) {
        (void)fprintf(stdout, "删除失败：%s\n", reason);
        return;
    }
    (void)fprintf(stdout, "棋局 %s 已删除。\n", game_id);
    print_save_status(db, players_path, games_path);
}

static void menu_query_role(Database *db)
{
    char role_text[MENU_TEXT_SIZE];
    int indices[NOGO_PLAYER_MAX];
    int count;
    int role;

    if (!read_field("请输入身份（职业/业余）: ", role_text, sizeof(role_text))) {
        return;
    }
    role = model_role_from_text(role_text);
    if (role == PLAYER_ROLE_INVALID) {
        (void)fputs("身份只能为“职业”或“业余”。\n", stdout);
        return;
    }
    count = manager_find_players_by_role(db, (PlayerRole)role, indices,
                                         NOGO_PLAYER_MAX);
    if (count < 0) {
        (void)fputs("查询失败：查询参数错误或结果空间不足。\n", stdout);
        return;
    }
    ui_print_players_order(stdout, db, indices, count);
}

static void menu_query_name(Database *db)
{
    char name[NOGO_NAME_SIZE];
    int indices[NOGO_PLAYER_MAX];
    int count;

    if (!read_field("请输入要精确查询的姓名: ", name, sizeof(name))) {
        return;
    }
    if (name[0] == '\0') {
        (void)fputs("姓名不能为空。\n", stdout);
        return;
    }
    count = manager_find_players_by_name(db, name, indices, NOGO_PLAYER_MAX);
    if (count < 0) {
        (void)fputs("查询失败：查询参数错误或结果空间不足。\n", stdout);
        return;
    }
    ui_print_players_order(stdout, db, indices, count);
}

static void menu_report_player(Database *db)
{
    char player_id[NOGO_ID_SIZE];
    PlayerGameReport report;
    ManagerStatus status;

    if (!read_field("请输入棋手编号: ", player_id, sizeof(player_id))) {
        return;
    }
    status = manager_report_player_games(db, player_id, &report);
    if (status != MANAGER_OK) {
        if (status == MANAGER_ERR_NOT_FOUND) {
            (void)fprintf(stdout, "未找到棋手：%s\n", player_id);
        } else {
            (void)fputs("统计失败。\n", stdout);
        }
        return;
    }
    ui_print_player_stats(stdout, player_id, &report);
    if (report.total == 0) {
        (void)fputs("该棋手暂无参赛记录。\n", stdout);
        return;
    }
    ui_print_games_order(stdout, db, report.indices, report.total);
}

static void menu_sort_by_start(Database *db)
{
    int indices[NOGO_GAME_MAX];
    int count;

    count = manager_list_games_by_start(db, indices, NOGO_GAME_MAX);
    if (count < 0) {
        (void)fputs("排序失败：索引参数错误或结果空间不足。\n", stdout);
        return;
    }
    (void)fputs("按开始时间升序（相同时间按棋局编号升序）输出；"
                "主表仍按棋局编号升序。\n", stdout);
    if (db->game_count == 0) {
        (void)fputs("棋局表为空。\n", stdout);
        return;
    }
    ui_print_games_order(stdout, db, indices, count);
}

static void menu_consistency(Database *db)
{
    print_consistency(db);
}

static void print_menu(void)
{
    (void)fputs("\n===== 不围棋（NoGo）棋手与棋局管理系统 =====\n"
                " 1. 浏览全部棋手\n"
                " 2. 浏览全部棋局\n"
                " 3. 按编号查找棋手（折半查找）\n"
                " 4. 按编号查找棋局（折半查找）\n"
                " 5. 新增棋手\n"
                " 6. 新增棋局\n"
                " 7. 修改棋手\n"
                " 8. 修改棋局\n"
                " 9. 删除棋手\n"
                "10. 删除棋局\n"
                "11. 按身份查询棋手\n"
                "12. 按姓名查询棋手\n"
                "13. 查询棋手参赛统计\n"
                "14. 按开始时间排序输出棋局\n"
                "15. 手动保存\n"
                "16. 检查棋手与棋局关联一致性\n"
                "17. 重新从文件加载\n"
                " 0. 退出\n", stdout);
}

static void run_choice(Database *db, MenuChoice choice,
                       const char *players_path, const char *games_path)
{
    switch (choice) {
    case MENU_LIST_PLAYERS:
        menu_list_players(db);
        break;
    case MENU_LIST_GAMES:
        menu_list_games(db);
        break;
    case MENU_FIND_PLAYER:
        menu_find_player(db);
        break;
    case MENU_FIND_GAME:
        menu_find_game(db);
        break;
    case MENU_ADD_PLAYER:
        menu_add_player(db, players_path, games_path);
        break;
    case MENU_ADD_GAME:
        menu_add_game(db, players_path, games_path);
        break;
    case MENU_UPDATE_PLAYER:
        menu_update_player(db, players_path, games_path);
        break;
    case MENU_UPDATE_GAME:
        menu_update_game(db, players_path, games_path);
        break;
    case MENU_DELETE_PLAYER:
        menu_delete_player(db, players_path, games_path);
        break;
    case MENU_DELETE_GAME:
        menu_delete_game(db, players_path, games_path);
        break;
    case MENU_QUERY_ROLE:
        menu_query_role(db);
        break;
    case MENU_QUERY_NAME:
        menu_query_name(db);
        break;
    case MENU_REPORT_PLAYER:
        menu_report_player(db);
        break;
    case MENU_SORT_BY_START:
        menu_sort_by_start(db);
        break;
    case MENU_SAVE:
        print_save_status(db, players_path, games_path);
        break;
    case MENU_CHECK_CONSISTENCY:
        menu_consistency(db);
        break;
    case MENU_RELOAD:
        load_database(db, players_path, games_path);
        break;
    default:
        break;
    }
}

static void menu_loop(Database *db, const char *players_path,
                      const char *games_path)
{
    char input[MENU_INPUT_SIZE];

    for (;;) {
        int option;

        print_menu();
        if (!read_line("请选择: ", input, sizeof(input))) {
            (void)fputs("\n", stdout);
            break;
        }
        trim_whitespace(input);
        if (!parse_int(input, &option)) {
            (void)fputs("无效选项，请输入 0-17。\n", stdout);
            continue;
        }
        if (option == (int)MENU_EXIT) {
            break;
        }
        if (option < (int)MENU_LIST_PLAYERS || option > (int)MENU_RELOAD) {
            (void)fputs("无效选项，请输入 0-17。\n", stdout);
            continue;
        }
        run_choice(db, (MenuChoice)option, players_path, games_path);
    }
}

int main(int argc, char **argv)
{
    const char *players_path = "players.txt";
    const char *games_path = "games.txt";
    Database *db;

    if (argc != 1 && argc != 3) {
        (void)fprintf(stderr, "用法: %s [players.txt games.txt]\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (argc == 3) {
        players_path = argv[1];
        games_path = argv[2];
    }
    db = (Database *)malloc(sizeof(*db));
    if (db == NULL) {
        (void)fputs("内存不足，无法启动程序。\n", stderr);
        return EXIT_FAILURE;
    }
    ui_enable_utf8_console();
    (void)fprintf(stdout, "数据文件：%s（棋手）、%s（棋局）\n",
                  players_path, games_path);
    load_database(db, players_path, games_path);
    menu_loop(db, players_path, games_path);
    free(db);
    return EXIT_SUCCESS;
}
