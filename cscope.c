/*
 * cscope mode for QEmacs.
 * Copyright (c) 2020 Himanshu Chauhan <himanshu@thechauhan.dev>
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
#include <pwd.h>
#include <string.h>
#include <libgen.h>
#include <unistd.h>
#include <errno.h>

#define PRETTY_WRITE 1

typedef struct CscopeOutput {
    char file[1024];
    int line;
    char sym[256];
    char context[1024];
} CscopeOutput;

typedef struct CscopeMark {
    EditBuffer *b;
    int offset;
} CscopeMark;

typedef struct CscopeMarkStack {
#define CSCOPE_STACK_SZ		1024
    int index;
    CscopeMark stack[CSCOPE_STACK_SZ];
} CscopeMarkStack;

typedef struct CscopeState {
    EditState *os;
    int op;
    char *sym;
    char *symdir;
    CscopeOutput *out;
    int entries;
    CscopeMarkStack cstack;
} CscopeState;

int split_horizontal = 1;

ModeDef cscope_mode;

CscopeState cs;

#define OUTBUF_WIN_SZ	1024

void do_load_at_line(EditState *s, const char *filename, int line);

static int is_valid_buffer(EditBuffer *b)
{
    QEmacsState *qs = &qe_state;
    EditBuffer *cur;
    if (!b)
        return 0;
    for (cur = qs->first_buffer; cur != NULL; cur = cur->next) {
        if (cur == b)
            return 1;
    }
    return 0;
}

static int is_valid_window(EditState *s)
{
    QEmacsState *qs = &qe_state;
    EditState *cur;
    if (!s)
        return 0;
    for (cur = qs->first_window; cur != NULL; cur = cur->next_window) {
        if (cur == s)
            return 1;
    }
    return 0;
}

static int cscope_push_mark(EditBuffer *b, int offset)
{
    if (cs.cstack.index >= CSCOPE_STACK_SZ - 1)
        return -1;

    cs.cstack.index++;
    cs.cstack.stack[cs.cstack.index].b = b;
    cs.cstack.stack[cs.cstack.index].offset = offset;

    return 0;
}

static int cscope_pop_mark(CscopeMark *m)
{
    if (cs.cstack.index < 0)
        return -1;

    m->b = cs.cstack.stack[cs.cstack.index].b;
    m->offset = cs.cstack.stack[cs.cstack.index].offset;
    cs.cstack.index--;

    return 0;
}

static void cscope_free_previous_allocs(void)
{
    if (cs.out) {
        free(cs.out);
        cs.out = NULL;
    }
    if (cs.sym) {
        free(cs.sym);
        cs.sym = NULL;
    }
}

static char cscope_symbol_file_exists(char *dir)
{
    char cscope_file[2048];
    struct stat st;

    snprintf(cscope_file, sizeof(cscope_file), "%s/cscope.out", dir);

    if (stat(cscope_file, &st) < 0) {
        goto out;
    }

    if ((st.st_mode & S_IFMT) != S_IFREG) {
        goto out;
    }

    return 1;

out:
    return 0;
}

char *cscope_get_home_dir(void)
{
    char *homedir = NULL;

    if ((homedir = getenv("HOME")) == NULL) {
        homedir = getpwuid(getuid())->pw_dir;
    }

    return homedir;
}

static char *cscope_search_symbol_file(char *dir)
{
    char tmp[1024];

    if (!dir || strlen(dir) == 0)
        return NULL;

    pstrcpy(tmp, sizeof(tmp), dir);

    while (strlen(tmp) > 0) {
        if (cscope_symbol_file_exists(tmp)) {
            pstrcpy(dir, 1024, tmp);
            return dir;
        }
        if (!strcmp(tmp, "/") || !strcmp(tmp, "."))
            break;
        char *parent = dirname(tmp);
        if (!parent || !strcmp(parent, tmp))
            break;
    }

    return NULL;
}

static void cscope_select_file(EditState *s)
{
    int index;
    char fpath[2048];

    index = list_get_pos(s);
    if (index < 0 || index >= cs.entries || !cs.out)
        return;

    if (!cs.os || !is_valid_window(cs.os) || !is_valid_buffer(cs.os->b)) {
        put_status(s, "Original editing buffer is no longer valid");
        return;
    }

    put_status(s, "Save offset %d in %s", cs.os->offset, cs.os->b->name);
    if (cscope_push_mark(cs.os->b, cs.os->offset)) {
        put_status(s, "Cscope stack full!");
    }

    snprintf(fpath, sizeof(fpath), "%s/%s", cs.symdir, cs.out[index].file);
    do_load_at_line(cs.os, fpath, cs.out[index].line);
}

static void shell_escape_arg(char *dest, int dest_size, const char *src)
{
    int d = 0;
    if (dest_size <= 2) {
        if (dest_size > 0) dest[0] = '\0';
        return;
    }
    dest[d++] = '\'';
    while (*src && d < dest_size - 5) {
        if (*src == '\'') {
            dest[d++] = '\'';
            dest[d++] = '\\';
            dest[d++] = '\'';
            dest[d++] = '\'';
        } else {
            dest[d++] = *src;
        }
        src++;
    }
    dest[d++] = '\'';
    dest[d] = '\0';
}

int cscope_query(char *symdir, int opc, char *sym, char **response, int *len)
{
    char cs_command[2048];
    char symdir_file[1024];
    char q_symdir_file[1024];
    char q_sym[512];
    FILE *co;
    int rc;
    int tlen, nr_reads = 1;
    char *outbuf = NULL, *ob;

    *response = NULL;
    *len = 0;

    snprintf(symdir_file, sizeof(symdir_file), "%s/cscope.out", symdir);
    shell_escape_arg(q_symdir_file, sizeof(q_symdir_file), symdir_file);
    shell_escape_arg(q_sym, sizeof(q_sym), sym ? sym : "");

    snprintf(cs_command, sizeof(cs_command),
             "cscope -p8 -d -f %s -L%d %s", q_symdir_file, opc, q_sym);

    outbuf = malloc(OUTBUF_WIN_SZ);
    if (outbuf == NULL)
        return -1;

    memset(outbuf, 0, OUTBUF_WIN_SZ);

    co = popen(cs_command, "r");
    if (co == NULL) {
        free(outbuf);
        return -1;
    }

    tlen = 0;
    for(;;) {
        rc = fread(outbuf + tlen, 1, OUTBUF_WIN_SZ, co);
        if (rc < OUTBUF_WIN_SZ) {
            if (ferror(co)) {
                free(outbuf);
                pclose(co);
                return -1;
            }

            if (feof(co)) {
                tlen += rc;
                goto out;
            }
        }

        tlen += rc;
        nr_reads++;
        ob = realloc(outbuf, (nr_reads * OUTBUF_WIN_SZ));
        if (ob == NULL) {
            free(outbuf);
            pclose(co);
            return -1;
        }
        memset(ob + ((nr_reads - 1) * OUTBUF_WIN_SZ), 0, OUTBUF_WIN_SZ);
        outbuf = ob;
    }

out:
    pclose(co);
    *response = outbuf;
    *len = tlen;

    if (tlen == 0)
        return -1;

    return 0;
}

void cscope_parse_line(char *line, CscopeOutput *out)
{
    int state = 0;
    int i = 0;
    char lstr[16];

    memset(out, 0, sizeof(*out));

    for (;;) {
        switch(state) {
        case 0: /* file name with relative path */
            i = 0;
            while (*line != ' ' && *line != '\t' && *line != '\n' && *line != '\0') {
                if (i < (int)sizeof(out->file) - 1) {
                    out->file[i++] = *line;
                }
                line++;
            }
            out->file[i] = '\0';
            if (*line == '\0' || *line == '\n')
                goto out;
            while (*line == ' ' || *line == '\t')
                line++;
            state++;
            break;

        case 1: /* symbol scope */
            i = 0;
            while (*line != ' ' && *line != '\t' && *line != '\n' && *line != '\0') {
                if (i < (int)sizeof(out->sym) - 1) {
                    out->sym[i++] = *line;
                }
                line++;
            }
            out->sym[i] = '\0';
            if (*line == '\0' || *line == '\n')
                goto out;
            while (*line == ' ' || *line == '\t')
                line++;
            state++;
            break;

        case 2: /* line number */
            i = 0;
            while (*line != ' ' && *line != '\t' && *line != '\n' && *line != '\0') {
                if (i < (int)sizeof(lstr) - 1) {
                    lstr[i++] = *line;
                }
                line++;
            }
            lstr[i] = '\0';
            out->line = atoi(lstr);
            if (*line == '\0' || *line == '\n')
                goto out;
            while (*line == ' ' || *line == '\t')
                line++;
            state++;
            break;

        case 3: /* context or preview of the line */
            i = 0;
            while (*line != '\n' && *line != '\0') {
                if (i < (int)sizeof(out->context) - 1) {
                    out->context[i++] = *line;
                }
                line++;
            }
            out->context[i] = '\0';
            goto out;

        default:
            goto out;
        }
    }

