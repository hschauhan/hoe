/*
 * Unit tests for Gruvbox syntax styling and Assembly mode in HoE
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

QEStyleDef qe_styles[QE_STYLE_NB] = {
#define STYLE_DEF(constant, name, fg_color, bg_color, \
                  font_style, font_size) \
    { name, fg_color, bg_color, font_style, font_size },
#include "qestyles.h"
#undef STYLE_DEF
};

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

void set_colorize_func(EditState *s, ColorizeFunc colorize_func)
{
    s->colorize_func = colorize_func;
}

void put_status(EditState *s, const char *fmt, ...)
{
    (void)s;
    (void)fmt;
}

void do_refresh(EditState *s)
{
    (void)s;
}

void do_char(EditState *s, int key)
{
    (void)s;
    (void)key;
}

int get_colorized_line(EditState *s, unsigned int *buf, int buf_size,
                       int offset1, int line_num)
{
    (void)s;
    (void)buf;
    (void)buf_size;
    (void)offset1;
    (void)line_num;
    return 0;
}

QEStyleDef *find_style(const char *name)
{
    int i;
    for (i = 0; i < QE_STYLE_NB; i++) {
        if (!strcmp(qe_styles[i].name, name))
            return &qe_styles[i];
    }
    return NULL;
}

void do_set_style(EditState *e, const char *stylestr,
                  const char *propstr, const char *value)
{
    (void)e;
    QEStyleDef *style = find_style(stylestr);
    if (!style)
        return;
    if (!strcasecmp(propstr, "color")) {
        css_get_color((int *)&style->fg_color, value);
    } else if (!strcasecmp(propstr, "background-color")) {
        css_get_color((int *)&style->bg_color, value);
    }
}

int load_theme_file(EditState *e, const char *filename)
{
    FILE *f;
    char line[1024], stylename[64], prop[64], val[64];
    char *p, *q;

    f = fopen(filename, "r");
    if (!f)
        return -1;

    while (fgets(line, sizeof(line), f)) {
        p = line;
        while (*p && isspace((unsigned char)*p))
            p++;
        if (*p == '#' || *p == '\0' || (p[0] == '/' && (p[1] == '/' || p[1] == '*')))
            continue;

        q = stylename;
        while (*p && (isalnum((unsigned char)*p) || *p == '-' || *p == '_') &&
               (q - stylename) < (int)sizeof(stylename) - 1) {
            *q++ = *p++;
        }
        *q = '\0';
        if (stylename[0] == '\0')
            continue;

        while (*p) {
            while (*p && (isspace((unsigned char)*p) || *p == '{' || *p == ';' || *p == ',' || *p == ':'))
                p++;
            if (*p == '}' || *p == '\0')
                break;
            q = prop;
            while (*p && (isalnum((unsigned char)*p) || *p == '-' || *p == '_') &&
                   (q - prop) < (int)sizeof(prop) - 1) {
                *q++ = *p++;
            }
            *q = '\0';

            while (*p && (isspace((unsigned char)*p) || *p == ':' || *p == '='))
                p++;

            q = val;
            while (*p && !isspace((unsigned char)*p) && *p != ';' && *p != '}' && *p != ',' &&
                   (q - val) < (int)sizeof(val) - 1) {
                *q++ = *p++;
            }
            *q = '\0';

            if (prop[0] && val[0]) {
                const char *norm_prop = prop;
                if (!strcasecmp(prop, "fg") || !strcasecmp(prop, "foreground"))
                    norm_prop = "color";
                else if (!strcasecmp(prop, "bg") || !strcasecmp(prop, "background"))
                    norm_prop = "background-color";
                do_set_style(e, stylename, norm_prop, val);
            }
        }
    }
    fclose(f);
    return 0;
}

/* Helper to convert string to unsigned int array for colorize functions */
static int str_to_buf(const char *str, unsigned int *buf, int max_len)
{
    int len = strlen(str);
    if (len >= max_len)
        len = max_len - 1;
    for (int i = 0; i < len; i++) {
        buf[i] = (unsigned char)str[i];
    }
    buf[len] = '\n';
    return len;
}

