#ifndef NOGO_STORAGE_H
#define NOGO_STORAGE_H

#include <stdio.h>

#include "model.h"

typedef enum {
    STORAGE_OK = 0,
    STORAGE_ERR_NULL,
    STORAGE_ERR_OPEN_PLAYERS,
    STORAGE_ERR_OPEN_GAMES,
    STORAGE_ERR_READ_PLAYERS,
    STORAGE_ERR_READ_GAMES,
    STORAGE_ERR_WRITE_PLAYERS,
    STORAGE_ERR_WRITE_GAMES
} StorageStatus;

typedef struct {
    int player_loaded;
    int player_skipped;
    int game_loaded;
    int game_skipped;
} LoadSummary;

/*
 * 从 players_path 读取棋手，再从 games_path 读取棋局。
 *
 * - 进入函数时先 manager_init(db)，读入过程只修改内存，不写任何文件。
 * - 非法记录逐条报告到 report（可为 NULL），报告格式为“文件:行号: 原因”，
 *   然后跳过并继续；合法记录按 manager 规则插入并按编号升序保存。
 * - 文件打开失败时仍继续尝试另一个文件，但棋局引用的棋手将不存在，
 *   因而会被当作非法棋局跳过。
 * - summary 可为 NULL。
 */
StorageStatus storage_load(Database *db, const char *players_path,
                           const char *games_path, FILE *report,
                           LoadSummary *summary);

/* 先写棋手文件，再写棋局文件；任一写入失败时返回对应状态码。 */
StorageStatus storage_save(const Database *db, const char *players_path,
                           const char *games_path);

const char *storage_status_text(StorageStatus status);

#endif