out:
    return;
}

CscopeOutput *cscope_parse_output(char *output, int nr_entries)
{
    int i = 0;
    char *tok;
    if (nr_entries <= 0 || output == NULL)
        return NULL;

    CscopeOutput *out = malloc(nr_entries * sizeof(CscopeOutput));
    if (out == NULL)
        return NULL;

    tok = strtok(output, "\n");
    while (tok != NULL && i < nr_entries) {
        cscope_parse_line(tok, &out[i]);
        i++;
        tok = strtok(NULL, "\n");
    }

    return out;
}

/* colorization states */
enum {
    CS_FILE = 1,
    CS_LINE,
    CS_SYM,
    CS_CONTEXT,
};

void cscope_colorize_line(unsigned int *buf, int len,
                          int *colorize_state_ptr, int state_only)
{
    int state = CS_FILE;
    unsigned int *p, *p1, *p_end;
    int delim = ' ';

    (void)colorize_state_ptr;
    (void)state_only;

    if (len <= 0 || *buf == '\n')
        return;

    p = buf;
    p_end = buf + len;

    while (p < p_end && *p != '\n') {
        while (p < p_end && *p == delim)
            p++;
        if (p >= p_end || *p == '\n')
            break;

        p1 = p;
        while (p < p_end && *p != delim && *p != '\n')
            p++;

        switch (state) {
        case CS_FILE:
            set_color(p1, p - p1, QE_STYLE_FUNCTION);
            state = CS_LINE;
            break;

        case CS_LINE:
            set_color(p1, p - p1, QE_STYLE_STRING);
            state = CS_SYM;
            break;

        case CS_SYM:
            set_color(p1, p - p1, QE_STYLE_TYPE);
            state = CS_CONTEXT;
            delim = '\n';
            break;

        case CS_CONTEXT:
            set_color(p1, p - p1, QE_STYLE_PREPROCESS);
            goto out;
        }
    }

out:
    return;
}