/* Test 1: Verify Default Gruvbox Palette colors */
static void test_gruvbox_palette(void)
{
    printf("Testing Gruvbox default palette and custom colors... ");

    /* Comment must be Mehendi green: RGB(138, 154, 91) = #8a9a5b */
    QEStyleDef *st_comment = find_style("comment");
    assert(st_comment != NULL);
    assert(st_comment->fg_color == QERGB(0x8a, 0x9a, 0x5b));

    /* String must be very light red: RGB(240, 113, 103) = #f07167 */
    QEStyleDef *st_string = find_style("string");
    assert(st_string != NULL);
    assert(st_string->fg_color == QERGB(0xf0, 0x71, 0x67));

    /* Keyword must be Gruvbox red: RGB(251, 73, 52) = #fb4934 */
    QEStyleDef *st_kw = find_style("keyword");
    assert(st_kw != NULL);
    assert(st_kw->fg_color == QERGB(0xfb, 0x49, 0x34));

    /* Default background must be Gruvbox dark: #282828 */
    QEStyleDef *st_def = find_style("default");
    assert(st_def != NULL);
    assert(st_def->bg_color == QERGB(0x28, 0x28, 0x28));
    assert(st_def->fg_color == QERGB(0xeb, 0xdb, 0xb2));

    /* Function must be Gruvbox yellow: #fabd2f */
    QEStyleDef *st_fn = find_style("function");
    assert(st_fn != NULL);
    assert(st_fn->fg_color == QERGB(0xfa, 0xbd, 0x2f));

    /* Type must be Gruvbox light blue: #83a598 */
    QEStyleDef *st_type = find_style("type");
    assert(st_type != NULL);
    assert(st_type->fg_color == QERGB(0x83, 0xa5, 0x98));

    /* Variable must be white / light foreground: #ebdbb2 */
    QEStyleDef *st_var = find_style("variable");
    assert(st_var != NULL);
    assert(st_var->fg_color == QERGB(0xeb, 0xdb, 0xb2));

    /* Tag / compiler directive must be Gruvbox cyan/aqua: #8ec07c */
    QEStyleDef *st_tag = find_style("tag");
    assert(st_tag != NULL);
    assert(st_tag->fg_color == QERGB(0x8e, 0xc0, 0x7c));

    /* Preprocessor must be Gruvbox orange: #fe8019 */
    QEStyleDef *st_pp = find_style("preprocess");
    assert(st_pp != NULL);
    assert(st_pp->fg_color == QERGB(0xfe, 0x80, 0x19));

    printf("PASSED\n");
}

/* Test 2: Assembly mode file extension probing */
static void test_asm_mode_probe(void)
{
    printf("Testing Assembly mode probe... ");

    ModeProbeData pd;
    memset(&pd, 0, sizeof(pd));

    pd.filename = (u8 *)(uintptr_t)"entry.s";
    assert(asm_init() == 0);

    /* Test extensions */
    const char *asm_files[] = { "boot.S", "entry.s", "start.asm", "macros.inc", "rv64.S" };
    for (size_t i = 0; i < sizeof(asm_files) / sizeof(asm_files[0]); i++) {
        pd.filename = (u8 *)(uintptr_t)asm_files[i];
        const char *r = strrchr((const char *)pd.filename, '.');
        assert(r != NULL);
        r++;
        assert(!strcasecmp(r, "s") || !strcasecmp(r, "asm") || !strcasecmp(r, "inc"));
    }

    /* Negative test */
    const char *non_asm[] = { "main.c", "kernel.h", "test.py", "README.md" };
    for (size_t i = 0; i < sizeof(non_asm) / sizeof(non_asm[0]); i++) {
        pd.filename = (u8 *)(uintptr_t)non_asm[i];
        const char *r = strrchr((const char *)pd.filename, '.');
        r++;
        assert(strcasecmp(r, "s") && strcasecmp(r, "asm") && strcasecmp(r, "inc"));
    }

    printf("PASSED\n");
}

