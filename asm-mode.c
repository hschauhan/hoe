/*
 * Assembly mode for HoE (Himanshu's Own Emacs)
 * Copyright (c) 2026 Himanshu Chauhan <himanshu@thechauhan.dev>
 */
#include "qe.h"

enum {
    ASM_NORM = 0,
    ASM_COMMENT = 1,
};

static const char *asm_keywords =
    /* RISC-V RV64GC/H Base + Privileged + Hypervisor instructions */
    " add addi addiw addw sub subw mul mulw mulh mulhu mulhsu div divw divu divuw rem remw remu remuw"
    " and andi or ori xor xori sll slli sllw slliw srl srli srlw srliw sra srai sraw sraiw"
    " ld sd lw sw lh sh lb sb lbu lhu lwu lld sc"
    " lr.w sc.w lr.d sc.d amoswap.w amoswap.d amoadd.w amoadd.d amoand.w amoand.d amoor.w amoor.d"
    " amoxor.w amoxor.d amomin.w amomin.d amomax.w amomax.d amominu.w amominu.d amomaxu.w amomaxu.d"
    " beq bne blt bge bltu bgeu beqz bnez blez bgez bltz bgtz"
    " jal jalr j jr call tail ret"
    " li la mv not neg negw sext.w seqz snez sltz sgtz"
    " slt slti sltu sltiu nop unimp"
    " ecall ebreak sret mret uret wfi fence fence.i"
    " sfence.vma sfence.inval.ir sfence.w.inval"
    " hfence.gvma hfence.vvma hlv.b hlv.bu hlv.h hlv.hu hlv.w hlv.wu hlv.d"
    " hsv.b hsv.h hsv.w hsv.d hlvx.hu hlvx.wu"
    " csrr csrw csrs csrc csrwi csrsi csrci csrrw csrrs csrrc csrrwi csrrsi csrrci"
    /* x86 instructions */
    " mov movzb movzw movsxd movzx movsx push pop lea"
    " cmp test jmp je jne jz jnz jg jge jl jle ja jae jb jbe"
    " xor and or not neg shl shr sal sar ror rol"
    " clc stc cld std cli sti hlt nop"
    " syscall sysret int iret retf callf lfence mfence sfence pause"
    " in out ins outs rep repe repne stos movs lods cmps scas"
    " bswap bt bts btr btc cpuid rdtsc rdmsr wrmsr invlpg ";

static const char *asm_registers =
    /* RISC-V ABI and architectural GPRs */
    " zero ra sp gp tp t0 t1 t2 t3 t4 t5 t6 s0 s1 s2 s3 s4 s5 s6 s7 s8 s9 s10 s11 a0 a1 a2 a3 a4 a5 a6 a7 fp"
    " x0 x1 x2 x3 x4 x5 x6 x7 x8 x9 x10 x11 x12 x13 x14 x15 x16 x17 x18 x19 x20 x21 x22 x23 x24 x25 x26 x27 x28 x29 x30 x31"
    " ft0 ft1 ft2 ft3 ft4 ft5 ft6 ft7 ft8 ft9 ft10 ft11 fs0 fs1 fs2 fs3 fs4 fs5 fs6 fs7 fs8 fs9 fs10 fs11 fa0 fa1 fa2 fa3 fa4 fa5 fa6 fa7"
    " f0 f1 f2 f3 f4 f5 f6 f7 f8 f9 f10 f11 f12 f13 f14 f15 f16 f17 f18 f19 f20 f21 f22 f23 f24 f25 f26 f27 f28 f29 f30 f31"
    " pc"
    /* RISC-V CSRs */
    " sstatus sie stvec scounteren senvcfg sscratch sepc scause stval sip satp scontext"
    " mstatus misa medeleg mideleg mie mtvec mcounteren mstatush mcountinhibit mscratch mepc mcause mtval mip"
    " menvcfg menvcfgh mseccfg mseccfgh tselect tdata1 tdata2 tdata3 mhartid"
    " hstatus hedeleg hideleg hie hcounteren hgeie htval htinst hgatp hgeip"
    " vsstatus vsie vstvec vsscratch vsepc vscause vstval vsip vsatp"
    /* x86 registers */
    " %rax %rbx %rcx %rdx %rsi %rdi %rsp %rbp %r8 %r9 %r10 %r11 %r12 %r13 %r14 %r15"
    " %eax %ebx %ecx %edx %esi %edi %esp %ebp %r8d %r9d %r10d %r11d %r12d %r13d %r14d %r15d"
    " %ax %bx %cx %dx %si %di %sp %bp %r8w %r9w %r10w %r11w %r12w %r13w %r14w %r15w"
    " %al %bl %cl %dl %sil %dil %spl %bpl %r8b %r9b %r10b %r11b %r12b %r13b %r14b %r15b"
    " %ah %bh %ch %dh"
    " %cr0 %cr2 %cr3 %cr4 %cr8 %dr0 %dr1 %dr2 %dr3 %dr6 %dr7"
    " %rip %eip %cs %ds %es %fs %gs %ss"
    " rax rbx rcx rdx rsi rdi rsp rbp r8 r9 r10 r11 r12 r13 r14 r15"
    " eax ebx ecx edx esi edi esp ebp"
    " ax bx cx dx si di sp bp al bl cl dl ";

