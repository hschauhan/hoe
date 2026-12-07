/*
 * Rectangle operations on buffers (C-x r prefix in Emacs)
 * Copyright (c) 2020-2026 Himanshu Chauhan <himanshu@thechauhan.dev>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */
#include "qe.h"

typedef struct RectKillRing {
    int nb_lines;
    char **lines;
} RectKillRing;

static RectKillRing rect_kill_ring;

static void free_rect_kill_ring(void)
{
    int i;
    if (rect_kill_ring.lines) {
        for (i = 0; i < rect_kill_ring.nb_lines; i++) {
            if (rect_kill_ring.lines[i])
                free(rect_kill_ring.lines[i]);
        }
        free(rect_kill_ring.lines);
        rect_kill_ring.lines = NULL;
    }
    rect_kill_ring.nb_lines = 0;
}

static void insert_spaces(EditBuffer *b, int offset, int count)
{
    char buf[64];
    int n;

    memset(buf, ' ', sizeof(buf));
    while (count > 0) {
        n = min(count, (int)sizeof(buf));
        eb_insert(b, offset, (u8 *)buf, n);
        offset += n;
        count -= n;
    }
}

/* Ensure buffer has line 'line' and line has at least 'target_col' columns,
 * padding with newlines and spaces as necessary.
 * Returns the byte offset corresponding to target_col on line. */
static int pad_line_to_col(EditBuffer *b, int line, int target_col)
{
    int max_line, dummy_col;

    eb_get_pos(b, &max_line, &dummy_col, b->total_size);
    while (line > max_line) {
        u8 nl = '\n';
        eb_insert(b, b->total_size, &nl, 1);
        max_line++;
    }

    int offset = eb_goto_pos(b, line, target_col);
    int cur_line, cur_col;

    eb_get_pos(b, &cur_line, &cur_col, offset);
    if (cur_col < target_col) {
        int pad = target_col - cur_col;
        insert_spaces(b, offset, pad);
        offset += pad;
    }
    return offset;
}

static int get_rect_coords(EditState *s, int *line1, int *col1, int *line2, int *col2)
{
    int l1, c1, l2, c2;

    if (!s || !s->b)
        return -1;

    eb_get_pos(s->b, &l1, &c1, s->offset);
    eb_get_pos(s->b, &l2, &c2, s->b->mark);

    *line1 = min(l1, l2);
    *line2 = max(l1, l2);
    *col1 = min(c1, c2);
    *col2 = max(c1, c2);

    return 0;
}

/* mode:
 *   0 = delete (delete-rectangle)
 *   1 = kill   (kill-rectangle)
 *   2 = copy   (copy-rectangle-as-kill)
 */
static void do_kill_rectangle_internal(EditState *s, int mode)
{
    int line1, col1, line2, col2;
    int line, width, height, idx;
    char status[128];

    if ((mode == 0 || mode == 1) && (s->b->flags & BF_READONLY)) {
        put_status(s, "Buffer is read-only");
        return;
    }

    if (get_rect_coords(s, &line1, &col1, &line2, &col2) < 0)
        return;

    width = col2 - col1;
    height = line2 - line1 + 1;

    if (width <= 0) {
        put_status(s, "Zero-width rectangle");
        return;
    }

    if (mode == 1 || mode == 2) {
        free_rect_kill_ring();
        rect_kill_ring.lines = malloc(height * sizeof(char *));
        if (!rect_kill_ring.lines) {
            put_status(s, "Out of memory");
            return;
        }
        rect_kill_ring.nb_lines = height;
        for (idx = 0; idx < height; idx++)
            rect_kill_ring.lines[idx] = NULL;
    }

    if (mode == 0 || mode == 1)
        eb_start_log_group(s->b);

    for (line = line1, idx = 0; line <= line2; line++, idx++) {
        int off1 = eb_goto_pos(s->b, line, col1);
        int l_cur, c1, c2;
        eb_get_pos(s->b, &l_cur, &c1, off1);

        int off2 = eb_goto_pos(s->b, line, col2);
        eb_get_pos(s->b, &l_cur, &c2, off2);

        if (mode == 1 || mode == 2) {
            int bytes = (off2 > off1) ? (off2 - off1) : 0;
            int captured_cols = (off2 > off1) ? (c2 - col1) : 0;
            int pad = width - captured_cols;
            if (pad < 0)
                pad = 0;
            char *line_buf = malloc(bytes + pad + 1);
            if (line_buf) {
                if (bytes > 0)
                    eb_read(s->b, off1, (u8 *)line_buf, bytes);
                if (pad > 0)
                    memset(line_buf + bytes, ' ', pad);
                line_buf[bytes + pad] = '\0';
                rect_kill_ring.lines[idx] = line_buf;
            }
        }

        /* Delete only the slice on this line if deleting/killing */
        if (mode == 0 || mode == 1) {
            if (off2 > off1) {
                eb_delete(s->b, off1, off2 - off1);
            }
        }
    }

    if (mode == 0 || mode == 1)
        eb_end_log_group(s->b);

    s->offset = eb_goto_pos(s->b, line1, col1);
    snprintf(status, sizeof(status), "%s %dx%d rectangle",
             (mode == 1) ? "Killed" : (mode == 2) ? "Copied" : "Deleted",
             width, height);
    put_status(s, "%s", status);
}