/* show a list of buffers */
void cscope_query_and_show(EditState *s)
{
    QEmacsState *qs = s->qe_state;
    EditBuffer *b;
    EditState *e;
    int x, y, rlen, ln, cn;
    char *cs_resp = NULL;
    char fpath[2048];

    if (cscope_query(cs.symdir, cs.op, cs.sym, &cs_resp, &rlen) < 0 || !cs_resp) {
        put_status(s, "cscope query failed");
        if (cs_resp)
            free(cs_resp);
        return;
    }

    if ((b = eb_find("*cscope*")) == NULL) {
        b = eb_new("*cscope*", BF_READONLY | BF_SYSTEM);
        if (b == NULL) {
            free(cs_resp);
            return;
        }
    } else {
        /* if found a previous buffer, clear it up */
        eb_delete(b, 0, b->total_size);
    }

    /* write the current cscope output */
    eb_write(b, 0, (unsigned char *)cs_resp, rlen);
    eb_get_pos(b, &ln, &cn, b->total_size);
    (void)cn;

    if (ln <= 0) {
        put_status(s, "No matches found for %s", cs.sym ? cs.sym : "");
        free(cs_resp);
        return;
    }

    cs.entries = ln;
    if (cs.out) {
        free(cs.out);
        cs.out = NULL;
    }
    cs.out = cscope_parse_output(cs_resp, ln);
    free(cs_resp);
    cs_resp = NULL;

    if (!cs.out) {
        put_status(s, "Failed to parse cscope output");
        return;
    }

#if PRETTY_WRITE
    y = 0; /* offset in buffer */
    eb_delete(b, 0, b->total_size);
    for (cn = 0; cn < ln; cn++) {
        x = snprintf(fpath, sizeof(fpath),
                     "%-32s [%d] %-24s %s\n",
                     cs.out[cn].file, cs.out[cn].line,
                     cs.out[cn].sym, cs.out[cn].context);
        eb_write(b, y, (unsigned char *)fpath, x);
        y += x;
    }
#endif

    if (ln == 1) {
        put_status(s, "1 match found: %s:%d", cs.out[0].file, cs.out[0].line);
        if (cs.os && is_valid_window(cs.os) && is_valid_buffer(cs.os->b)) {
            cscope_push_mark(cs.os->b, cs.os->offset);
            snprintf(fpath, sizeof(fpath), "%s/%s", cs.symdir, cs.out[0].file);
            do_load_at_line(cs.os, fpath, cs.out[0].line);
        }
        return;
    }

    /* ln > 1: check if a window displaying *cscope* already exists */
    for (e = qs->first_window; e != NULL; e = e->next_window) {
        if (e->b == b)
            break;
    }

    if (!e) {
        if (!split_horizontal) {
            x = (s->x2 + s->x1) / 2;
            e = edit_new(b, x, s->y1, s->x2 - x,
                         s->y2 - s->y1, WF_MODELINE);

            s->x2 = x;
            s->flags |= WF_RSEPARATOR;
        } else {
            y = (s->y2 + s->y1) / 2;
            e = edit_new(b, s->x1, y,
                         s->x2 - s->x1, s->y2 - y,
                         WF_MODELINE | (s->flags & WF_RSEPARATOR));
            s->y2 = y;
        }
    }

    if (e) {
        do_set_mode(e, &cscope_mode, NULL);
        e->offset = 0;
        qs->active_window = e;
        do_refresh(e);
    }
}

