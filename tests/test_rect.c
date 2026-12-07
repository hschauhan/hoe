/*
 * Unit tests for rectangle operations in HoE
 * Copyright (c) 2026 Himanshu Chauhan <himanshu@thechauhan.dev>
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "qe.h"

static char last_status[256];
QEmacsState qe_state;
char g_backup_dir[1024];

void qe_register_cmd_table(CmdDef *cmds, const char *mode)
{
    (void)cmds;
    (void)mode;
}

void put_status(EditState *s, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(last_status, sizeof(last_status), fmt, ap);
    va_end(ap);
}

static void get_buf_text(EditBuffer *b, char *dst, int max_len)
{
    int len = b->total_size;
    if (len >= max_len)
        len = max_len - 1;
    eb_read(b, 0, (u8 *)dst, len);
    dst[len] = '\0';
}

static EditState create_test_state(const char *initial_text, QECharset *charset)
{
    EditState s;
    memset(&s, 0, sizeof(s));
    s.qe_state = &qe_state;
    s.b = eb_new("test_buf", BF_SAVELOG);
    if (charset)
        eb_set_charset(s.b, charset);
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

static void test_kill_and_yank_rectangle(void)
{
    printf("Testing kill-rectangle and yank-rectangle... ");
    EditState s = create_test_state("1234567890\nabcdefghij\nABCDEFGHIJ\n", NULL);
    char out[256];

    /* Kill columns 2 to 5 across all 3 lines: "345", "cde", "CDE" */
    s.b->mark = eb_goto_pos(s.b, 0, 2);
    s.offset  = eb_goto_pos(s.b, 2, 5);

    do_kill_rectangle(&s);
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "1267890\nabfghij\nABFGHIJ\n") == 0);
    assert(s.offset == eb_goto_pos(s.b, 0, 2));

    /* Yank the killed rectangle at line 0 col 2 */
    do_yank_rectangle(&s);
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "1234567890\nabcdefghij\nABCDEFGHIJ\n") == 0);
    assert(s.offset == eb_goto_pos(s.b, 0, 2));

    destroy_test_state(&s);
    printf("PASSED\n");
}

static void test_copy_rectangle_as_kill(void)
{
    printf("Testing copy-rectangle-as-kill... ");
    EditState s = create_test_state("line1: foo bar\nline2: baz qux\n", NULL);
    char out[256];

    s.b->mark = eb_goto_pos(s.b, 0, 7);
    s.offset  = eb_goto_pos(s.b, 1, 10);

    /* Copy "foo" and "baz" */
    do_copy_rectangle_as_kill(&s);
    get_buf_text(s.b, out, sizeof(out));
    /* Buffer must remain completely unchanged */
    assert(strcmp(out, "line1: foo bar\nline2: baz qux\n") == 0);

    /* Now yank at line 0 col 0 */
    s.offset = eb_goto_pos(s.b, 0, 0);
    do_yank_rectangle(&s);
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "fooline1: foo bar\nbazline2: baz qux\n") == 0);

    destroy_test_state(&s);
    printf("PASSED\n");
}

static void test_delete_rectangle(void)
{
    printf("Testing delete-rectangle... ");
    EditState s = create_test_state("12345\nabcde\n", NULL);
    char out[256];

    /* First put known content in rectangle kill ring */
    EditState s_tmp = create_test_state("FOO\nBAR\n", NULL);
    s_tmp.b->mark = eb_goto_pos(s_tmp.b, 0, 0);
    s_tmp.offset  = eb_goto_pos(s_tmp.b, 1, 3);
    do_copy_rectangle_as_kill(&s_tmp);
    destroy_test_state(&s_tmp);

    /* Now delete cols 1 to 4 in s */
    s.b->mark = eb_goto_pos(s.b, 0, 1);
    s.offset  = eb_goto_pos(s.b, 1, 4);
    do_delete_rectangle(&s);
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "15\nae\n") == 0);

    /* Verify that delete did not overwrite the kill ring */
    s.offset = eb_goto_pos(s.b, 0, 0);
    do_yank_rectangle(&s);
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "FOO15\nBARae\n") == 0);

    destroy_test_state(&s);
    printf("PASSED\n");
}

static void test_clear_rectangle(void)
{
    printf("Testing clear-rectangle... ");
    EditState s = create_test_state("123456789\nabcdefghi\n", NULL);
    char out[256];

    s.b->mark = eb_goto_pos(s.b, 0, 2);
    s.offset  = eb_goto_pos(s.b, 1, 5);

    do_clear_rectangle(&s);
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "12   6789\nab   fghi\n") == 0);

    destroy_test_state(&s);
    printf("PASSED\n");
}

static void test_open_rectangle(void)
{
    printf("Testing open-rectangle... ");
    EditState s = create_test_state("12345\nabcde\n", NULL);
    char out[256];

    s.b->mark = eb_goto_pos(s.b, 0, 2);
    s.offset  = eb_goto_pos(s.b, 1, 5);

    do_open_rectangle(&s);
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "12   345\nab   cde\n") == 0);

    destroy_test_state(&s);
    printf("PASSED\n");
}

