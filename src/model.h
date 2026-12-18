#ifndef NOGO_MODEL_H
#define NOGO_MODEL_H

#include <stddef.h>

/*
 * 不围棋（NoGo）棋手与棋局管理系统 —— 数据模型与公共常量。
 *
 * 数据全部使用固定容量的结构体数组保存，容量与编号上限一致（999）。
 * 编号均为“前缀 + 三位数字”，因此字符串比较顺序与编号数值顺序一致。
 */

#define NOGO_PLAYER_MAX        999
#define NOGO_GAME_MAX          999
#define NOGO_ID_MAX_NUMBER     999
#define NOGO_ID_SIZE           5   /* 如 P001 或 G001，含结尾 '\0' */
#define NOGO_NAME_SIZE         64
#define NOGO_RANK_SIZE         32
#define NOGO_TITLE_SIZE        32
#define NOGO_TIME_SIZE         14  /* YYYY/MM/DD/HH 共 13 个字符，另含 '\0' */
#define NOGO_LINE_SIZE         512
#define NOGO_REASON_SIZE       256
#define NOGO_PLAYER_FIELDS     5
#define NOGO_GAME_FIELDS       6
#define NOGO_INDEX_CLEAN       0
#define NOGO_INDEX_DIRTY       1

typedef enum {
    PLAYER_ROLE_PRO = 0,
    PLAYER_ROLE_AMATEUR = 1,
    PLAYER_ROLE_INVALID = -1
} PlayerRole;

typedef enum {
    GAME_RESULT_ONGOING = 0,
    GAME_RESULT_A_WIN = 1,
    GAME_RESULT_B_WIN = 2,
    GAME_RESULT_INVALID = -1
} GameResult;

typedef struct {
    int year;
    int month;
    int day;
    int hour;
} DateTime;

typedef struct {
    char id[NOGO_ID_SIZE];
    PlayerRole role;
    char name[NOGO_NAME_SIZE];
    char rank[NOGO_RANK_SIZE];
    char title[NOGO_TITLE_SIZE];
} Player;

typedef struct {
    char id[NOGO_ID_SIZE];
    char player_a[NOGO_ID_SIZE];
    char player_b[NOGO_ID_SIZE];
    DateTime start;
    int has_end;                  /* 0 表示结束时间写成 #，1 表示有结束时间 */
    DateTime end;
    GameResult result;
} Game;

/*
 * 棋局多字段索引。数组是主表下标的副本，不复制棋局数据。
 * by_player_a_result 是按（棋手A编号，战况）排序的复合索引。
 */
typedef struct {
    int by_start[NOGO_GAME_MAX];
    int by_player_a[NOGO_GAME_MAX];
    int by_player_b[NOGO_GAME_MAX];
    int by_player_a_result[NOGO_GAME_MAX];
    int count;
    int dirty;
} GameIndex;

typedef struct {
    Player players[NOGO_PLAYER_MAX];
    int player_count;
    Game games[NOGO_GAME_MAX];
    int game_count;
    GameIndex index;
} Database;

/* 编号、枚举、时间与整条记录的纯校验，不访问文件也不访问数据库。 */
int model_player_id_valid(const char *id);
int model_game_id_valid(const char *id);
int model_role_from_text(const char *text);
const char *model_role_text(PlayerRole role);
int model_result_from_text(const char *text);
const char *model_result_text(GameResult result);
int model_parse_datetime(const char *text, DateTime *out);
int model_validate_datetime(const DateTime *dt);
int model_compare_datetime(const DateTime *a, const DateTime *b);
void model_format_datetime(const DateTime *dt, char *buffer, size_t buffer_size);

int model_validate_player(const Player *player, char *reason, size_t reason_size);
int model_validate_game_record(const Game *game, char *reason, size_t reason_size);

#endif