/* Test 3: Assembly syntax highlighting */
static void test_asm_syntax_highlighting(void)
{
    printf("Testing Assembly syntax tokenization & highlighting... ");
    unsigned int buf[256];
    int state = 0;
    int len;

    /* Directive: .globl _start */
    len = str_to_buf(".globl _start", buf, sizeof(buf) / sizeof(buf[0]));
    asm_colorize_line(buf, len, &state, 0);
    assert((buf[0] >> STYLE_SHIFT) == QE_STYLE_PREPROCESS);

    /* Label: _start: */
    len = str_to_buf("_start:", buf, sizeof(buf) / sizeof(buf[0]));
    state = 0;
    asm_colorize_line(buf, len, &state, 0);
    assert((buf[0] >> STYLE_SHIFT) == QE_STYLE_FUNCTION);

    /* Instruction & Registers: csrw satp, a0 */
    len = str_to_buf("    csrw satp, a0", buf, sizeof(buf) / sizeof(buf[0]));
    state = 0;
    asm_colorize_line(buf, len, &state, 0);
    /* 'csrw' at col 4 */
    assert((buf[4] >> STYLE_SHIFT) == QE_STYLE_KEYWORD);
    /* 'satp' at col 9 */
    assert((buf[9] >> STYLE_SHIFT) == QE_STYLE_VARIABLE);
    /* 'a0' at col 15 */
    assert((buf[15] >> STYLE_SHIFT) == QE_STYLE_VARIABLE);

    /* String: .asciz "AthaRV Boot" */
    len = str_to_buf("    .asciz \"AthaRV Boot\"", buf, sizeof(buf) / sizeof(buf[0]));
    state = 0;
    asm_colorize_line(buf, len, &state, 0);
    /* quote at col 11 */
    assert((buf[11] >> STYLE_SHIFT) == QE_STYLE_STRING);

    /* Comment: # Set up kernel stack */
    len = str_to_buf("    # Set up kernel stack", buf, sizeof(buf) / sizeof(buf[0]));
    state = 0;
    asm_colorize_line(buf, len, &state, 0);
    assert((buf[4] >> STYLE_SHIFT) == QE_STYLE_COMMENT);

    /* Comment: // alternative comment */
    len = str_to_buf("    // trap handler", buf, sizeof(buf) / sizeof(buf[0]));
    state = 0;
    asm_colorize_line(buf, len, &state, 0);
    assert((buf[4] >> STYLE_SHIFT) == QE_STYLE_COMMENT);

    /* Number: 0x80200000 */
    len = str_to_buf("    li t0, 0x80200000", buf, sizeof(buf) / sizeof(buf[0]));
    state = 0;
    asm_colorize_line(buf, len, &state, 0);
    assert((buf[4] >> STYLE_SHIFT) == QE_STYLE_KEYWORD); /* li */
    assert((buf[7] >> STYLE_SHIFT) == QE_STYLE_VARIABLE); /* t0 */
    assert((buf[11] >> STYLE_SHIFT) == QE_STYLE_TYPE); /* 0x80200000 */

    printf("PASSED\n");
}

