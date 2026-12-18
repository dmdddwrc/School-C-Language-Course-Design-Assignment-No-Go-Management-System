#include "index.h"

#include <string.h>

typedef enum {
    INDEX_START = 0,
    INDEX_PLAYER_A,
    INDEX_PLAYER_B,
    INDEX_PLAYER_A_RESULT
} IndexKind;

void game_index_init(GameIndex *index)
{
    if (index == NULL) {
        return;
    }
    index->count = 0;
    index->dirty = NOGO_INDEX_DIRTY;
}

void game_index_mark_dirty(GameIndex *index)
{
    if (index != NULL) {
        index->dirty = NOGO_INDEX_DIRTY;
    }
}

int game_index_is_dirty(const GameIndex *index)
{
    return index != NULL && index->dirty == NOGO_INDEX_DIRTY;
}

int game_index_get_count(const GameIndex *index)
{
    return index != NULL ? index->count : 0;
}

static int compare_start(const Game *left, const Game *right)
{
    int order = model_compare_datetime(&left->start, &right->start);

    if (order != 0) {
        return order;
    }
    return strcmp(left->id, right->id);
}

static int compare_player(const char *left_id, const char *right_id,
                          const Game *left, const Game *right)
{
    int order = strcmp(left_id, right_id);

    if (order != 0) {
        return order;
    }
    return strcmp(left->id, right->id);
}

static int compare_player_a_result(const Game *left, const Game *right)
{
    int order = strcmp(left->player_a, right->player_a);

    if (order != 0) {
        return order;
    }
    if (left->result != right->result) {
        return (int)left->result < (int)right->result ? -1 : 1;
    }
    return strcmp(left->id, right->id);
}

static int index_compare(IndexKind kind, const Game *left, const Game *right)
{
    switch (kind) {
    case INDEX_START:
        return compare_start(left, right);
    case INDEX_PLAYER_A:
        return compare_player(left->player_a, right->player_a, left, right);
    case INDEX_PLAYER_B:
        return compare_player(left->player_b, right->player_b, left, right);
    case INDEX_PLAYER_A_RESULT:
        return compare_player_a_result(left, right);
    default:
        return 0;
    }
}

static void sort_order(int *order, int count, const Game *games, IndexKind kind)
{
    int i;

    for (i = 1; i < count; ++i) {
        int value = order[i];
        int j = i;

        while (j > 0 &&
               index_compare(kind, &games[order[j - 1]], &games[value]) > 0) {
            order[j] = order[j - 1];
            --j;
        }
        order[j] = value;
    }
}

int game_index_ensure(GameIndex *index, const Game *games, int game_count)
{
    int i;

    if (index == NULL || (games == NULL && game_count > 0) ||
        game_count < 0 || game_count > NOGO_GAME_MAX) {
        return -1;
    }
    if (index->count != game_count) {
        index->dirty = NOGO_INDEX_DIRTY;
    }
    if (index->dirty == NOGO_INDEX_CLEAN) {
        return 0;
    }
    for (i = 0; i < game_count; ++i) {
        index->by_start[i] = i;
        index->by_player_a[i] = i;
        index->by_player_b[i] = i;
        index->by_player_a_result[i] = i;
    }
    sort_order(index->by_start, game_count, games, INDEX_START);
    sort_order(index->by_player_a, game_count, games, INDEX_PLAYER_A);
    sort_order(index->by_player_b, game_count, games, INDEX_PLAYER_B);
    sort_order(index->by_player_a_result, game_count, games,
               INDEX_PLAYER_A_RESULT);
    index->count = game_count;
    index->dirty = NOGO_INDEX_CLEAN;
    return 0;
}