/* C-x r k */
void do_kill_rectangle(EditState *s)
{
    do_kill_rectangle_internal(s, 1);
}

/* C-x r d */
void do_delete_rectangle(EditState *s)
{
    do_kill_rectangle_internal(s, 0);
}

/* C-x r M-w */
void do_copy_rectangle_as_kill(EditState *s)
{
    do_kill_rectangle_internal(s, 2);
}

/* C-x r y */
void do_yank_rectangle(EditState *s)
{
    int start_line, start_col, i;

    if (s->b->flags & BF_READONLY) {
        put_status(s, "Buffer is read-only");
        return;
    }

    if (!rect_kill_ring.lines || rect_kill_ring.nb_lines <= 0) {
        put_status(s, "No rectangle in kill ring");
        return;
    }

    eb_get_pos(s->b, &start_line, &start_col, s->offset);

    eb_start_log_group(s->b);
    for (i = 0; i < rect_kill_ring.nb_lines; i++) {
        int line = start_line + i;
        const char *text = rect_kill_ring.lines[i];
        int len = text ? strlen(text) : 0;

        /* Pad line to start_col if it's shorter */
        int off = pad_line_to_col(s->b, line, start_col);

        /* Insert rectangle line */
        if (len > 0) {
            eb_insert(s->b, off, (u8 *)text, len);
        }
    }
    eb_end_log_group(s->b);

    s->offset = eb_goto_pos(s->b, start_line, start_col);
    put_status(s, "Yanked %d lines rectangle", rect_kill_ring.nb_lines);
}

/* C-x r c */
void do_clear_rectangle(EditState *s)
{
    int line1, col1, line2, col2;
    int line, width, height;

    if (s->b->flags & BF_READONLY) {
        put_status(s, "Buffer is read-only");
        return;
    }

    if (get_rect_coords(s, &line1, &col1, &line2, &col2) < 0)
        return;

    width = col2 - col1;
    height = line2 - line1 + 1;

    if (width <= 0)
        return;

    eb_start_log_group(s->b);
    for (line = line1; line <= line2; line++) {
        int off1 = eb_goto_pos(s->b, line, col1);
        int l_cur, c1, c2;
        eb_get_pos(s->b, &l_cur, &c1, off1);

        int off2 = eb_goto_pos(s->b, line, col2);
        eb_get_pos(s->b, &l_cur, &c2, off2);

        if (c2 > col1) {
            int chars_to_blank = c2 - col1;
            int bytes_to_delete = off2 - off1;
            if (bytes_to_delete > 0)
                eb_delete(s->b, off1, bytes_to_delete);
            if (chars_to_blank > 0)
                insert_spaces(s->b, off1, chars_to_blank);
        }
    }
    eb_end_log_group(s->b);

    s->offset = eb_goto_pos(s->b, line1, col1);
    put_status(s, "Cleared %dx%d rectangle", width, height);
}

/* C-x r o */
void do_open_rectangle(EditState *s)
{
    int line1, col1, line2, col2;
    int line, width, height;

    if (s->b->flags & BF_READONLY) {
        put_status(s, "Buffer is read-only");
        return;
    }

    if (get_rect_coords(s, &line1, &col1, &line2, &col2) < 0)
        return;

    width = col2 - col1;
    height = line2 - line1 + 1;

    if (width <= 0)
        return;

    eb_start_log_group(s->b);
    for (line = line1; line <= line2; line++) {
        int off = eb_goto_pos(s->b, line, col1);
        int l_cur, cur_col;
        eb_get_pos(s->b, &l_cur, &cur_col, off);

        if (cur_col >= col1) {
            insert_spaces(s->b, off, width);
        }
    }
    eb_end_log_group(s->b);

    s->offset = eb_goto_pos(s->b, line1, col1);
    put_status(s, "Opened %dx%d rectangle", width, height);
}

