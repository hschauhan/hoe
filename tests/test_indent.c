/*
 * Unit tests for C and Python indentation and electric keys in HoE
 * Copyright (c) 2026 Himanshu Chauhan <himanshu@thechauhan.dev>
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "qe.h"

QEmacsState qe_state;
char g_backup_dir[1024];
int g_highlight_over_margin = 0;
int g_margin_size = 80;
ModeDef text_mode;

void qe_register_cmd_table(CmdDef *cmds, const char *mode)
{
    (void)cmds;
    (void)mode;
}

void qe_register_mode(ModeDef *m)
{
    (void)m;
}

int text_mode_init(EditState *s, ModeSavedData *saved_data)
{
    (void)s;
    (void)saved_data;
    return 0;
}

#include <stdarg.h>

static char last_status[256];

void put_status(EditState *s, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(last_status, sizeof(last_status), fmt, ap);
    va_end(ap);
}

void set_colorize_func(EditState *s, ColorizeFunc colorize_func)
{
    s->colorize_func = colorize_func;
}

void do_char(EditState *s, int key)
{
    if (s->b->flags & BF_READONLY)
        return;
    unsigned char buf[4];
    buf[0] = (unsigned char)key;
    eb_insert(s->b, s->offset, buf, 1);
    s->offset++;
}

int get_colorized_line(EditState *s, unsigned int *buf, int buf_size,
                       int offset1, int line_num)
{
    int offset = eb_goto_pos(s->b, line_num, 0);
    int len = eb_get_line(s->b, buf, buf_size - 1, &offset);
    buf[len] = '\n';
    int colorize_state = 0;
    if (s->colorize_func)
        s->colorize_func(buf, len, &colorize_state, 1);
    return len;
}

static void get_buf_text(EditBuffer *b, char *dst, int max_len)
{
    int len = b->total_size;
    if (len >= max_len)
        len = max_len - 1;
    eb_read(b, 0, (u8 *)dst, len);
    dst[len] = '\0';
}

static EditState create_test_state(const char *initial_text, ColorizeFunc col_func)
{
    EditState s;
    memset(&s, 0, sizeof(s));
    s.qe_state = &qe_state;
    s.b = eb_new("test_buf", BF_SAVELOG);
    s.indent_size = 4;
    s.tab_size = 8;
    s.indent_tabs_mode = 0; /* use spaces for indentation */
    s.colorize_func = col_func;
    if (initial_text) {
        eb_insert(s.b, 0, (u8 *)initial_text, strlen(initial_text));
    }
    log_reset(s.b);
    s.offset = 0;
    s.b->mark = 0;
    return s;
}

static void destroy_test_state(EditState *s)
{
    if (s->b) {
        eb_free(s->b);
        s->b = NULL;
    }
}

/* Test 1: Typing semicolon at end of line in C mode retains cursor after semicolon */
static void test_c_electric_semicolon(void)
{
    printf("Testing C electric semicolon preserves cursor position... ");
    const char *code = "int main(void)\n{\n    int a = 1\n}\n";
    EditState s = create_test_state(code, c_colorize_line);
    char out[256];

    /* Put cursor right after '1' on line 2 */
    s.offset = eb_goto_pos(s.b, 2, 13); /* "    int a = 1" has length 13 */

    do_c_electric(&s, ';');

    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "int main(void)\n{\n    int a = 1;\n}\n") == 0);

    /* Cursor must be right after ';' (offset 14 on line 2) */
    int expected_offset = eb_goto_pos(s.b, 2, 14);
    assert(s.offset == expected_offset);

    destroy_test_state(&s);
    printf("PASSED\n");
}

/* Test 2: Typing semicolon on under-indented line adjusts cursor with re-indentation */
static void test_c_electric_semicolon_reindent(void)
{
    printf("Testing C electric semicolon with line re-indentation... ");
    const char *code = "int main(void)\n{\n  int a = 1\n}\n";
    EditState s = create_test_state(code, c_colorize_line);
    char out[256];

    /* Line 2 has 2 spaces indent instead of 4: "  int a = 1" (length 11) */
    s.offset = eb_goto_pos(s.b, 2, 11);

    do_c_electric(&s, ';');

    get_buf_text(s.b, out, sizeof(out));
    /* Line should be re-indented to 4 spaces and have ';' */
    assert(strcmp(out, "int main(void)\n{\n    int a = 1;\n}\n") == 0);

    /* Cursor should track the end of line after ';' */
    int expected_offset = eb_goto_pos(s.b, 2, 14);
    assert(s.offset == expected_offset);

    destroy_test_state(&s);
    printf("PASSED\n");
}

/* Test 3: Typing colon in C mode preserves cursor */
static void test_c_electric_colon(void)
{
    printf("Testing C electric colon preserves cursor position... ");
    const char *code = "void f(void)\n{\n    switch (x) {\n    case 1\n    }\n}\n";
    EditState s = create_test_state(code, c_colorize_line);
    char out[256];

    /* Put cursor after "case 1" */
    s.offset = eb_goto_pos(s.b, 3, 10);

    do_c_electric(&s, ':');

    get_buf_text(s.b, out, sizeof(out));
    /* Case label reindents to block level */
    int line, col;
    eb_get_pos(s.b, &line, &col, s.offset);
    assert(line == 3);
    /* Cursor must be immediately after ':' */
    int prev_offset;
    int prev_c = eb_prevc(s.b, s.offset, &prev_offset);
    assert(prev_c == ':');

    destroy_test_state(&s);
    printf("PASSED\n");
}