static void test_string_rectangle(void)
{
    printf("Testing string-rectangle... ");
    EditState s = create_test_state("123456\nabcdef\n", NULL);
    char out[256];

    /* Replace cols 2..4 with "ZZ" */
    s.b->mark = eb_goto_pos(s.b, 0, 2);
    s.offset  = eb_goto_pos(s.b, 1, 4);
    do_string_rectangle(&s, "ZZ");
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "12ZZ56\nabZZef\n") == 0);

    /* Zero-width string-rectangle: inserts without deleting */
    s.b->mark = eb_goto_pos(s.b, 0, 2);
    s.offset  = eb_goto_pos(s.b, 1, 2);
    do_string_rectangle(&s, "==");
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "12==ZZ56\nab==ZZef\n") == 0);

    destroy_test_state(&s);
    printf("PASSED\n");
}

static void test_rectangle_number_lines(void)
{
    printf("Testing rectangle-number-lines... ");
    EditState s = create_test_state("apple\nbanana\ncherry\n", NULL);
    char out[256];

    /* Zero-width rectangle at col 0, numbered starting at 1 with "%d. " */
    s.b->mark = eb_goto_pos(s.b, 0, 0);
    s.offset  = eb_goto_pos(s.b, 2, 0);

    do_number_rectangle(&s, 1, "%d. ");
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "1. apple\n2. banana\n3. cherry\n") == 0);

    /* Format string safety test: invalid specifier falls back to "%d " */
    EditState s2 = create_test_state("alpha\nbeta\n", NULL);
    s2.b->mark = eb_goto_pos(s2.b, 0, 0);
    s2.offset  = eb_goto_pos(s2.b, 1, 0);
    do_number_rectangle(&s2, 10, "%s%n");
    get_buf_text(s2.b, out, sizeof(out));
    assert(strcmp(out, "10 alpha\n11 beta\n") == 0);
    destroy_test_state(&s2);

    destroy_test_state(&s);
    printf("PASSED\n");
}

static void test_short_lines_and_padding(void)
{
    printf("Testing short lines padding... ");
    /* Line 1 is short (only 2 chars) */
    EditState s = create_test_state("1234567890\nab\nABCDEF\n", NULL);
    char out[256];

    s.b->mark = eb_goto_pos(s.b, 0, 3);
    s.offset  = eb_goto_pos(s.b, 2, 6);

    do_kill_rectangle(&s);
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "1237890\nab\nABC\n") == 0);

    /* Yank on a fresh buffer to check that line 1 got 3 spaces */
    EditState s_yank = create_test_state("", NULL);
    s_yank.offset = 0;
    do_yank_rectangle(&s_yank);
    get_buf_text(s_yank.b, out, sizeof(out));
    assert(strcmp(out, "456\n   \nDEF") == 0);

    destroy_test_state(&s);
    destroy_test_state(&s_yank);
    printf("PASSED\n");
}

static void test_yank_past_eof(void)
{
    printf("Testing yank past EOF... ");
    EditState s = create_test_state("single line\n", NULL);
    char out[256];

    /* Prepare a 3-line rectangle in kill ring */
    EditState s_src = create_test_state("AAA\nBBB\nCCC\n", NULL);
    s_src.b->mark = eb_goto_pos(s_src.b, 0, 0);
    s_src.offset  = eb_goto_pos(s_src.b, 2, 3);
    do_copy_rectangle_as_kill(&s_src);
    destroy_test_state(&s_src);

    /* Yank at line 0 col 5 */
    s.offset = eb_goto_pos(s.b, 0, 5);
    do_yank_rectangle(&s);
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "singlAAAe line\n     BBB\n     CCC") == 0);

    destroy_test_state(&s);
    printf("PASSED\n");
}

static void test_readonly_protection(void)
{
    printf("Testing readonly protection... ");
    EditState s = create_test_state("12345\nabcde\n", NULL);
    char out[256];

    s.b->flags |= BF_READONLY;
    s.b->mark = eb_goto_pos(s.b, 0, 1);
    s.offset  = eb_goto_pos(s.b, 1, 4);

    do_kill_rectangle(&s);
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "12345\nabcde\n") == 0);

    do_delete_rectangle(&s);
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "12345\nabcde\n") == 0);

    do_clear_rectangle(&s);
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "12345\nabcde\n") == 0);

    do_open_rectangle(&s);
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "12345\nabcde\n") == 0);

    do_string_rectangle(&s, "ZZ");
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "12345\nabcde\n") == 0);

    do_number_rectangle(&s, 1, "%d ");
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "12345\nabcde\n") == 0);

    destroy_test_state(&s);
    printf("PASSED\n");
}

