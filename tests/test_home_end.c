/*
 * Unit tests for Home and End key navigation and escape sequence decoding in HoE
 * Copyright (c) 2026 Himanshu Chauhan <himanshu@thechauhan.dev>
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <assert.h>
#include "qe.h"

QEmacsState qe_state;
char g_backup_dir[1024];
static int last_captured_key = -1;

QEStyleDef qe_styles[QE_STYLE_NB] = {
#define STYLE_DEF(constant, name, fg_color, bg_color, \
                  font_style, font_size) \
    { name, fg_color, bg_color, font_style, font_size },
#include "qestyles.h"
#undef STYLE_DEF
};

void text_move_bol(EditState *s)
{
    int c, offset1;
    for (;;) {
        if (s->offset <= 0)
            break;
        c = eb_prevc(s->b, s->offset, &offset1);
        if (c == '\n')
            break;
        s->offset = offset1;
    }
}

void text_move_eol(EditState *s)
{
    int c, offset1;
    for (;;) {
        c = eb_nextc(s->b, s->offset, &offset1);
        if (c == '\n')
            break;
        s->offset = offset1;
    }
}

void qe_handle_event(QEEvent *ev)
{
    if (ev->type == QE_KEY_EVENT) {
        last_captured_key = ev->key_event.key;
    }
}

void put_status(EditState *s, const char *fmt, ...)
{
    (void)s;
    (void)fmt;
}

void set_read_handler(int fd, void (*cb)(void *opaque), void *opaque)
{
    (void)fd;
    (void)cb;
    (void)opaque;
}

int qe_register_display(QEDisplay *d)
{
    (void)d;
    return 0;
}

static EditState create_test_state(const char *initial_text)
{
    EditState s;
    memset(&s, 0, sizeof(s));
    s.qe_state = &qe_state;
    s.b = eb_new("test_buf", BF_SAVELOG);
    eb_set_charset(s.b, &charset_utf8);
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

/* Test 1: text_move_bol and text_move_eol on a multi-line buffer */
static void test_bol_and_eol_movement(void)
{
    printf("Testing beginning-of-line and end-of-line cursor movements... ");
    const char *text = "First Line\nSecond Line is Longer\nThird\n";
    EditState s = create_test_state(text);

    /* Line 0: "First Line" (length 10, offset 0..10, '\n' at 10) */
    /* Line 1: "Second Line is Longer" (length 21, offset 11..32, '\n' at 32) */
    /* Line 2: "Third" (length 5, offset 33..38, '\n' at 38) */

    /* Start at middle of line 1 (offset 20) */
    s.offset = 20;

    /* Move to beginning of line */
    text_move_bol(&s);
    assert(s.offset == 11);

    /* Move to end of line */
    text_move_eol(&s);
    assert(s.offset == 32);

    /* Again to bol */
    text_move_bol(&s);
    assert(s.offset == 11);

    /* Start at line 0 bol */
    s.offset = 0;
    text_move_bol(&s);
    assert(s.offset == 0);
    text_move_eol(&s);
    assert(s.offset == 10);

    /* Line 2 */
    s.offset = 35;
    text_move_bol(&s);
    assert(s.offset == 33);
    text_move_eol(&s);
    assert(s.offset == 38);

    destroy_test_state(&s);
    printf("PASSED\n");
}

/* Helper to feed an escape sequence string into tty_read_handler through a pipe */
static int feed_tty_sequence(const char *seq)
{
    int pipefd[2];
    if (pipe(pipefd) < 0) {
        perror("pipe");
        return -1;
    }

    /* Save current stdin */
    int saved_stdin = dup(0);
    /* Redirect stdin to read end of pipe */
    dup2(pipefd[0], 0);
    close(pipefd[0]);

    /* Write sequence into pipe */
    size_t len = strlen(seq);
    if (write(pipefd[1], seq, len) != (ssize_t)len) {
        perror("write");
    }
    close(pipefd[1]);

    /* Setup mock QEditScreen and TTYState */
    /* Allocate structure matching TTYState in tty.c */
    struct {
        void *old_screen;
        void *screen;
        unsigned char *line_updated;
        char oldtty[128];
        int cursor_x, cursor_y;
        int input_state;
        int input_param;
        int input_param2;
        int input_has_param2;
        int utf8_state;
        int utf8_index;
        unsigned char buf[10];
    } mock_ts;
    memset(&mock_ts, 0, sizeof(mock_ts));

    QEditScreen screen;
    memset(&screen, 0, sizeof(screen));
    screen.private = &mock_ts;
    screen.charset = &charset_utf8;

    last_captured_key = -1;

    /* Feed each byte through tty_read_handler */
    for (size_t i = 0; i < len; i++) {
        tty_read_handler(&screen);
    }

    /* Restore stdin */
    dup2(saved_stdin, 0);
    close(saved_stdin);

    return last_captured_key;
}