static void cscope_query_symbol(void *opaque, char *reply)
{
    (void)opaque;
    if (reply && strlen(reply) != 0) {
        if (cs.sym)
            free(cs.sym);
        cs.sym = strdup(reply);
    }
    if (reply)
        free(reply);

    if (cs.sym == NULL)
        return;

    if (cs.os && is_valid_window(cs.os))
        cscope_query_and_show(cs.os);
}

static void do_cscope_operation(EditState *s, int op)
{
    char status[512];
    char suggestion[256];
    char current_dir[1024], *c;
    char *cdir;

    cs.op = op;
    cs.os = s;
    cdir = getcwd(current_dir, sizeof(current_dir));

    cscope_free_previous_allocs();

    if (cs.symdir == NULL && cdir) {
        c = cscope_search_symbol_file(cdir);
        if (c)
            cs.symdir = strdup(c);
    }

    if (cs.symdir == NULL) {
        put_status(s, "No symbol file located or provided. Please provide symbol file with C-X-RET s");
        return;
    } else {
        put_status(s, "Symbol file at: %s", cs.symdir);
    }

    cs.sym = do_read_word_at_offset(s);
    if (cs.sym == NULL || (cs.sym && strlen(cs.sym) == 0)) {
        memset(suggestion, 0, sizeof(suggestion));
        if (cs.sym)
            free(cs.sym);
        cs.sym = NULL;
    } else {
        snprintf(suggestion, sizeof(suggestion), "[default %s]", cs.sym);
    }

    qe_ungrab_keys();
    switch(op) {
    case 0:
        snprintf(status, sizeof(status), "Find symbol %s: ", suggestion);
        break;
    case 1:
        snprintf(status, sizeof(status), "Find global definition %s: ", suggestion);
        break;
    case 2:
        snprintf(status, sizeof(status), "Find functions called by this function %s: ", suggestion);
        break;
    case 3:
        snprintf(status, sizeof(status), "Find functions calling this function %s: ", suggestion);
        break;
    case 4:
        snprintf(status, sizeof(status), "Find text string %s: ", suggestion);
        break;
    case 5:
        put_status(s, "Change text string not supported");
        return;
    case 6:
        put_status(s, "Find egrep pattern not supported ");
        return;
    case 7:
        snprintf(status, sizeof(status), "Find file %s: ", suggestion);
        break;
    case 8:
        snprintf(status, sizeof(status), "Find #including file %s: ", suggestion);
        break;
    case 9:
        snprintf(status, sizeof(status), "Find assignments to symbol %s: ", suggestion);
        break;
    }

    minibuffer_edit(NULL, status, NULL, NULL,
                    cscope_query_symbol, (void *)s);
}

static void do_cscope_pop_mark(EditState *s)
{
    CscopeMark csm;
    if (cscope_pop_mark(&csm)) {
        put_status(s, "Cscope stack is empty");
        return;
    }

    if (!is_valid_buffer(csm.b)) {
        put_status(s, "Target buffer is no longer valid");
        return;
    }

    put_status(s, "Pop offset %d in %s", csm.offset, csm.b->name);

    EditState *target = (cs.os && is_valid_window(cs.os)) ? cs.os : s;
    target->offset = csm.offset;
    switch_to_buffer(target, csm.b);
}