static void test_utf8_rectangle(void)
{
    printf("Testing UTF-8 multi-byte rectangle... ");
    /* Greek letters: α β γ δ ε (each 2 bytes in UTF-8) */
    EditState s = create_test_state("αβγδε123\nαβγδε456\n", &charset_utf8);
    char out[256];

    /* Kill columns 2 to 4 (chars γ and δ) */
    s.b->mark = eb_goto_pos(s.b, 0, 2);
    s.offset  = eb_goto_pos(s.b, 1, 4);

    do_kill_rectangle(&s);
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "αβε123\nαβε456\n") == 0);

    /* Yank it back at column 2 */
    s.offset = eb_goto_pos(s.b, 0, 2);
    do_yank_rectangle(&s);
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "αβγδε123\nαβγδε456\n") == 0);

    destroy_test_state(&s);
    printf("PASSED\n");
}

static void test_atomic_undo_rectangle_number_lines(void)
{
    printf("Testing atomic undo of rectangle-number-lines... ");
    const char *orig = "item one\nitem two\nitem three\nitem four\nitem five\n";
    EditState s = create_test_state(orig, NULL);
    char out[256];

    /* Zero-width rectangle at column 0 across lines 0 to 4 */
    s.b->mark = eb_goto_pos(s.b, 0, 0);
    s.offset  = eb_goto_pos(s.b, 4, 0);

    do_number_rectangle(&s, 1, "%d. ");
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "1. item one\n2. item two\n3. item three\n4. item four\n5. item five\n") == 0);

    /* Undo ONCE: the entire 5-line block MUST be reverted atomically in one step! */
    do_undo(&s);
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, orig) == 0);

    destroy_test_state(&s);
    printf("PASSED\n");
}

static void test_atomic_undo_string_and_kill(void)
{
    printf("Testing atomic undo of string-rectangle and kill-rectangle... ");
    const char *orig = "123456\nabcdef\nABCDEF\n";
    EditState s = create_test_state(orig, NULL);
    char out[256];

    /* String rectangle on lines 0 to 2, cols 2 to 4 */
    s.b->mark = eb_goto_pos(s.b, 0, 2);
    s.offset  = eb_goto_pos(s.b, 2, 4);
    do_string_rectangle(&s, "ZZ");
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "12ZZ56\nabZZef\nABZZEF\n") == 0);

    /* Undo once: restores whole block */
    do_undo(&s);
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, orig) == 0);

    /* Kill rectangle on lines 0 to 2, cols 1 to 4 */
    s.b->mark = eb_goto_pos(s.b, 0, 1);
    s.offset  = eb_goto_pos(s.b, 2, 4);
    do_kill_rectangle(&s);
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "156\naef\nAEF\n") == 0);

    /* Undo once: restores whole killed block */
    do_undo(&s);
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, orig) == 0);

    destroy_test_state(&s);
    printf("PASSED\n");
}

static void test_atomic_undo_yank_clear_open(void)
{
    printf("Testing atomic undo of yank, clear, and open rectangle... ");
    const char *orig = "123456\nabcdef\nABCDEF\n";
    EditState s = create_test_state(orig, NULL);
    char out[256];

    /* Clear rectangle */
    s.b->mark = eb_goto_pos(s.b, 0, 1);
    s.offset  = eb_goto_pos(s.b, 2, 4);
    do_clear_rectangle(&s);
    do_undo(&s);
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, orig) == 0);

    /* Open rectangle */
    s.b->mark = eb_goto_pos(s.b, 0, 1);
    s.offset  = eb_goto_pos(s.b, 2, 4);
    do_open_rectangle(&s);
    do_undo(&s);
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, orig) == 0);

    /* Yank rectangle */
    EditState s_src = create_test_state("XX\nYY\nZZ\n", NULL);
    s_src.b->mark = eb_goto_pos(s_src.b, 0, 0);
    s_src.offset  = eb_goto_pos(s_src.b, 2, 2);
    do_copy_rectangle_as_kill(&s_src);
    destroy_test_state(&s_src);

    s.offset = eb_goto_pos(s.b, 0, 2);
    do_yank_rectangle(&s);
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, "12XX3456\nabYYcdef\nABZZCDEF\n") == 0);

    /* Undo yank atomically in a single step */
    do_undo(&s);
    get_buf_text(s.b, out, sizeof(out));
    assert(strcmp(out, orig) == 0);

    destroy_test_state(&s);
    printf("PASSED\n");
}

int main(void)
{
    eb_init();
    charset_init();

    printf("=== Running HoE Rectangle Operations Unit Tests ===\n");
    test_kill_and_yank_rectangle();
    test_copy_rectangle_as_kill();
    test_delete_rectangle();
    test_clear_rectangle();
    test_open_rectangle();
    test_string_rectangle();
    test_rectangle_number_lines();
    test_short_lines_and_padding();
    test_yank_past_eof();
    test_readonly_protection();
    test_utf8_rectangle();
    test_atomic_undo_rectangle_number_lines();
    test_atomic_undo_string_and_kill();
    test_atomic_undo_yank_clear_open();
    printf("=== ALL TESTS PASSED! ===\n");
    return 0;
}