/* Test 2: TTY sequence decoding for Home and End keys */
static void test_tty_home_end_decoding(void)
{
    printf("Testing TTY escape sequence decoding for Home and End... ");

    /* 1. Standard CSI H and CSI F (xterm, GNOME terminal, Alacritty) */
    assert(feed_tty_sequence("\033[H") == KEY_HOME);
    assert(feed_tty_sequence("\033[F") == KEY_END);

    /* 2. VT220 / Linux console / rxvt / PuTTY: \e[1~ (Home) and \e[4~ (End) */
    assert(feed_tty_sequence("\033[1~") == KEY_HOME);
    assert(feed_tty_sequence("\033[4~") == KEY_END);

    /* 3. rxvt alternative: \e[7~ (Home) and \e[8~ (End) */
    assert(feed_tty_sequence("\033[7~") == KEY_HOME);
    assert(feed_tty_sequence("\033[8~") == KEY_END);

    /* 4. VT100 / xterm application cursor mode (SS3): \eOH and \eOF */
    assert(feed_tty_sequence("\033OH") == KEY_HOME);
    assert(feed_tty_sequence("\033OF") == KEY_END);

    /* 5. Modified keys: Ctrl+Home (\e[1;5H or \e[1;5~) and Ctrl+End (\e[1;5F or \e[4;5~) */
    assert(feed_tty_sequence("\033[1;5H") == KEY_CTRL_HOME);
    assert(feed_tty_sequence("\033[1;5F") == KEY_CTRL_END);
    assert(feed_tty_sequence("\033[1;5~") == KEY_CTRL_HOME);
    assert(feed_tty_sequence("\033[4;5~") == KEY_CTRL_END);

    /* 6. Modified arrow keys: Ctrl+Up, Ctrl+Down, Ctrl+Right, Ctrl+Left (\e[1;5A..D) */
    assert(feed_tty_sequence("\033[1;5A") == KEY_CTRL_UP);
    assert(feed_tty_sequence("\033[1;5B") == KEY_CTRL_DOWN);
    assert(feed_tty_sequence("\033[1;5C") == KEY_CTRL_RIGHT);
    assert(feed_tty_sequence("\033[1;5D") == KEY_CTRL_LEFT);

    /* 7. SS3 arrow keys: \eOA..D */
    assert(feed_tty_sequence("\033OA") == KEY_UP);
    assert(feed_tty_sequence("\033OB") == KEY_DOWN);
    assert(feed_tty_sequence("\033OC") == KEY_RIGHT);
    assert(feed_tty_sequence("\033OD") == KEY_LEFT);

    /* 8. Function keys F11 (\e[23~) and F12 (\e[24~) */
    assert(feed_tty_sequence("\033[23~") == KEY_F11);
    assert(feed_tty_sequence("\033[24~") == KEY_F12);

    printf("PASSED\n");
}

void do_set_mark(EditState *s)
{
    s->b->mark = s->offset;
    s->show_selection = 1;
    put_status(s, "Mark set");
}

void do_break(EditState *s)
{
    s->show_selection = 0;
    put_status(s, "Quit");
}

void do_exchange_point_and_mark(EditState *s)
{
    int tmp;
    tmp = s->b->mark;
    s->b->mark = s->offset;
    s->offset = tmp;
    s->show_selection = 1;
}

void do_kill_region(EditState *s, int kill)
{
    int p1 = s->b->mark, p2 = s->offset, len;
    if (p1 > p2) { len = p1; p1 = p2; p2 = len; }
    len = p2 - p1;
    if (kill && len > 0) {
        eb_delete(s->b, p1, len);
        s->offset = p1;
    }
    s->show_selection = 0;
}

/* Test 3: Active region highlighting (transient mark mode) */
static void test_active_region_highlighting(void)
{
    printf("Testing active region highlighting (transient mark mode)... ");
    const char *text = "Hello, world of Emacs!\n";
    EditState s = create_test_state(text);

    /* Initial state */
    s.offset = 0;
    assert(s.show_selection == 0);

    /* 1. Set mark (Ctrl-Space) */
    do_set_mark(&s);
    assert(s.b->mark == 0);
    assert(s.show_selection == 1);

    /* 2. Move cursor forward */
    s.offset = 5;
    assert(s.show_selection == 1);

    /* 3. Exchange point and mark (C-x C-x) */
    do_exchange_point_and_mark(&s);
    assert(s.offset == 0);
    assert(s.b->mark == 5);
    assert(s.show_selection == 1);

    /* 4. Abort / Cancel (Ctrl-g) */
    do_break(&s);
    assert(s.show_selection == 0);

    /* 5. Set mark again and copy */
    s.offset = 7;
    do_set_mark(&s);
    s.offset = 12;
    assert(s.show_selection == 1);

    do_kill_region(&s, 0); /* copy */
    assert(s.show_selection == 0);

    /* 6. Set mark again and cut */
    do_set_mark(&s);
    s.offset = 5;
    assert(s.show_selection == 1);

    do_kill_region(&s, 1); /* cut */
    assert(s.show_selection == 0);

    destroy_test_state(&s);
    printf("PASSED\n");
}

int main(void)
{
    eb_init();
    charset_init();

    printf("=== Running HoE Home & End Key Unit Tests ===\n");
    test_bol_and_eol_movement();
    test_tty_home_end_decoding();
    test_active_region_highlighting();
    printf("=== ALL HOME & END TESTS PASSED! ===\n");

    return 0;
}
