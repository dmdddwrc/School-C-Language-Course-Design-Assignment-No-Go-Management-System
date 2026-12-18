#ifndef NOGO_MANAGER_H
#define NOGO_MANAGER_H

#include "model.h"

typedef enum {
    MANAGER_OK = 0,
    MANAGER_ERR_NULL,
    MANAGER_ERR_INVALID_FIELD,
    MANAGER_ERR_INVALID_REFERENCE,
    MANAGER_ERR_DUPLICATE_ID,
    MANAGER_ERR_NOT_FOUND,
    MANAGER_ERR_FULL,
    MANAGER_ERR_REFERENCED,
    MANAGER_ERR_ID_IMMUTABLE,
    MANAGER_ERR_INCONSISTENT,
    MANAGER_ERR_INTERNAL
} ManagerStatus;

typedef struct {
    int count;
    char ids[NOGO_GAME_MAX][NOGO_ID_SIZE];
} GameRefList;

typedef struct {
    int total;
    int wins;
    int ongoing;
    int indices[NOGO_GAME_MAX];
} PlayerGameReport;

/*
 * 数据库初始化与查找。find_* 均假定主表按编号升序，使用折半查找。
 * 返回值是主表下标，找不到返回 -1。
 */
void manager_init(Database *db);
int manager_find_player_index(const Database *db, const char *player_id);
int manager_find_game_index(const Database *db, const char *game_id);

/*
 * 新增、修改、删除。核心函数返回明确状态码；reason 用于给菜单和文件读取
 * 提供可读原因。修改接口显式检查编号不可变，即使菜单从不提供编号输入。
 */
ManagerStatus manager_add_player(Database *db, const Player *player,
                                 char *reason, size_t reason_size);
ManagerStatus manager_update_player(Database *db, const char *player_id,
                                    const Player *updated,
                                    char *reason, size_t reason_size);
ManagerStatus manager_delete_player(Database *db, const char *player_id,
                                    GameRefList *refs,
                                    char *reason, size_t reason_size);

ManagerStatus manager_add_game(Database *db, const Game *game,
                               char *reason, size_t reason_size);
ManagerStatus manager_update_game(Database *db, const char *game_id,
                                  const Game *updated,
                                  char *reason, size_t reason_size);
ManagerStatus manager_delete_game(Database *db, const char *game_id,
                                  char *reason, size_t reason_size);

/*
 * 查询接口。返回匹配条数，参数错误或调用方容量不足时返回 -1。
 */
int manager_find_players_by_role(const Database *db, PlayerRole role,
                                 int *indices, int capacity);
int manager_find_players_by_name(const Database *db, const char *name,
                                 int *indices, int capacity);

/*
 * 以下两个查询会惰性重建索引，因此接收非 const 数据库指针。主表顺序不变。
 */
int manager_list_games_by_start(Database *db, int *indices, int capacity);
ManagerStatus manager_report_player_games(Database *db, const char *player_id,
                                          PlayerGameReport *report);

/* 检查两张表的字段、排序、编号唯一性以及棋局对棋手的引用有效性。 */
ManagerStatus manager_check_consistency(const Database *db,
                                        char *detail, size_t detail_size);

#endif