static int lower_bound_player(const int *order, const Game *games, int count,
                              int use_player_a, const char *player_id)
{
    int low = 0;
    int high = count;

    while (low < high) {
        int mid = low + (high - low) / 2;
        const Game *game = &games[order[mid]];
        const char *current = use_player_a ? game->player_a : game->player_b;

        if (strcmp(current, player_id) < 0) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return low;
}

static int upper_bound_player(const int *order, const Game *games, int count,
                              int use_player_a, const char *player_id)
{
    int low = 0;
    int high = count;

    while (low < high) {
        int mid = low + (high - low) / 2;
        const Game *game = &games[order[mid]];
        const char *current = use_player_a ? game->player_a : game->player_b;

        if (strcmp(current, player_id) <= 0) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return low;
}

static int copy_range(const int *order, int begin, int end, int *out, int capacity)
{
    int i;
    int count = end - begin;

    if (count > capacity) {
        return -1;
    }
    for (i = 0; i < count; ++i) {
        out[i] = order[begin + i];
    }
    return count;
}

int game_index_list_by_start(GameIndex *index, const Game *games, int game_count,
                             int *out, int capacity)
{
    if (index == NULL || capacity < 0 || (out == NULL && capacity > 0)) {
        return -1;
    }
    if (game_index_ensure(index, games, game_count) != 0) {
        return -1;
    }
    return copy_range(index->by_start, 0, index->count, out, capacity);
}

int game_index_find_by_a(GameIndex *index, const Game *games, int game_count,
                         const char *player_id, int *out, int capacity)
{
    int begin;
    int end;

    if (index == NULL || games == NULL || player_id == NULL ||
        capacity < 0 || (out == NULL && capacity > 0)) {
        return -1;
    }
    if (game_index_ensure(index, games, game_count) != 0) {
        return -1;
    }
    begin = lower_bound_player(index->by_player_a, games, game_count, 1, player_id);
    end = upper_bound_player(index->by_player_a, games, game_count, 1, player_id);
    return copy_range(index->by_player_a, begin, end, out, capacity);
}

int game_index_find_by_b(GameIndex *index, const Game *games, int game_count,
                         const char *player_id, int *out, int capacity)
{
    int begin;
    int end;

    if (index == NULL || games == NULL || player_id == NULL ||
        capacity < 0 || (out == NULL && capacity > 0)) {
        return -1;
    }
    if (game_index_ensure(index, games, game_count) != 0) {
        return -1;
    }
    begin = lower_bound_player(index->by_player_b, games, game_count, 0, player_id);
    end = upper_bound_player(index->by_player_b, games, game_count, 0, player_id);
    return copy_range(index->by_player_b, begin, end, out, capacity);
}

static int lower_bound_a_result(const int *order, const Game *games, int count,
                                const char *player_id, GameResult result)
{
    int low = 0;
    int high = count;

    while (low < high) {
        int mid = low + (high - low) / 2;
        const Game *game = &games[order[mid]];
        int order_a = strcmp(game->player_a, player_id);

        if (order_a < 0 ||
            (order_a == 0 && (int)game->result < (int)result)) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return low;
}

static int upper_bound_a_result(const int *order, const Game *games, int count,
                                const char *player_id, GameResult result)
{
    int low = 0;
    int high = count;

    while (low < high) {
        int mid = low + (high - low) / 2;
        const Game *game = &games[order[mid]];
        int order_a = strcmp(game->player_a, player_id);

        if (order_a < 0 ||
            (order_a == 0 && (int)game->result <= (int)result)) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return low;
}

int game_index_find_by_a_result(GameIndex *index, const Game *games, int game_count,
                                const char *player_id, GameResult result,
                                int *out, int capacity)
{
    int begin;
    int end;

    if (index == NULL || games == NULL || player_id == NULL ||
        capacity < 0 || (out == NULL && capacity > 0)) {
        return -1;
    }
    if (game_index_ensure(index, games, game_count) != 0) {
        return -1;
    }
    begin = lower_bound_a_result(index->by_player_a_result, games,
                                 game_count, player_id, result);
    end = upper_bound_a_result(index->by_player_a_result, games,
                               game_count, player_id, result);
    return copy_range(index->by_player_a_result, begin, end, out, capacity);
}