/* C-x r t */
void do_string_rectangle(EditState *s, const char *str)
{
    int line1, col1, line2, col2;
    int line, slen;

    if (s->b->flags & BF_READONLY) {
        put_status(s, "Buffer is read-only");
        return;
    }

    if (!str)
        return;

    if (get_rect_coords(s, &line1, &col1, &line2, &col2) < 0)
        return;

    slen = strlen(str);

    eb_start_log_group(s->b);
    for (line = line1; line <= line2; line++) {
        /* Pad line to col1 if shorter */
        int off1 = pad_line_to_col(s->b, line, col1);
        int off2 = eb_goto_pos(s->b, line, col2);

        /* Delete existing rectangle content if col2 > col1 */
        if (off2 > off1) {
            eb_delete(s->b, off1, off2 - off1);
        }

        /* Insert new string */
        if (slen > 0) {
            eb_insert(s->b, off1, (u8 *)str, slen);
        }
    }
    eb_end_log_group(s->b);

    s->offset = eb_goto_pos(s->b, line1, col1);
    put_status(s, "Applied string rectangle on lines %d-%d", line1 + 1, line2 + 1);
}

/* Helper to safely format line numbers preventing format string vulnerabilities */
static void format_number_line(char *buf, int buf_size, const char *fmt, int num)
{
    const char *p = fmt;
    int valid = 0;

    if (fmt) {
        while (*p) {
            if (*p == '%') {
                p++;
                if (*p == '%') {
                    p++;
                    continue;
                }
                while (*p == '-' || *p == '+' || *p == ' ' || *p == '0' || *p == '#' || isdigit((unsigned char)*p))
                    p++;
                if (*p == 'd' || *p == 'i' || *p == 'u' || *p == 'o' || *p == 'x' || *p == 'X') {
                    valid = 1;
                    p++;
                    /* Ensure no further conversion specifiers */
                    while (*p) {
                        if (*p == '%' && *(p + 1) != '%') {
                            valid = 0;
                            break;
                        }
                        if (*p == '%')
                            p++;
                        p++;
                    }
                    break;
                } else {
                    valid = 0;
                    break;
                }
            }
            p++;
        }
    }

    if (valid) {
        snprintf(buf, buf_size, fmt, num);
    } else {
        snprintf(buf, buf_size, "%d ", num);
    }
}

/* C-x r N */
void do_number_rectangle(EditState *s, int start, const char *format)
{
    int line1, col1, line2, col2;
    int line, num;
    char num_str[64];
    const char *fmt = format;

    if (s->b->flags & BF_READONLY) {
        put_status(s, "Buffer is read-only");
        return;
    }

    if (get_rect_coords(s, &line1, &col1, &line2, &col2) < 0)
        return;

    if (start == NO_ARG || start <= 0)
        start = 1;

    if (!fmt || fmt[0] == '\0')
        fmt = "%d ";

    eb_start_log_group(s->b);
    for (line = line1, num = start; line <= line2; line++, num++) {
        int off1 = pad_line_to_col(s->b, line, col1);
        int off2 = eb_goto_pos(s->b, line, col2);

        if (off2 > off1) {
            eb_delete(s->b, off1, off2 - off1);
        }

        format_number_line(num_str, sizeof(num_str), fmt, num);
        int slen = strlen(num_str);
        if (slen > 0)
            eb_insert(s->b, off1, (u8 *)num_str, slen);
    }
    eb_end_log_group(s->b);

    s->offset = eb_goto_pos(s->b, line1, col1);
    put_status(s, "Numbered %d lines (%d..%d)", line2 - line1 + 1, start, num - 1);
}

static CmdDef rect_op_commands[] = {
    CMD0( KEY_CTRLXR('k'),  KEY_NONE,        "kill-rectangle", do_kill_rectangle)
    CMD0( KEY_CTRLXR('d'),  KEY_NONE,        "delete-rectangle", do_delete_rectangle)
    CMD0( KEY_CTRLXRM('w'), KEY_CTRLXR('w'), "copy-rectangle-as-kill", do_copy_rectangle_as_kill)
    CMD0( KEY_CTRLXR('y'),  KEY_NONE,        "yank-rectangle", do_yank_rectangle)
    CMD0( KEY_CTRLXR('o'),  KEY_NONE,        "open-rectangle", do_open_rectangle)
    CMD0( KEY_CTRLXR('c'),  KEY_NONE,        "clear-rectangle", do_clear_rectangle)
    CMD(  KEY_CTRLXR('t'),  KEY_NONE,        "string-rectangle\0s{String rectangle: }", do_string_rectangle)
    CMD(  KEY_CTRLXR('N'),  KEY_NONE,        "rectangle-number-lines\0i{Start number (default 1): }s{Format string (default %%d ): }", do_number_rectangle)
    /* Backwards-compatibility and Emacs aliases */
    CMD(  KEY_NONE,         KEY_NONE,        "string-insert-rectangle\0s{Insert String: }", do_string_rectangle)
    CMD0( KEY_NONE,         KEY_NONE,        "string-kill-rectangle", do_kill_rectangle)
    CMD_DEF_END,
};

static int rect_op_plugin_init(void)
{
    qe_register_cmd_table(rect_op_commands, NULL);
    return 0;
}

qe_module_init(rect_op_plugin_init);