/* Test 4: Indent command with cursor in code preserves cursor */
static void test_c_indent_in_code(void)
{
    printf("Testing C indent command with cursor in code... ");
    const char *code = "int main(void)\n{\n    int a = 1;\n}\n";
    EditState s = create_test_state(code, c_colorize_line);

    /* Cursor at 'a' (col 8) */
    s.offset = eb_goto_pos(s.b, 2, 8);

    do_c_indent(&s);

    /* Cursor must remain at 'a' (col 8), not jump to col 4 or 0 */
    assert(s.offset == eb_goto_pos(s.b, 2, 8));

    destroy_test_state(&s);
    printf("PASSED\n");
}

/* Test 5: Indent command with cursor in leading whitespace moves to indent column */
static void test_c_indent_in_whitespace(void)
{
    printf("Testing C indent command with cursor in leading whitespace... ");
    const char *code = "int main(void)\n{\n    int a = 1;\n}\n";
    EditState s = create_test_state(code, c_colorize_line);

    /* Cursor at col 1 (inside the 4 leading spaces) */
    s.offset = eb_goto_pos(s.b, 2, 1);

    do_c_indent(&s);

    /* Cursor should advance to first non-space character (col 4) */
    assert(s.offset == eb_goto_pos(s.b, 2, 4));

    destroy_test_state(&s);
    printf("PASSED\n");
}

/* Test 6: Python electric colon preserves cursor */
static void test_py_electric_colon(void)
{
    printf("Testing Python electric colon preserves cursor position... ");
    const char *code = "def foo()\n    pass\n";
    EditState s = create_test_state(code, py_colorize_line);
    char out[256];

    /* Put cursor after ')' on line 0 */
    s.offset = eb_goto_pos(s.b, 0, 9);

    do_py_electric(&s, ':');

    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "def foo():\n    pass\n") == 0);
    assert(s.offset == eb_goto_pos(s.b, 0, 10));

    destroy_test_state(&s);
    printf("PASSED\n");
}

/* Test 7: Readonly buffer protection */
static void test_indent_readonly(void)
{
    printf("Testing indentation readonly protection... ");
    const char *code = "int main(void)\n{\n    int a = 1\n}\n";
    EditState s = create_test_state(code, c_colorize_line);
    s.b->flags |= BF_READONLY;
    char out[256];

    s.offset = eb_goto_pos(s.b, 2, 13);

    do_c_electric(&s, ';');

    get_buf_text(s.b, out, sizeof(out));
    /* Buffer must remain completely unchanged */
    assert(strcmp(out, code) == 0);
    assert(s.offset == eb_goto_pos(s.b, 2, 13));

    do_c_indent(&s);
    assert(strcmp(out, code) == 0);
    assert(s.offset == eb_goto_pos(s.b, 2, 13));

    destroy_test_state(&s);
    printf("PASSED\n");
}

/* Test 8: Linux kernel style inline assembly indentation */
static void test_linux_asm_indent(void)
{
    printf("Testing Linux kernel style inline assembly indentation... ");
    const char *code = "void f(void)\n{\n\t__asm__ volatile(\n\"ecall\"\n: \"+r\"(a0)\n: \"memory\");\n}\n";
    EditState s = create_test_state(code, c_colorize_line);
    s.indent_size = 8;
    s.tab_size = 8;
    s.indent_tabs_mode = 1;

    /* Indent line 3: "ecall" */
    s.offset = eb_goto_pos(s.b, 3, 0);
    do_c_indent(&s);

    /* Indent line 4: : "+r"(a0) */
    s.offset = eb_goto_pos(s.b, 4, 0);
    do_c_indent(&s);

    /* Indent line 5: : "memory"); */
    s.offset = eb_goto_pos(s.b, 5, 0);
    do_c_indent(&s);

    char out[256];
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "void f(void)\n{\n\t__asm__ volatile(\n\t\t\"ecall\"\n\t\t: \"+r\"(a0)\n\t\t: \"memory\");\n}\n") == 0);

    destroy_test_state(&s);
    printf("PASSED\n");
}

/* Test 9: Linux kernel style goto label placed at column 0 */
static void test_linux_goto_label(void)
{
    printf("Testing Linux kernel style goto label placed at column 0... ");
    const char *code = "void f(void)\n{\n\tif (err)\n\t\tgoto out;\n\tout:\n\treturn;\n}\n";
    EditState s = create_test_state(code, c_colorize_line);
    s.indent_size = 8;
    s.tab_size = 8;
    s.indent_tabs_mode = 1;

    /* Indent line 4: "out:" */
    s.offset = eb_goto_pos(s.b, 4, 1);
    do_c_indent(&s);

    char out[256];
    get_buf_text(s.b, out, sizeof(out));
    assert(strstr(out, "\nout:\n") != NULL);

    destroy_test_state(&s);
    printf("PASSED\n");
}

int main(void)
{
    eb_init();
    charset_init();

    printf("=== Running HoE Indentation & Electric Key Unit Tests ===\n");
    test_c_electric_semicolon();
    test_c_electric_semicolon_reindent();
    test_c_electric_colon();
    test_c_indent_in_code();
    test_c_indent_in_whitespace();
    test_py_electric_colon();
    test_indent_readonly();
    test_linux_asm_indent();
    test_linux_goto_label();
    printf("=== ALL INDENTATION TESTS PASSED! ===\n");

    return 0;
}
