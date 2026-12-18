#ifndef NOGO_UI_H
#define NOGO_UI_H

#include <stdio.h>

#include "manager.h"
#include "model.h"

/*
 * 界面显示层：只负责终端输出，输出目标用 FILE * 参数传入，
 * 因此测试可以把结果显示到临时文件或标准输出。
 */

/* 在 Windows 控制台把输入、输出代码页设为 UTF-8；其他平台为空操作。 */
void ui_enable_utf8_console(void);

/* 返回 UTF-8 字符串在等宽终端中的显示宽度（中文等全角字符按 2 列计）。 */
int ui_display_width(const char *text);

/* 输出 text，并在右侧补空格到指定显示宽度；超宽时不截断。 */
void ui_print_padded(FILE *out, const char *text, int width);

void ui_print_players(FILE *out, const Database *db);
void ui_print_players_order(FILE *out, const Database *db,
                            const int *indices, int count);
void ui_print_player(FILE *out, const Player *player);

void ui_print_games(FILE *out, const Database *db);
void ui_print_games_order(FILE *out, const Database *db,
                          const int *indices, int count);
void ui_print_game(FILE *out, const Game *game);

void ui_print_game_refs(FILE *out, const GameRefList *refs);
void ui_print_player_stats(FILE *out, const char *player_id,
                           const PlayerGameReport *report);

#endif
