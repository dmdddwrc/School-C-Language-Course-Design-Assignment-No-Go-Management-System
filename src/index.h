#ifndef NOGO_INDEX_H
#define NOGO_INDEX_H

#include "model.h"

/*
 * 棋局多字段索引。
 *
 * 索引数组保存的是主表下标，容量与主表一致。记录的增删改由 manager 模块
 * 负责将 dirty 置位；查询函数通过 game_index_ensure 在首次需要时重建并排序，
 * 之后使用折半查找定位等值区间。
 */
void game_index_init(GameIndex *index);
void game_index_mark_dirty(GameIndex *index);
int game_index_is_dirty(const GameIndex *index);
int game_index_get_count(const GameIndex *index);
int game_index_ensure(GameIndex *index, const Game *games, int game_count);

/* 输出开始时间升序（相同开始时间按棋局编号升序）的棋局下标。 */
int game_index_list_by_start(GameIndex *index, const Game *games, int game_count,
                             int *out, int capacity);
int game_index_find_by_a(GameIndex *index, const Game *games, int game_count,
                         const char *player_id, int *out, int capacity);
int game_index_find_by_b(GameIndex *index, const Game *games, int game_count,
                         const char *player_id, int *out, int capacity);
int game_index_find_by_a_result(GameIndex *index, const Game *games, int game_count,
                                const char *player_id, GameResult result,
                                int *out, int capacity);

#endif