void asm_colorize_line(unsigned int *buf, int len,
                       int *colorize_state_ptr, int state_only)
{
    unsigned int *p, *p_start, *p1;
    int c, state;
    char word[64], *q;

    state = *colorize_state_ptr;
    p = buf;

    if (state == ASM_COMMENT) {
        p_start = p;
        while ((p - buf) < len) {
            if (p[0] == '*' && (p + 1 - buf) < len && p[1] == '/') {
                p += 2;
                state = ASM_NORM;
                set_color(p_start, p - p_start, QE_STYLE_COMMENT);
                break;
            }
            p++;
        }
        if (state == ASM_COMMENT) {
            set_color(p_start, len - (p_start - buf), QE_STYLE_COMMENT);
            *colorize_state_ptr = state;
            return;
        }
    }

    while ((p - buf) < len) {
        c = *p & CHAR_MASK;

        /* Check multi-line comment */
        if (c == '/' && (p + 1 - buf) < len && (p[1] & CHAR_MASK) == '*') {
            p_start = p;
            p += 2;
            state = ASM_COMMENT;
            while ((p - buf) < len) {
                if (p[0] == '*' && (p + 1 - buf) < len && p[1] == '/') {
                    p += 2;
                    state = ASM_NORM;
                    break;
                }
                p++;
            }
            set_color(p_start, p - p_start, QE_STYLE_COMMENT);
            continue;
        }

        /* Check line comment // or ; */
        if ((c == '/' && (p + 1 - buf) < len && (p[1] & CHAR_MASK) == '/') || c == ';') {
            set_color(p, len - (p - buf), QE_STYLE_COMMENT);
            break;
        }

        /* Check # comment vs preprocessor directive */
        if (c == '#') {
            p1 = p + 1;
            while ((p1 - buf) < len && isspace(*p1 & CHAR_MASK))
                p1++;
            q = word;
            while ((p1 - buf) < len && isalpha(*p1 & CHAR_MASK) && (q - word) < (int)sizeof(word) - 1) {
                *q++ = *p1++;
            }
            *q = '\0';
            if (!strcmp(word, "include") || !strcmp(word, "define") ||
                !strcmp(word, "ifdef") || !strcmp(word, "ifndef") ||
                !strcmp(word, "endif") || !strcmp(word, "if") ||
                !strcmp(word, "else") || !strcmp(word, "elif")) {
                set_color(p, len - (p - buf), QE_STYLE_PREPROCESS);
                break;
            } else {
                set_color(p, len - (p - buf), QE_STYLE_COMMENT);
                break;
            }
        }

        /* Check strings */
        if (c == '"' || c == '\'') {
            int quote = c;
            p_start = p;
            p++;
            while ((p - buf) < len) {
                if ((*p & CHAR_MASK) == '\\') {
                    p += 2;
                    continue;
                }
                if ((*p & CHAR_MASK) == quote) {
                    p++;
                    break;
                }
                p++;
            }
            set_color(p_start, p - p_start, QE_STYLE_STRING);
            continue;
        }

        /* Check assembler directives starting with . e.g. .globl, .section */
        if (c == '.' && (p + 1 - buf) < len && (isalpha(p[1] & CHAR_MASK) || (p[1] & CHAR_MASK) == '_')) {
            p_start = p;
            p++;
            while ((p - buf) < len) {
                int ch = *p & CHAR_MASK;
                if (!isalnum(ch) && ch != '_' && ch != '.')
                    break;
                p++;
            }
            set_color(p_start, p - p_start, QE_STYLE_PREPROCESS);
            continue;
        }

        /* Check identifiers (mnemonics, registers, labels) */
        if (isalpha(c) || c == '_' || c == '%' || c == '$') {
            p_start = p;
            q = word;
            if (c == '%' || c == '$')
                *q++ = *p++;
            while ((p - buf) < len && (q - word) < (int)sizeof(word) - 1) {
                int ch = *p & CHAR_MASK;
                if (!isalnum(ch) && ch != '_' && ch != '.')
                    break;
                *q++ = tolower(ch);
                p++;
            }
            *q = '\0';

            /* Check if followed by colon ':' -> Label */
            if ((p - buf) < len && (*p & CHAR_MASK) == ':') {
                p++; /* include colon */
                set_color(p_start, p - p_start, QE_STYLE_FUNCTION);
                continue;
            }

            /* Match in word list */
            char match[70];
            snprintf(match, sizeof(match), " %s ", word);
            if (strstr(asm_keywords, match)) {
                set_color(p_start, p - p_start, QE_STYLE_KEYWORD);
            } else if (strstr(asm_registers, match)) {
                set_color(p_start, p - p_start, QE_STYLE_VARIABLE);
            }
            continue;
        }

        /* Numbers / Immediates: 0x..., 0b..., 123 */
        if (isdigit(c)) {
            p_start = p;
            while ((p - buf) < len) {
                int ch = *p & CHAR_MASK;
                if (!isxdigit(ch) && ch != 'x' && ch != 'X' && ch != 'b' && ch != 'B')
                    break;
                p++;
            }
            set_color(p_start, p - p_start, QE_STYLE_TYPE);
            continue;
        }

        p++;
    }

    *colorize_state_ptr = state;
}

static int asm_mode_probe(ModeProbeData *p)
{
    const char *r;

    r = strrchr((char *)p->filename, '.');
    if (r) {
        r++;
        if (!strcasecmp(r, "s") ||
            !strcasecmp(r, "asm") ||
            !strcasecmp(r, "inc"))
            return 100;
    }
    return 0;
}

int asm_mode_init(EditState *s, ModeSavedData *saved_data)
{
    int ret;
    ret = text_mode_init(s, saved_data);
    if (ret)
        return ret;
    set_colorize_func(s, asm_colorize_line);
    return ret;
}

static ModeDef asm_mode;

int asm_init(void)
{
    memcpy(&asm_mode, &text_mode, sizeof(ModeDef));
    asm_mode.name = "Assembly";
    asm_mode.mode_probe = asm_mode_probe;
    asm_mode.mode_init = asm_mode_init;
    asm_mode.mode_flags = MODEF_NOCMD;

    qe_register_mode(&asm_mode);

    return 0;
}

qe_module_init(asm_init);