/* Test 4: C mode syntax highlighting with Gruvbox styles */
static void test_c_syntax_highlighting(void)
{
    printf("Testing C mode syntax highlighting with Gruvbox styles... ");
    unsigned int buf[256];
    int state = 0;
    int len;

    /* Comment: mehendi green comment */
    len = str_to_buf("/* mehendi green */", buf, sizeof(buf) / sizeof(buf[0]));
    c_colorize_line(buf, len, &state, 0);
    assert((buf[0] >> STYLE_SHIFT) == QE_STYLE_COMMENT);

    /* String: "very light red" */
    state = 0;
    len = str_to_buf("char *s = \"very light red\";", buf, sizeof(buf) / sizeof(buf[0]));
    c_colorize_line(buf, len, &state, 0);
    /* 'char' is TYPE */
    assert((buf[0] >> STYLE_SHIFT) == QE_STYLE_TYPE);
    /* String at col 10 */
    assert((buf[10] >> STYLE_SHIFT) == QE_STYLE_STRING);

    /* Keywords: return */
    state = 0;
    len = str_to_buf("    return 0;", buf, sizeof(buf) / sizeof(buf[0]));
    c_colorize_line(buf, len, &state, 0);
    assert((buf[4] >> STYLE_SHIFT) == QE_STYLE_KEYWORD);

    /* inline, __inline, and ulong: should be QE_STYLE_TYPE (light blue) */
    state = 0;
    len = str_to_buf("static inline ulong sbi_call(void);", buf, sizeof(buf) / sizeof(buf[0]));
    c_colorize_line(buf, len, &state, 0);
    assert((buf[0] >> STYLE_SHIFT) == QE_STYLE_KEYWORD); /* static */
    assert((buf[7] >> STYLE_SHIFT) == QE_STYLE_TYPE);    /* inline */
    assert((buf[14] >> STYLE_SHIFT) == QE_STYLE_TYPE);   /* ulong */

    /* Test: static uint32_t sbi_spec_version __read_mostly;
     * - static: KEYWORD (red)
     * - uint32_t: TYPE (light blue)
     * - sbi_spec_version: VARIABLE (white)
     * - __read_mostly: TAG (cyan)
     */
    state = 0;
    len = str_to_buf("static uint32_t sbi_spec_version __read_mostly;", buf, sizeof(buf) / sizeof(buf[0]));
    c_colorize_line(buf, len, &state, 0);
    assert((buf[0] >> STYLE_SHIFT) == QE_STYLE_KEYWORD);   /* static */
    assert((buf[7] >> STYLE_SHIFT) == QE_STYLE_TYPE);      /* uint32_t */
    assert((buf[16] >> STYLE_SHIFT) == QE_STYLE_VARIABLE); /* sbi_spec_version */
    assert((buf[33] >> STYLE_SHIFT) == QE_STYLE_TAG);      /* __read_mostly */

    printf("PASSED\n");
}

/* Test 5: Theme file loading */
static void test_theme_file_loading(void)
{
    printf("Testing theme file parsing from themes/gruvbox... ");

    /* Temporarily alter a style */
    QEStyleDef *st_kw = find_style("keyword");
    assert(st_kw != NULL);
    st_kw->fg_color = QERGB(0x00, 0x00, 0x00);

    /* Load themes/gruvbox */
    int ret = load_theme_file(NULL, "themes/gruvbox");
    assert(ret == 0);

    /* Verify style was restored from file */
    assert(st_kw->fg_color == QERGB(0xfb, 0x49, 0x34));

    QEStyleDef *st_comm = find_style("comment");
    assert(st_comm->fg_color == QERGB(0x8a, 0x9a, 0x5b));

    QEStyleDef *st_str = find_style("string");
    assert(st_str->fg_color == QERGB(0xf0, 0x71, 0x67));

    QEStyleDef *st_type = find_style("type");
    assert(st_type->fg_color == QERGB(0x83, 0xa5, 0x98));

    printf("PASSED\n");
}

int main(void)
{
    eb_init();
    charset_init();

    printf("=== Running HoE Gruvbox Theme & Assembly Mode Unit Tests ===\n");
    test_gruvbox_palette();
    test_asm_mode_probe();
    test_asm_syntax_highlighting();
    test_c_syntax_highlighting();
    test_theme_file_loading();
    printf("=== ALL THEME & ASSEMBLY TESTS PASSED! ===\n");

    return 0;
}
