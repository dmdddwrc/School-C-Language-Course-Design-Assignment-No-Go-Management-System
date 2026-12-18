/*
 * 不围棋管理系统 —— 可选的 Windows 图形界面（Win32，纯 C）。
 *
 * 界面只负责输入、显示和把用户操作转交给 manager/storage；校验、增删改、
 * 查询和索引重建全部复用公共业务模块，不在界面层重复实现规则。
 * 界面故意保持简单：系统默认颜色、无图标、无自绘控件，只使用标准控件。
 * 所有状态都放在 App/Page 结构体中，通过指针传递，不使用全局变量。
 */

#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <commctrl.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "manager.h"
#include "model.h"
#include "storage.h"

#define DATA_PLAYERS_FILE "players.txt"
#define DATA_GAMES_FILE   "games.txt"

#define GUI_CLIENT_WIDTH   960
#define GUI_CLIENT_HEIGHT  654
#define GUI_PAGE_Y         36
#define GUI_PAGE_WIDTH     960
#define GUI_PAGE_HEIGHT    584
#define GUI_STATUS_Y       624
#define GUI_STATUS_HEIGHT  24

#define GUI_REPORT_WIDTH   720
#define GUI_REPORT_HEIGHT  470

#define GUI_MAIN_TITLE     L"不围棋（NoGo）棋手与棋局管理系统"
#define GUI_MAIN_CLASS     L"NoGoMainWindow"
#define GUI_PAGE_CLASS     L"NoGoPageWindow"
#define GUI_REPORT_CLASS   L"NoGoReportWindow"

#define GUI_INDEX_CAPACITY NOGO_GAME_MAX

#define PAGE_PLAYERS 0
#define PAGE_GAMES   1

#define FORM_ADD   0
#define FORM_EDIT  1

#define FILTER_ALL  0
#define FILTER_ID   1
#define FILTER_NAME 2
#define FILTER_ROLE 3

/* 查询、表单字段和按钮的控件编号。两个页面是独立窗口，编号可以复用。 */
enum {
    IDC_LIST = 3200,
    IDC_SEARCH,
    IDC_FIELD0 = 3210,
    IDC_FIELD1,
    IDC_FIELD2,
    IDC_FIELD3,
    IDC_FIELD4,
    IDC_FIELD5,
    IDC_BTN_NEW = 3220,
    IDC_BTN_EDIT,
    IDC_BTN_SAVE,
    IDC_BTN_DELETE,
    IDC_BTN_STATS,
    IDC_BTN_FIND_ID,
    IDC_BTN_FIND_NAME,
    IDC_BTN_FIND_ROLE,
    IDC_BTN_SHOW_ALL,
    IDC_CHK_SORT_START,
    IDC_REPORT_EDIT = 3230
};

enum {
    ID_VIEW_PLAYERS = 3001,
    ID_VIEW_GAMES,
    IDM_RELOAD = 3010,
    IDM_SAVE,
    IDM_CHECK,
    IDM_EXIT,
    IDM_ABOUT
};

typedef struct App App;

typedef struct Page {
    App *app;
    HWND hwnd;
    HWND list;
    HWND search;
    HWND fields[6];
    HWND sort_check;
    int kind;
    int form_mode;
    char edit_key[NOGO_ID_SIZE];
    int filter_mode;
    char filter_text[NOGO_NAME_SIZE];
    int sort_by_start;
} Page;

struct App {
    HINSTANCE instance;
    HWND main;
    HWND status;
    HWND view_players;
    HWND view_games;
    Page pages[2];
    Database db;
};

/* ------------------------------------------------------------------------- */
/* 文本转换与基础窗口辅助                                                     */
/* ------------------------------------------------------------------------- */

static int utf8_to_wide(const char *src, wchar_t *dst, int dst_count)
{
    int written;

    if (src == NULL || dst == NULL || dst_count <= 0) {
        return 0;
    }
    written = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, src, -1,
                                  dst, dst_count);
    return written > 0;
}

static wchar_t *wide_alloc_from_utf8(const char *text)
{
    wchar_t *wide;
    int count;

    if (text == NULL) {
        return NULL;
    }
    count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1,
                                NULL, 0);
    if (count <= 0) {
        return NULL;
    }
    wide = (wchar_t *)malloc((size_t)count * sizeof(wchar_t));
    if (wide == NULL) {
        return NULL;
    }
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1,
                            wide, count) == 0) {
        free(wide);
        return NULL;
    }
    return wide;
}

static int wide_to_utf8(const wchar_t *src, char *dst, int dst_count)
{
    int written;

    if (src == NULL || dst == NULL || dst_count <= 0) {
        return 0;
    }
    written = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, src, -1,
                                  dst, dst_count, NULL, NULL);
    return written > 0;
}

static void cell_from_utf8(wchar_t *dst, int dst_count, const char *text)
{
    if (!utf8_to_wide(text, dst, dst_count)) {
        dst[0] = L'\0';
    }
}

static void set_edit_utf8(HWND edit, const char *text)
{
    wchar_t wbuf[NOGO_LINE_SIZE];

    if (edit == NULL) {
        return;
    }
    if (!utf8_to_wide(text, wbuf, (int)(sizeof(wbuf) / sizeof(wbuf[0])))) {
        wbuf[0] = L'\0';
    }
    SetWindowTextW(edit, wbuf);
}

static int read_edit_utf8(HWND edit, char *out, int out_size)
{
    wchar_t wbuf[NOGO_LINE_SIZE];
    int length;

    if (edit == NULL || out == NULL || out_size <= 0) {
        return 0;
    }
    length = GetWindowTextLengthW(edit);
    if (length < 0 || length >= (int)(sizeof(wbuf) / sizeof(wbuf[0]))) {
        return 0;
    }
    if (GetWindowTextW(edit, wbuf, (int)(sizeof(wbuf) / sizeof(wbuf[0]))) !=
        length) {
        return 0;
    }
    return wide_to_utf8(wbuf, out, out_size);
}