static void do_query_symbol_directory(void *opaque, char *reply)
{
    EditState *s = (EditState *)opaque;
    const char *homedir;
    char *or = reply;
    struct stat st;
    char path[1024];

    if (reply == NULL)
        return;

    if (*reply == '~') {
        homedir = cscope_get_home_dir();
        reply++;
        if (*reply == '/')
            reply++;
        snprintf(path, sizeof(path), "%s/%s", homedir, reply);
    } else if (*reply == '/') {
        pstrcpy(path, sizeof(path), reply);
    } else {
        put_status(s, "Please provide absolute path.");
        free(or);
        return;
    }

    if (stat(path, &st) < 0) {
        if (errno == ENOENT) {
            put_status(s, "Symbol directory doesn't exist");
        } else {
            put_status(s, "Unknown error in checking symbol directory");
        }
        free(or);
        return;
    }

    if ((st.st_mode & S_IFMT) != S_IFDIR) {
        put_status(s, "Symbol path is not a directory");
        free(or);
        return;
    }

    if (!cscope_symbol_file_exists(path)) {
        put_status(s, "No symbol file in %s directory", path);
        free(or);
        return;
    }

    if (cs.symdir)
        free(cs.symdir);
    cs.symdir = strdup(path);

    free(or);
    put_status(s, "Cscope symbol file at: %s", cs.symdir);
}

static void do_cscope_set_symbol_directory(EditState *s)
{
    char current_dir[1024];
    char *cdir = getcwd(current_dir, sizeof(current_dir));

    qe_ungrab_keys();
    minibuffer_edit(cdir, "Symbol File Directory: ",
                    NULL, file_completion,
                    do_query_symbol_directory, (void *)s);
}

/* specific cscope commands */
static CmdDef cscope_mode_commands[] = {
    CMD0( KEY_RET, ' ', "cscope-select", cscope_select_file)
    CMD1( KEY_CTRL('g'), KEY_NONE, "delete-window", do_delete_window, 0)
    CMD_DEF_END,
};

static CmdDef cscope_global_commands[] = {
    CMD0( KEY_CTRLXRET('s'), KEY_NONE, "cscope-set-symbol-directory", do_cscope_set_symbol_directory)
    CMD1( KEY_F2, KEY_NONE, "cscope-find-symbol", do_cscope_operation, 0)
    CMD1( KEY_F3, KEY_NONE, "cscope-find-global-definition",
         do_cscope_operation, 1)
    CMD1( KEY_F4, KEY_NONE, "cscope-find-function-called-by-this-function",
         do_cscope_operation, 2)
    CMD1( KEY_F5, KEY_NONE, "cscope-find-function-calling-this-function",
         do_cscope_operation, 3)
    CMD1( KEY_F6, KEY_NONE, "cscope-find-string",
         do_cscope_operation, 4)
    CMD1( KEY_F7, KEY_NONE, "cscope-find-file",
         do_cscope_operation, 7)
    CMD1( KEY_F8, KEY_NONE, "cscope-find-#including-file",
         do_cscope_operation, 8)
    CMD1( KEY_F9, KEY_NONE, "cscope-find-assignment",
         do_cscope_operation, 9)
    CMD0( KEY_F10, KEY_NONE, "cscope-pop-mark",
         do_cscope_pop_mark)
    CMD_DEF_END,
};

static int cscope_mode_init(EditState *s, ModeSavedData *saved_data)
{
    list_mode.mode_init(s, saved_data);
    set_colorize_func(s, cscope_colorize_line);
    return 0;
}

static void cscope_mode_close(EditState *s)
{
    list_mode.mode_close(s);
}

static int cscope_mode_probe(ModeProbeData *p)
{
    (void)p;
    return 0;
}

static int cscope_init(void)
{
    cs.cstack.index = -1;

    /* inherit from list mode */
    memcpy(&cscope_mode, &list_mode, sizeof(ModeDef));
    cscope_mode.name = "cscope";
    cscope_mode.instance_size = sizeof(CscopeState);
    cscope_mode.mode_init = cscope_mode_init;
    cscope_mode.mode_probe = cscope_mode_probe;
    cscope_mode.mode_close = cscope_mode_close;

    /* first register mode */
    qe_register_mode(&cscope_mode);

    qe_register_cmd_table(cscope_mode_commands, "cscope");
    qe_register_cmd_table(cscope_global_commands, NULL);

    return 0;
}

qe_module_init(cscope_init);