static HWND make_control(HWND parent, const wchar_t *class_name,
                         const wchar_t *text, DWORD style, DWORD ex_style,
                         int x, int y, int width, int height, int id,
                         HINSTANCE instance)
{
    HWND control;

    control = CreateWindowExW(ex_style, class_name, text,
                              WS_CHILD | WS_VISIBLE | style, x, y, width,
                              height, parent, (HMENU)(INT_PTR)id, instance,
                              NULL);
    if (control != NULL) {
        SendMessageW(control, WM_SETFONT,
                     (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
    }
    return control;
}

static HWND make_label(HWND parent, const wchar_t *text, int x, int y,
                       int width, HINSTANCE instance)
{
    return make_control(parent, L"STATIC", text, 0, 0, x, y, width, 20,
                        0, instance);
}

static HWND make_button(HWND parent, const wchar_t *text, int x, int y,
                        int width, int id, HINSTANCE instance)
{
    return make_control(parent, L"BUTTON", text,
                        WS_TABSTOP | BS_PUSHBUTTON, 0, x, y, width, 26, id,
                        instance);
}

static HWND make_edit(HWND parent, int x, int y, int width, int id,
                      int limit, HINSTANCE instance)
{
    HWND edit;

    edit = make_control(parent, L"EDIT", L"",
                        WS_TABSTOP | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE,
                        x, y, width, 24, id, instance);
    if (edit != NULL && limit > 0) {
        SendMessageW(edit, EM_SETLIMITTEXT, (WPARAM)limit, 0);
    }
    return edit;
}

static void add_column(HWND list, int index, const wchar_t *text, int width)
{
    LVCOLUMNW column;

    ZeroMemory(&column, sizeof(column));
    column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
    column.pszText = (LPWSTR)text;
    column.cx = width;
    column.iSubItem = index;
    SendMessageW(list, LVM_INSERTCOLUMNW, (WPARAM)index, (LPARAM)&column);
}

static void add_list_row(HWND list, int row, int parameter,
                         const wchar_t *const cells[], int columns)
{
    LVITEMW item;
    int column;

    ZeroMemory(&item, sizeof(item));
    item.mask = LVIF_TEXT | LVIF_PARAM;
    item.iItem = row;
    item.pszText = (LPWSTR)cells[0];
    item.lParam = (LPARAM)parameter;
    SendMessageW(list, LVM_INSERTITEMW, 0, (LPARAM)&item);
    for (column = 1; column < columns; ++column) {
        LVITEMW sub_item;

        ZeroMemory(&sub_item, sizeof(sub_item));
        sub_item.iSubItem = column;
        sub_item.pszText = (LPWSTR)cells[column];
        SendMessageW(list, LVM_SETITEMTEXTW, (WPARAM)row,
                     (LPARAM)&sub_item);
    }
}

static void set_status(App *app, const char *text)
{
    wchar_t *wide;

    if (app == NULL || app->status == NULL) {
        return;
    }
    wide = wide_alloc_from_utf8(text);
    SetWindowTextW(app->status, wide != NULL ? wide : L"");
    free(wide);
}

static void show_message_utf8(HWND owner, const char *text,
                              const wchar_t *title, UINT flags)
{
    wchar_t *wide = wide_alloc_from_utf8(text);

    MessageBoxW(owner, wide != NULL ? wide : L"消息转换失败", title, flags);
    free(wide);
}

static int confirm_utf8(HWND owner, const char *text)
{
    wchar_t *wide = wide_alloc_from_utf8(text);
    int result;

    result = MessageBoxW(owner, wide != NULL ? wide : L"确认操作？", L"确认",
                         MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2);
    free(wide);
    return result == IDYES;
}

static void append_text(char *buffer, size_t capacity, size_t *used,
                        const char *text)
{
    size_t length = strlen(text);

    if (*used + length >= capacity) {
        return;
    }
    memcpy(buffer + *used, text, length);
    *used += length;
    buffer[*used] = '\0';
}

/* ------------------------------------------------------------------------- */
/* 模态文本窗口：显示加载错误和参赛统计                                       */
/* ------------------------------------------------------------------------- */

static LRESULT CALLBACK report_proc(HWND hwnd, UINT message,
                                    WPARAM wparam, LPARAM lparam)
{
    (void)lparam;

    switch (message) {
    case WM_CREATE: {
        HINSTANCE instance = GetModuleHandleW(NULL);
        HWND edit = make_control(hwnd, L"EDIT", L"",
                                 WS_TABSTOP | WS_VSCROLL | ES_MULTILINE |
                                     ES_READONLY | ES_AUTOVSCROLL,
                                 WS_EX_CLIENTEDGE, 12, 12, 696, 392,
                                 IDC_REPORT_EDIT, instance);

        SendMessageW(edit, EM_SETLIMITTEXT, 0, 0);
        make_button(hwnd, L"关闭", 628, 416, 80, IDOK, instance);
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wparam) == IDOK || LOWORD(wparam) == IDCANCEL) {
            DestroyWindow(hwnd);
            return 0;
        }
        break;
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
}

static wchar_t *normalize_newlines(const wchar_t *text)
{
    size_t length = wcslen(text);
    size_t extra = 0;
    size_t i;
    size_t out_index = 0;
    wchar_t *out;

    for (i = 0; i < length; ++i) {
        if (text[i] == L'\n') {
            extra += 1;
        }
    }
    out = (wchar_t *)malloc((length + extra + 1) * sizeof(wchar_t));
    if (out == NULL) {
        return NULL;
    }
    for (i = 0; i < length; ++i) {
        if (text[i] == L'\r') {
            out[out_index++] = L'\r';
            if (i + 1 < length && text[i + 1] == L'\n') {
                out[out_index++] = L'\n';
                ++i;
            }
        } else if (text[i] == L'\n') {
            out[out_index++] = L'\r';
            out[out_index++] = L'\n';
        } else {
            out[out_index++] = text[i];
        }
    }
    out[out_index] = L'\0';
    return out;
}

static void show_text_dialog(App *app, const wchar_t *title,
                             const char *utf8_text)
{
    wchar_t *wide = wide_alloc_from_utf8(utf8_text);
    wchar_t *pretty;
    DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    HWND owner = app->main;
    HWND dialog;
    RECT rect = {0, 0, GUI_REPORT_WIDTH, GUI_REPORT_HEIGHT};
    RECT owner_rect;
    int x = 100;
    int y = 100;
    MSG message;

    if (wide == NULL) {
        MessageBoxW(owner, L"无法显示文本。", title, MB_OK | MB_ICONWARNING);
        return;
    }
    pretty = normalize_newlines(wide);
    free(wide);
    if (pretty == NULL) {
        MessageBoxW(owner, L"无法显示文本。", title, MB_OK | MB_ICONWARNING);
        return;
    }
    AdjustWindowRectEx(&rect, style, FALSE, WS_EX_DLGMODALFRAME);
    if (owner != NULL && GetWindowRect(owner, &owner_rect)) {
        x = owner_rect.left +
            ((owner_rect.right - owner_rect.left) -
             (rect.right - rect.left)) / 2;
        y = owner_rect.top +
            ((owner_rect.bottom - owner_rect.top) -
             (rect.bottom - rect.top)) / 2;
    }
    dialog = CreateWindowExW(WS_EX_DLGMODALFRAME, GUI_REPORT_CLASS, title,
                             style, x, y, rect.right - rect.left,
                             rect.bottom - rect.top, owner, NULL,
                             app->instance, NULL);
    if (dialog == NULL) {
        MessageBoxW(owner, pretty, title, MB_OK | MB_ICONINFORMATION);
        free(pretty);
        return;
    }
    SetWindowTextW(GetDlgItem(dialog, IDC_REPORT_EDIT), pretty);
    free(pretty);
    if (owner != NULL) {
        EnableWindow(owner, FALSE);
    }
    ShowWindow(dialog, SW_SHOW);
    UpdateWindow(dialog);
    while (IsWindow(dialog)) {
        int result = GetMessageW(&message, NULL, 0, 0);

        if (result <= 0) {
            if (result == 0) {
                PostQuitMessage((int)message.wParam);
            }
            break;
        }
        if (!IsDialogMessageW(dialog, &message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    if (IsWindow(dialog)) {
        DestroyWindow(dialog);
    }
    if (owner != NULL) {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
    }
}

/* ------------------------------------------------------------------------- */
/* 文件和状态提示                                                             */
/* ------------------------------------------------------------------------- */

static char *read_stream_all(FILE *stream)
{
    long size;
    char *buffer;

    if (stream == NULL) {
        return NULL;
    }
    if (fseek(stream, 0, SEEK_END) != 0) {
        return NULL;
    }
    size = ftell(stream);
    if (size < 0) {
        return NULL;
    }
    rewind(stream);
    buffer = (char *)malloc((size_t)size + 1);
    if (buffer == NULL) {
        return NULL;
    }
    if (size > 0 && fread(buffer, 1, (size_t)size, stream) != (size_t)size) {
        free(buffer);
        return NULL;
    }
    buffer[(size_t)size] = '\0';
    return buffer;
}

static void report_save_status(App *app, StorageStatus status,
                               const char *prefix)
{
    char message[NOGO_REASON_SIZE];

    (void)snprintf(message, sizeof(message), "%s：%s", prefix,
                   storage_status_text(status));
    set_status(app, message);
    show_message_utf8(app->main, message, L"保存失败",
                      MB_OK | MB_ICONERROR);
}

/* ------------------------------------------------------------------------- */
/* 列表填充                                                                   */
/* ------------------------------------------------------------------------- */

static void list_add_player_row(Page *page, int row, const Player *player,
                                int db_index)
{
    wchar_t cells[5][NOGO_LINE_SIZE];
    const wchar_t *pointers[5];
    int i;

    for (i = 0; i < 5; ++i) {
        cells[i][0] = L'\0';
        pointers[i] = cells[i];
    }
    cell_from_utf8(cells[0], NOGO_LINE_SIZE, player->id);
    cell_from_utf8(cells[1], NOGO_LINE_SIZE,
                   model_role_text(player->role));
    cell_from_utf8(cells[2], NOGO_LINE_SIZE, player->name);
    cell_from_utf8(cells[3], NOGO_LINE_SIZE, player->rank);
    cell_from_utf8(cells[4], NOGO_LINE_SIZE, player->title);
    add_list_row(page->list, row, db_index, pointers, 5);
}

static void list_add_game_row(Page *page, int row, const Game *game,
                              int db_index)
{
    wchar_t cells[6][NOGO_LINE_SIZE];
    const wchar_t *pointers[6];
    char start_text[NOGO_TIME_SIZE];
    char end_text[NOGO_TIME_SIZE];
    int i;

    for (i = 0; i < 6; ++i) {
        cells[i][0] = L'\0';
        pointers[i] = cells[i];
    }
    model_format_datetime(&game->start, start_text, sizeof(start_text));
    if (game->has_end) {
        model_format_datetime(&game->end, end_text, sizeof(end_text));
    } else {
        (void)snprintf(end_text, sizeof(end_text), "#");
    }
    cell_from_utf8(cells[0], NOGO_LINE_SIZE, game->id);
    cell_from_utf8(cells[1], NOGO_LINE_SIZE, game->player_a);
    cell_from_utf8(cells[2], NOGO_LINE_SIZE, game->player_b);
    cell_from_utf8(cells[3], NOGO_LINE_SIZE, start_text);
    cell_from_utf8(cells[4], NOGO_LINE_SIZE, end_text);
    cell_from_utf8(cells[5], NOGO_LINE_SIZE,
                   model_result_text(game->result));
    add_list_row(page->list, row, db_index, pointers, 6);
}

static int collect_player_indices(Page *page, int *indices)
{
    App *app = page->app;
    int i;
    int count;

    if (page->filter_mode == FILTER_ALL) {
        for (i = 0; i < app->db.player_count; ++i) {
            indices[i] = i;
        }
        return app->db.player_count;
    }
    if (page->filter_mode == FILTER_ID) {
        int index = manager_find_player_index(&app->db, page->filter_text);

        if (index >= 0) {
            indices[0] = index;
            return 1;
        }
        return 0;
    }
    if (page->filter_mode == FILTER_NAME) {
        count = manager_find_players_by_name(&app->db, page->filter_text,
                                             indices, GUI_INDEX_CAPACITY);
        return count < 0 ? 0 : count;
    }
    if (page->filter_mode == FILTER_ROLE) {
        PlayerRole role =
            (PlayerRole)model_role_from_text(page->filter_text);

        if (role == PLAYER_ROLE_INVALID) {
            return 0;
        }
        count = manager_find_players_by_role(&app->db, role, indices,
                                             GUI_INDEX_CAPACITY);
        return count < 0 ? 0 : count;
    }
    return 0;
}

static int collect_game_indices(Page *page, int *indices)
{
    App *app = page->app;
    int i;
    int count;

    if (page->filter_mode == FILTER_ID) {
        int index = manager_find_game_index(&app->db, page->filter_text);

        if (index >= 0) {
            indices[0] = index;
            return 1;
        }
        return 0;
    }
    if (page->sort_by_start) {
        count = manager_list_games_by_start(&app->db, indices,
                                            GUI_INDEX_CAPACITY);
        return count < 0 ? 0 : count;
    }
    for (i = 0; i < app->db.game_count; ++i) {
        indices[i] = i;
    }
    return app->db.game_count;
}

static void page_refresh(Page *page)
{
    App *app = page->app;
    int indices[GUI_INDEX_CAPACITY];
    int count;
    int i;
    char status[128];

    ListView_DeleteAllItems(page->list);
    if (page->kind == PAGE_PLAYERS) {
        count = collect_player_indices(page, indices);
        for (i = 0; i < count; ++i) {
            list_add_player_row(page, i, &app->db.players[indices[i]],
                                indices[i]);
        }
    } else {
        count = collect_game_indices(page, indices);
        for (i = 0; i < count; ++i) {
            list_add_game_row(page, i, &app->db.games[indices[i]],
                              indices[i]);
        }
    }
    if (count == 0) {
        if (page->filter_mode != FILTER_ALL) {
            set_status(app, "未找到匹配记录。");
        } else if (page->kind == PAGE_PLAYERS) {
            set_status(app, "空表：暂无棋手记录，请点击“新建”或“文件→重新加载”。");
        } else {
            set_status(app, "空表：暂无棋局记录，请点击“新建”或“文件→重新加载”。");
        }
        return;
    }
    if (page->filter_mode != FILTER_ALL) {
        (void)snprintf(status, sizeof(status), "查询结果：%d 条。", count);
    } else if (page->kind == PAGE_PLAYERS) {
        (void)snprintf(status, sizeof(status), "棋手：共 %d 条。", count);
    } else if (page->sort_by_start) {
        (void)snprintf(status, sizeof(status),
                       "按开始时间显示：共 %d 条（主表仍按编号升序）。",
                       count);
    } else {
        (void)snprintf(status, sizeof(status), "棋局：共 %d 条。", count);
    }
    set_status(app, status);
}

/* ------------------------------------------------------------------------- */
/* 表单读取与保存                                                             */
/* ------------------------------------------------------------------------- */

static void page_clear_form(Page *page)
{
    int i;

    for (i = 0; i < 6; ++i) {
        if (page->fields[i] != NULL) {
            SetWindowTextW(page->fields[i], L"");
        }
    }
    page->form_mode = FORM_ADD;
    page->edit_key[0] = '\0';
    if (page->fields[0] != NULL) {
        EnableWindow(page->fields[0], TRUE);
    }
}

static int page_read_field(Page *page, int index, const char *label,
                           char *out, int out_size)
{
    char message[NOGO_REASON_SIZE];

    if (read_edit_utf8(page->fields[index], out, out_size)) {
        return 1;
    }
    (void)snprintf(message, sizeof(message),
                   "字段“%s”内容过长或包含无效字符。", label);
    show_message_utf8(page->app->main, message, L"输入错误",
                      MB_OK | MB_ICONWARNING);
    return 0;
}

static int page_load_player_form(Page *page, Player *player)
{
    char role_text[8];

    memset(player, 0, sizeof(*player));
    if (page->form_mode == FORM_EDIT) {
        (void)snprintf(player->id, sizeof(player->id), "%s", page->edit_key);
    } else if (!page_read_field(page, 0, "编号", player->id,
                                (int)sizeof(player->id))) {
        return 0;
    }
    if (!page_read_field(page, 1, "身份", role_text,
                         (int)sizeof(role_text))) {
        return 0;
    }
    player->role = (PlayerRole)model_role_from_text(role_text);
    if (!page_read_field(page, 2, "姓名", player->name,
                         (int)sizeof(player->name))) {
        return 0;
    }
    if (!page_read_field(page, 3, "段位", player->rank,
                         (int)sizeof(player->rank))) {
        return 0;
    }
    if (!page_read_field(page, 4, "最高头衔", player->title,
                         (int)sizeof(player->title))) {
        return 0;
    }
    return 1;
}

static int page_load_game_form(Page *page, Game *game)
{
    char start_text[NOGO_TIME_SIZE];
    char end_text[NOGO_TIME_SIZE];
    char result_text[2];

    memset(game, 0, sizeof(*game));
    if (page->form_mode == FORM_EDIT) {
        (void)snprintf(game->id, sizeof(game->id), "%s", page->edit_key);
    } else if (!page_read_field(page, 0, "编号", game->id,
                                (int)sizeof(game->id))) {
        return 0;
    }
    if (!page_read_field(page, 1, "棋手A编号", game->player_a,
                         (int)sizeof(game->player_a)) ||
        !page_read_field(page, 2, "棋手B编号", game->player_b,
                         (int)sizeof(game->player_b)) ||
        !page_read_field(page, 3, "开始时间", start_text,
                         (int)sizeof(start_text)) ||
        !page_read_field(page, 4, "结束时间", end_text,
                         (int)sizeof(end_text)) ||
        !page_read_field(page, 5, "战况", result_text,
                         (int)sizeof(result_text))) {
        return 0;
    }
    (void)model_parse_datetime(start_text, &game->start);
    if (strcmp(end_text, "#") == 0) {
        game->has_end = 0;
    } else {
        game->has_end = 1;
        (void)model_parse_datetime(end_text, &game->end);
    }
    game->result = (GameResult)model_result_from_text(result_text);
    return 1;
}

static void page_commit_change(Page *page, const char *success_text)
{
    StorageStatus status;

    status = storage_save(&page->app->db, DATA_PLAYERS_FILE,
                          DATA_GAMES_FILE);
    page_refresh(page);
    page_clear_form(page);
    if (status == STORAGE_OK) {
        set_status(page->app, success_text);
    } else {
        report_save_status(page->app, status,
                           "记录已更新，但写入文件失败");
    }
}

static void page_new_form(Page *page)
{
    page_clear_form(page);
    if (page->kind == PAGE_PLAYERS) {
        set_status(page->app, "新建棋手：请填写编号、身份、姓名、段位和最高头衔。");
    } else {
        set_status(page->app, "新建棋局：请填写编号、棋手A/B、开始时间、结束时间和战况。");
    }
    SetFocus(page->fields[0]);
}

static int page_selected_index(Page *page, int *out_index)
{
    LVITEMW item;
    int row;

    row = (int)SendMessageW(page->list, LVM_GETNEXTITEM, (WPARAM)-1,
                            LVNI_SELECTED);
    if (row < 0) {
        return 0;
    }
    ZeroMemory(&item, sizeof(item));
    item.mask = LVIF_PARAM;
    item.iItem = row;
    if (!SendMessageW(page->list, LVM_GETITEMW, 0, (LPARAM)&item)) {
        return 0;
    }
    *out_index = (int)item.lParam;
    return 1;
}

static void page_load_selected(Page *page)
{
    App *app = page->app;
    int index;

    if (!page_selected_index(page, &index)) {
        show_message_utf8(app->main, "请先在列表中选择一条记录。",
                          L"未选择记录", MB_OK | MB_ICONINFORMATION);
        return;
    }
    if (page->kind == PAGE_PLAYERS) {
        const Player *player = &app->db.players[index];

        set_edit_utf8(page->fields[0], player->id);
        set_edit_utf8(page->fields[1], model_role_text(player->role));
        set_edit_utf8(page->fields[2], player->name);
        set_edit_utf8(page->fields[3], player->rank);
        set_edit_utf8(page->fields[4], player->title);
        page->form_mode = FORM_EDIT;
        (void)snprintf(page->edit_key, sizeof(page->edit_key), "%s",
                       player->id);
        EnableWindow(page->fields[0], FALSE);
        SetFocus(page->fields[1]);
        set_status(app, "正在修改棋手，编号不可修改；修改后点击“保存”。");
    } else {
        const Game *game = &app->db.games[index];
        char start_text[NOGO_TIME_SIZE];
        char end_text[NOGO_TIME_SIZE];
        char result_text[2];

        model_format_datetime(&game->start, start_text, sizeof(start_text));
        if (game->has_end) {
            model_format_datetime(&game->end, end_text, sizeof(end_text));
        } else {
            (void)snprintf(end_text, sizeof(end_text), "#");
        }
        (void)snprintf(result_text, sizeof(result_text), "%d",
                       (int)game->result);
        set_edit_utf8(page->fields[0], game->id);
        set_edit_utf8(page->fields[1], game->player_a);
        set_edit_utf8(page->fields[2], game->player_b);
        set_edit_utf8(page->fields[3], start_text);
        set_edit_utf8(page->fields[4], end_text);
        set_edit_utf8(page->fields[5], result_text);
        page->form_mode = FORM_EDIT;
        (void)snprintf(page->edit_key, sizeof(page->edit_key), "%s",
                       game->id);
        EnableWindow(page->fields[0], FALSE);
        SetFocus(page->fields[1]);
        set_status(app, "正在修改棋局，编号不可修改；修改后点击“保存”。");
    }
}

static void page_save_record(Page *page)
{
    App *app = page->app;
    char reason[NOGO_REASON_SIZE];
    char message[NOGO_REASON_SIZE];
    ManagerStatus status;

    if (page->kind == PAGE_PLAYERS) {
        Player player;

        if (!page_load_player_form(page, &player)) {
            return;
        }
        if (page->form_mode == FORM_EDIT) {
            status = manager_update_player(&app->db, page->edit_key,
                                           &player, reason, sizeof(reason));
        } else {
            status = manager_add_player(&app->db, &player, reason,
                                        sizeof(reason));
        }
        if (status != MANAGER_OK) {
            show_message_utf8(app->main, reason, L"保存失败",
                              MB_OK | MB_ICONWARNING);
            return;
        }
        (void)snprintf(message, sizeof(message), "已保存棋手 %s。",
                       player.id);
        page_commit_change(page, message);
    } else {
        Game game;

        if (!page_load_game_form(page, &game)) {
            return;
        }
        if (page->form_mode == FORM_EDIT) {
            status = manager_update_game(&app->db, page->edit_key, &game,
                                         reason, sizeof(reason));
        } else {
            status = manager_add_game(&app->db, &game, reason,
                                      sizeof(reason));
        }
        if (status != MANAGER_OK) {
            show_message_utf8(app->main, reason, L"保存失败",
                              MB_OK | MB_ICONWARNING);
            return;
        }
        (void)snprintf(message, sizeof(message), "已保存棋局 %s。", game.id);
        page_commit_change(page, message);
    }
}

/* ------------------------------------------------------------------------- */
/* 删除、统计与查询                                                           */
/* ------------------------------------------------------------------------- */

static int page_confirm_player(App *app, const Player *player)
{
    char message[NOGO_LINE_SIZE * 2];

    (void)snprintf(message, sizeof(message),
                   "将删除以下棋手：\n编号：%s\n身份：%s\n姓名：%s\n"
                   "段位：%s\n最高头衔：%s\n\n确认删除？",
                   player->id, model_role_text(player->role), player->name,
                   player->rank, player->title);
    return confirm_utf8(app->main, message);
}

static int page_confirm_game(App *app, const Game *game)
{
    char message[NOGO_LINE_SIZE * 2];
    char start_text[NOGO_TIME_SIZE];
    char end_text[NOGO_TIME_SIZE];

    model_format_datetime(&game->start, start_text, sizeof(start_text));
    if (game->has_end) {
        model_format_datetime(&game->end, end_text, sizeof(end_text));
    } else {
        (void)snprintf(end_text, sizeof(end_text), "#");
    }
    (void)snprintf(message, sizeof(message),
                   "将删除以下棋局：\n编号：%s\n棋手A：%s\n棋手B：%s\n"
                   "开始时间：%s\n结束时间：%s\n战况：%s\n\n确认删除？",
                   game->id, game->player_a, game->player_b, start_text,
                   end_text, model_result_text(game->result));
    return confirm_utf8(app->main, message);
}

static void page_report_refs(App *app, const char *player_id,
                             const GameRefList *refs)
{
    size_t capacity = 256 + (size_t)refs->count * (NOGO_ID_SIZE + 1) + 128;
    char *message = (char *)malloc(capacity);
    char header[128];
    size_t used = 0;
    int i;

    if (message == NULL) {
        show_message_utf8(app->main,
                          "该棋手仍被棋局引用，已拒绝删除；文件未改动。",
                          L"无法删除棋手", MB_OK | MB_ICONWARNING);
        return;
    }
    message[0] = '\0';
    (void)snprintf(header, sizeof(header),
                   "棋手 %s 仍被 %d 盘棋局引用，不能删除：\n",
                   player_id, refs->count);
    append_text(message, capacity, &used, header);
    for (i = 0; i < refs->count; ++i) {
        append_text(message, capacity, &used, refs->ids[i]);
        append_text(message, capacity, &used, " ");
    }
    append_text(message, capacity, &used,
                "\n\n已拒绝删除，棋手、棋局和文件中的记录均未改动。");
    show_message_utf8(app->main, message, L"无法删除棋手",
                      MB_OK | MB_ICONWARNING);
    free(message);
}

static void page_delete_player(Page *page, int index)
{
    App *app = page->app;
    const Player *player = &app->db.players[index];
    char player_id[NOGO_ID_SIZE];
    char message[NOGO_REASON_SIZE];
    GameRefList refs;
    ManagerStatus status;

    (void)snprintf(player_id, sizeof(player_id), "%s", player->id);
    if (!page_confirm_player(app, player)) {
        return;
    }
    ZeroMemory(&refs, sizeof(refs));
    status = manager_delete_player(&app->db, player_id, &refs,
                                   message, sizeof(message));
    if (status == MANAGER_ERR_REFERENCED) {
        page_report_refs(app, player_id, &refs);
        return;
    }
    if (status != MANAGER_OK) {
        show_message_utf8(app->main, message, L"删除失败",
                          MB_OK | MB_ICONWARNING);
        return;
    }
    (void)snprintf(message, sizeof(message), "已删除棋手 %s。", player_id);
    page_commit_change(page, message);
}

static void page_delete_game(Page *page, int index)
{
    App *app = page->app;
    const Game *game = &app->db.games[index];
    char game_id[NOGO_ID_SIZE];
    char message[NOGO_REASON_SIZE];
    ManagerStatus status;

    (void)snprintf(game_id, sizeof(game_id), "%s", game->id);
    if (!page_confirm_game(app, game)) {
        return;
    }
    status = manager_delete_game(&app->db, game_id, message,
                                 sizeof(message));
    if (status != MANAGER_OK) {
        show_message_utf8(app->main, message, L"删除失败",
                          MB_OK | MB_ICONWARNING);
        return;
    }
    (void)snprintf(message, sizeof(message), "已删除棋局 %s。", game_id);
    page_commit_change(page, message);
}

static void page_delete_selected(Page *page)
{
    int index;

    if (!page_selected_index(page, &index)) {
        show_message_utf8(page->app->main, "请先在列表中选择一条记录。",
                          L"未选择记录", MB_OK | MB_ICONINFORMATION);
        return;
    }
    if (page->kind == PAGE_PLAYERS) {
        page_delete_player(page, index);
    } else {
        page_delete_game(page, index);
    }
}

static void page_show_stats(Page *page)
{
    App *app = page->app;
    int index;
    const Player *player;
    PlayerGameReport report;
    ManagerStatus status;
    char *text;
    size_t capacity = (size_t)NOGO_GAME_MAX * (NOGO_ID_SIZE + 2) + 512;
    size_t used = 0;
    char number[256];
    int i;

    if (!page_selected_index(page, &index)) {
        show_message_utf8(app->main,
                          "请先选择一名棋手，再查看参赛统计。",
                          L"参赛统计", MB_OK | MB_ICONINFORMATION);
        return;
    }
    player = &app->db.players[index];
    status = manager_report_player_games(&app->db, player->id, &report);
    if (status != MANAGER_OK) {
        show_message_utf8(app->main, "无法生成该棋手的参赛统计。",
                          L"参赛统计", MB_OK | MB_ICONWARNING);
        return;
    }
    text = (char *)malloc(capacity);
    if (text == NULL) {
        show_message_utf8(app->main, "内存不足，无法显示统计结果。",
                          L"参赛统计", MB_OK | MB_ICONERROR);
        return;
    }
    text[0] = '\0';
    append_text(text, capacity, &used, "棋手：");
    append_text(text, capacity, &used, player->id);
    append_text(text, capacity, &used, " ");
    append_text(text, capacity, &used, player->name);
    (void)snprintf(number, sizeof(number), "\n总场次：%d\n胜场数：%d\n"
                   "进行中场次：%d\n\n参与棋局：\n",
                   report.total, report.wins, report.ongoing);
    append_text(text, capacity, &used, number);
    if (report.total == 0) {
        append_text(text, capacity, &used, "（无）\n");
    } else {
        for (i = 0; i < report.total; ++i) {
            append_text(text, capacity, &used,
                        app->db.games[report.indices[i]].id);
            append_text(text, capacity, &used,
                        (i % 10 == 9 || i == report.total - 1) ? "\n" : " ");
        }
    }
    show_text_dialog(app, L"参赛统计", text);
    free(text);
}

static int page_search(Page *page, int mode)
{
    App *app = page->app;
    char text[NOGO_NAME_SIZE];

    if (!read_edit_utf8(page->search, text, (int)sizeof(text))) {
        show_message_utf8(app->main, "查询内容过长或包含无效字符。",
                          L"查询", MB_OK | MB_ICONWARNING);
        return 0;
    }
    if (text[0] == '\0') {
        show_message_utf8(app->main, "请输入查询内容。", L"查询",
                          MB_OK | MB_ICONINFORMATION);
        return 0;
    }
    if (mode == FILTER_ID) {
        int valid = page->kind == PAGE_PLAYERS
                        ? model_player_id_valid(text)
                        : model_game_id_valid(text);

        if (!valid) {
            show_message_utf8(app->main,
                              "编号格式非法：棋手应为 P001-P999，"
                              "棋局应为 G001-G999。",
                              L"查询", MB_OK | MB_ICONWARNING);
            return 0;
        }
    } else if (mode == FILTER_ROLE &&
               model_role_from_text(text) == PLAYER_ROLE_INVALID) {
        show_message_utf8(app->main, "身份只能是“职业”或“业余”。",
                          L"查询", MB_OK | MB_ICONWARNING);
        return 0;
    }
    page->filter_mode = mode;
    (void)snprintf(page->filter_text, sizeof(page->filter_text), "%s", text);
    page_refresh(page);
    return 1;
}

static void page_clear_search(Page *page)
{
    page->filter_mode = FILTER_ALL;
    page->filter_text[0] = '\0';
    SetWindowTextW(page->search, L"");
    page_refresh(page);
}

static void page_reset_view(Page *page)
{
    page->form_mode = FORM_ADD;
    page->filter_mode = FILTER_ALL;
    page->filter_text[0] = '\0';
    page->sort_by_start = 0;
    page_clear_form(page);
    SetWindowTextW(page->search, L"");
    if (page->sort_check != NULL) {
        SendMessageW(page->sort_check, BM_SETCHECK, BST_UNCHECKED, 0);
    }
    page_refresh(page);
}

/* ------------------------------------------------------------------------- */
/* 页面事件与控件创建                                                         */
/* ------------------------------------------------------------------------- */

static void page_command(Page *page, WPARAM wparam)
{
    switch (LOWORD(wparam)) {
    case IDC_BTN_NEW:
        page_new_form(page);
        break;
    case IDC_BTN_EDIT:
        page_load_selected(page);
        break;
    case IDC_BTN_SAVE:
        page_save_record(page);
        break;
    case IDC_BTN_DELETE:
        page_delete_selected(page);
        break;
    case IDC_BTN_STATS:
        if (page->kind == PAGE_PLAYERS) {
            page_show_stats(page);
        }
        break;
    case IDC_BTN_FIND_ID:
        (void)page_search(page, FILTER_ID);
        break;
    case IDC_BTN_FIND_NAME:
        if (page->kind == PAGE_PLAYERS) {
            (void)page_search(page, FILTER_NAME);
        }
        break;
    case IDC_BTN_FIND_ROLE:
        if (page->kind == PAGE_PLAYERS) {
            (void)page_search(page, FILTER_ROLE);
        }
        break;
    case IDC_BTN_SHOW_ALL:
        page_clear_search(page);
        break;
    case IDC_CHK_SORT_START:
        if (page->kind == PAGE_GAMES) {
            page->sort_by_start =
                SendMessageW(page->sort_check, BM_GETCHECK, 0, 0) ==
                BST_CHECKED;
            page_refresh(page);
        }
        break;
    default:
        break;
    }
}

static void page_create_search_controls(Page *page)
{
    HINSTANCE instance = page->app->instance;
    HWND hwnd = page->hwnd;

    make_label(hwnd, L"筛选：", 12, 432, 40, instance);
    page->search = make_edit(hwnd, 56, 428, 150, IDC_SEARCH, 63, instance);
    if (page->kind == PAGE_PLAYERS) {
        make_button(hwnd, L"按编号", 220, 427, 84, IDC_BTN_FIND_ID,
                    instance);
        make_button(hwnd, L"按姓名", 310, 427, 84, IDC_BTN_FIND_NAME,
                    instance);
        make_button(hwnd, L"按身份", 400, 427, 84, IDC_BTN_FIND_ROLE,
                    instance);
        make_button(hwnd, L"显示全部", 490, 427, 84, IDC_BTN_SHOW_ALL,
                    instance);
        make_label(hwnd, L"编号、姓名、身份均为精确匹配", 590, 432, 300,
                   instance);
    } else {
        make_button(hwnd, L"按编号", 220, 427, 84, IDC_BTN_FIND_ID,
                    instance);
        make_button(hwnd, L"显示全部", 310, 427, 84, IDC_BTN_SHOW_ALL,
                    instance);
        page->sort_check =
            make_control(hwnd, L"BUTTON",
                         L"按开始时间显示（仅改变列表顺序，主表仍按编号）",
                         WS_TABSTOP | BS_AUTOCHECKBOX, 0, 420, 427, 440,
                         26, IDC_CHK_SORT_START, instance);
    }
}

static void page_create_player_form(Page *page)
{
    HINSTANCE instance = page->app->instance;
    HWND hwnd = page->hwnd;

    make_label(hwnd, L"编号", 12, 466, 36, instance);
    page->fields[0] = make_edit(hwnd, 52, 462, 80, IDC_FIELD0, 4, instance);
    make_label(hwnd, L"身份", 148, 466, 36, instance);
    page->fields[1] = make_edit(hwnd, 188, 462, 70, IDC_FIELD1, 8, instance);
    make_label(hwnd, L"姓名", 274, 466, 36, instance);
    page->fields[2] = make_edit(hwnd, 314, 462, 160, IDC_FIELD2,
                                NOGO_NAME_SIZE - 1, instance);
    make_label(hwnd, L"段位", 490, 466, 36, instance);
    page->fields[3] = make_edit(hwnd, 530, 462, 120, IDC_FIELD3,
                                NOGO_RANK_SIZE - 1, instance);
    make_label(hwnd, L"最高头衔", 12, 502, 70, instance);
    page->fields[4] = make_edit(hwnd, 86, 498, 180, IDC_FIELD4,
                                NOGO_TITLE_SIZE - 1, instance);
    make_label(hwnd, L"身份只能是“职业”或“业余”", 288, 502, 300,
               instance);
}

static void page_create_game_form(Page *page)
{
    HINSTANCE instance = page->app->instance;
    HWND hwnd = page->hwnd;

    make_label(hwnd, L"编号", 12, 466, 36, instance);
    page->fields[0] = make_edit(hwnd, 52, 462, 76, IDC_FIELD0, 4, instance);
    make_label(hwnd, L"棋手A", 140, 466, 44, instance);
    page->fields[1] = make_edit(hwnd, 188, 462, 75, IDC_FIELD1, 4, instance);
    make_label(hwnd, L"棋手B", 276, 466, 44, instance);
    page->fields[2] = make_edit(hwnd, 324, 462, 75, IDC_FIELD2, 4, instance);
    make_label(hwnd, L"开始时间", 414, 466, 64, instance);
    page->fields[3] = make_edit(hwnd, 482, 462, 128, IDC_FIELD3,
                                NOGO_TIME_SIZE - 1, instance);
    make_label(hwnd, L"结束时间", 622, 466, 64, instance);
    page->fields[4] = make_edit(hwnd, 690, 462, 128, IDC_FIELD4,
                                NOGO_TIME_SIZE - 1, instance);
    make_label(hwnd, L"战况", 828, 466, 36, instance);
    page->fields[5] = make_edit(hwnd, 868, 462, 48, IDC_FIELD5, 1,
                                instance);
    make_label(hwnd,
               L"战况：0 进行中 / 1 棋手A胜 / 2 棋手B胜；时间格式 YYYY/MM/DD/HH；"
               L"进行中时结束时间填 #",
               12, 502, 880, instance);
}

static void page_create_controls(Page *page)
{
    HINSTANCE instance = page->app->instance;
    HWND hwnd = page->hwnd;

    page->list = make_control(hwnd, WC_LISTVIEWW, L"",
                              WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL |
                                  LVS_SHOWSELALWAYS | LVS_NOSORTHEADER,
                              WS_EX_CLIENTEDGE, 12, 12, 916, 410, IDC_LIST,
                              instance);
    SendMessageW(page->list, LVM_SETEXTENDEDLISTVIEWSTYLE, 0,
                 LVS_EX_FULLROWSELECT);
    if (page->kind == PAGE_PLAYERS) {
        add_column(page->list, 0, L"编号", 120);
        add_column(page->list, 1, L"身份", 120);
        add_column(page->list, 2, L"姓名", 240);
        add_column(page->list, 3, L"段位", 200);
        add_column(page->list, 4, L"最高头衔", 220);
    } else {
        add_column(page->list, 0, L"编号", 130);
        add_column(page->list, 1, L"棋手A", 130);
        add_column(page->list, 2, L"棋手B", 130);
        add_column(page->list, 3, L"开始时间", 180);
        add_column(page->list, 4, L"结束时间", 180);
        add_column(page->list, 5, L"战况", 150);
    }
    ShowScrollBar(page->list, SB_HORZ, FALSE);
    page_create_search_controls(page);
    if (page->kind == PAGE_PLAYERS) {
        page_create_player_form(page);
    } else {
        page_create_game_form(page);
    }
    make_button(hwnd, L"新建", 12, 538, 80, IDC_BTN_NEW, instance);
    make_button(hwnd, L"修改选中", 100, 538, 90, IDC_BTN_EDIT, instance);
    make_button(hwnd, L"保存", 198, 538, 80, IDC_BTN_SAVE, instance);
    make_button(hwnd, L"删除选中", 286, 538, 90, IDC_BTN_DELETE, instance);
    if (page->kind == PAGE_PLAYERS) {
        make_button(hwnd, L"参赛统计", 384, 538, 90, IDC_BTN_STATS,
                    instance);
    }
    page_clear_form(page);
}

static LRESULT CALLBACK page_proc(HWND hwnd, UINT message,
                                  WPARAM wparam, LPARAM lparam)
{
    Page *page = (Page *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (message) {
    case WM_CREATE:
        page = (Page *)((CREATESTRUCTW *)lparam)->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)page);
        page->hwnd = hwnd;
        page_create_controls(page);
        return 0;
    case WM_COMMAND:
        if (page != NULL) {
            page_command(page, wparam);
        }
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
}

/* ------------------------------------------------------------------------- */
/* 主窗口、加载、菜单                                                         */
/* ------------------------------------------------------------------------- */

static void gui_load_data(App *app)
{
    FILE *report_stream = tmpfile();
    LoadSummary summary;
    StorageStatus load_status;
    char *report_text = NULL;
    char status[160];

    memset(&summary, 0, sizeof(summary));
    load_status = storage_load(&app->db, DATA_PLAYERS_FILE, DATA_GAMES_FILE,
                               report_stream, &summary);
    if (report_stream != NULL) {
        report_text = read_stream_all(report_stream);
        fclose(report_stream);
    }
    page_reset_view(&app->pages[PAGE_PLAYERS]);
    page_reset_view(&app->pages[PAGE_GAMES]);
    (void)snprintf(status, sizeof(status),
                   "加载：棋手 %d 条（跳过 %d 条），棋局 %d 条（跳过 %d 条）。",
                   summary.player_loaded, summary.player_skipped,
                   summary.game_loaded, summary.game_skipped);
    set_status(app, status);
    if (report_text != NULL && report_text[0] != '\0') {
        show_text_dialog(app, L"加载报告", report_text);
    } else if (load_status != STORAGE_OK) {
        char message[NOGO_REASON_SIZE];

        (void)snprintf(message, sizeof(message), "加载失败：%s",
                       storage_status_text(load_status));
        show_message_utf8(app->main, message, L"加载失败",
                          MB_OK | MB_ICONWARNING);
    }
    free(report_text);
}

static void gui_show_page(App *app, int index)
{
    int i;

    for (i = 0; i < 2; ++i) {
        ShowWindow(app->pages[i].hwnd,
                   i == index ? SW_SHOW : SW_HIDE);
    }
    CheckRadioButton(app->main, ID_VIEW_PLAYERS, ID_VIEW_GAMES,
                     index == PAGE_PLAYERS ? ID_VIEW_PLAYERS : ID_VIEW_GAMES);
    SetFocus(app->pages[index].list);
}

static void gui_save_manual(App *app)
{
    StorageStatus status;

    status = storage_save(&app->db, DATA_PLAYERS_FILE, DATA_GAMES_FILE);
    if (status == STORAGE_OK) {
        set_status(app, "手动保存成功：players.txt、games.txt。");
        MessageBoxW(app->main,
                    L"手动保存成功：players.txt 和 games.txt 已写入。",
                    L"手动保存", MB_OK | MB_ICONINFORMATION);
    } else {
        report_save_status(app, status, "手动保存失败");
    }
}

static void gui_check_consistency(App *app)
{
    char detail[NOGO_REASON_SIZE];

    if (manager_check_consistency(&app->db, detail, sizeof(detail)) ==
        MANAGER_OK) {
        MessageBoxW(app->main,
                    L"一致性检查通过：棋手与棋局两张表之间没有悬空引用。",
                    L"一致性检查", MB_OK | MB_ICONINFORMATION);
    } else {
        show_message_utf8(app->main, detail, L"一致性检查",
                          MB_OK | MB_ICONWARNING);
    }
}

static void main_create_controls(App *app, HWND hwnd)
{
    HINSTANCE instance = app->instance;

    app->main = hwnd;
    app->view_players =
        make_control(hwnd, L"BUTTON", L"棋手管理",
                     WS_TABSTOP | BS_AUTORADIOBUTTON | WS_GROUP, 0,
                     12, 8, 100, 26, ID_VIEW_PLAYERS, instance);
    app->view_games =
        make_control(hwnd, L"BUTTON", L"棋局管理",
                     WS_TABSTOP | BS_AUTORADIOBUTTON, 0,
                     120, 8, 100, 26, ID_VIEW_GAMES, instance);
    SendMessageW(app->view_players, BM_SETCHECK, BST_CHECKED, 0);

    app->pages[PAGE_PLAYERS].app = app;
    app->pages[PAGE_PLAYERS].kind = PAGE_PLAYERS;
    app->pages[PAGE_PLAYERS].hwnd =
        CreateWindowExW(0, GUI_PAGE_CLASS, L"", WS_CHILD | WS_VISIBLE,
                        0, GUI_PAGE_Y, GUI_PAGE_WIDTH, GUI_PAGE_HEIGHT,
                        hwnd, NULL, instance,
                        &app->pages[PAGE_PLAYERS]);
    app->pages[PAGE_GAMES].app = app;
    app->pages[PAGE_GAMES].kind = PAGE_GAMES;
    app->pages[PAGE_GAMES].hwnd =
        CreateWindowExW(0, GUI_PAGE_CLASS, L"", WS_CHILD, 0, GUI_PAGE_Y,
                        GUI_PAGE_WIDTH, GUI_PAGE_HEIGHT, hwnd, NULL,
                        instance, &app->pages[PAGE_GAMES]);
    app->status =
        make_control(hwnd, L"STATIC", L"就绪",
                     SS_SUNKEN | SS_LEFTNOWORDWRAP, 0, 8, GUI_STATUS_Y,
                     944, GUI_STATUS_HEIGHT, 0, instance);
}

static LRESULT CALLBACK main_proc(HWND hwnd, UINT message,
                                  WPARAM wparam, LPARAM lparam)
{
    App *app = (App *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (message) {
    case WM_CREATE:
        app = (App *)((CREATESTRUCTW *)lparam)->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)app);
        main_create_controls(app, hwnd);
        return 0;
    case WM_COMMAND:
        if (app == NULL) {
            break;
        }
        switch (LOWORD(wparam)) {
        case ID_VIEW_PLAYERS:
            gui_show_page(app, PAGE_PLAYERS);
            return 0;
        case ID_VIEW_GAMES:
            gui_show_page(app, PAGE_GAMES);
            return 0;
        case IDM_RELOAD:
            if (confirm_utf8(hwnd,
                             "重新加载将用文件内容覆盖当前内存中的记录，继续？")) {
                gui_load_data(app);
            }
            return 0;
        case IDM_SAVE:
            gui_save_manual(app);
            return 0;
        case IDM_CHECK:
            gui_check_consistency(app);
            return 0;
        case IDM_ABOUT:
            MessageBoxW(hwnd,
                        L"不围棋（NoGo）棋手与棋局管理系统\n"
                        L"简单 Win32 图形界面\n"
                        L"数据文件：players.txt、games.txt（当前工作目录）",
                        L"关于", MB_OK | MB_ICONINFORMATION);
            return 0;
        case IDM_EXIT:
            DestroyWindow(hwnd);
            return 0;
        default:
            break;
        }
        break;
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
}

static HMENU build_main_menu(void)
{
    HMENU bar = CreateMenu();
    HMENU file_menu = CreatePopupMenu();
    HMENU help_menu = CreatePopupMenu();

    AppendMenuW(file_menu, MF_STRING, IDM_RELOAD, L"重新加载(&R)");
    AppendMenuW(file_menu, MF_STRING, IDM_SAVE, L"手动保存(&S)");
    AppendMenuW(file_menu, MF_STRING, IDM_CHECK, L"一致性检查(&C)");
    AppendMenuW(file_menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(file_menu, MF_STRING, IDM_EXIT, L"退出(&X)");
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)file_menu, L"文件(&F)");
    AppendMenuW(help_menu, MF_STRING, IDM_ABOUT, L"关于(&A)");
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)help_menu, L"帮助(&H)");
    return bar;
}

static void register_window_classes(HINSTANCE instance)
{
    WNDCLASSW window_class;

    ZeroMemory(&window_class, sizeof(window_class));
    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = main_proc;
    window_class.hInstance = instance;
    window_class.hCursor = LoadCursorW(NULL, IDC_ARROW);
    window_class.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    window_class.lpszClassName = GUI_MAIN_CLASS;
    window_class.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    RegisterClassW(&window_class);

    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = page_proc;
    window_class.lpszClassName = GUI_PAGE_CLASS;
    window_class.hIcon = NULL;
    RegisterClassW(&window_class);

    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = report_proc;
    window_class.lpszClassName = GUI_REPORT_CLASS;
    window_class.hIcon = NULL;
    RegisterClassW(&window_class);
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous_instance,
                   LPSTR command_line, int show_command)
{
    App *app;
    HMENU menu;
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT rect = {0, 0, GUI_CLIENT_WIDTH, GUI_CLIENT_HEIGHT};
    HWND hwnd;
    MSG message;
    int result;
    INITCOMMONCONTROLSEX common_controls;

    (void)previous_instance;
    (void)command_line;
    (void)show_command;
    common_controls.dwSize = sizeof(INITCOMMONCONTROLSEX);
    common_controls.dwICC = ICC_LISTVIEW_CLASSES;
    InitCommonControlsEx(&common_controls);
    register_window_classes(instance);
    app = (App *)calloc(1, sizeof(App));
    if (app == NULL) {
        MessageBoxW(NULL, L"内存不足，无法启动图形界面。", L"启动失败",
                    MB_OK | MB_ICONERROR);
        return 1;
    }
    app->instance = instance;
    menu = build_main_menu();
    AdjustWindowRectEx(&rect, style, TRUE, 0);
    hwnd = CreateWindowExW(0, GUI_MAIN_CLASS, GUI_MAIN_TITLE, style,
                           CW_USEDEFAULT, CW_USEDEFAULT,
                           rect.right - rect.left, rect.bottom - rect.top,
                           NULL, menu, instance, app);
    if (hwnd == NULL) {
        free(app);
        return 1;
    }
    {
        RECT window_rect;
        int width;
        int height;

        GetWindowRect(hwnd, &window_rect);
        width = window_rect.right - window_rect.left;
        height = window_rect.bottom - window_rect.top;
        SetWindowPos(hwnd, NULL,
                     (GetSystemMetrics(SM_CXSCREEN) - width) / 2,
                     (GetSystemMetrics(SM_CYSCREEN) - height) / 2,
                     0, 0, SWP_NOSIZE | SWP_NOZORDER);
    }
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    gui_load_data(app);
    while ((result = GetMessageW(&message, NULL, 0, 0)) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    free(app);
    return result < 0 ? 1 : (int)message.wParam;
}
