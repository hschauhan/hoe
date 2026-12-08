prefix=/usr/local
MAKE=make
CC=gcc
GCC_MAJOR=3
HOST_CC=gcc
AR=ar
STRIP=strip -s -R .comment -R .note
CFLAGS=-O2
LDFLAGS=
EXTRALIBS=-lm -ldl
VERSION=0.3.5

CFLAGS:=-fno-strict-aliasing -Wall -g $(CFLAGS)
# use it for gcc >= 4.7.0
#CFLAGS+=-Wno-unused-but-set-variable
#CFLAGS+=-Werror
ifdef TARGET_GPROF
CFLAGS+= -p
LDFLAGS+= -p
endif
ifdef TARGET_ARCH_X86
#CFLAGS+=-fomit-frame-pointer
ifeq ($(GCC_MAJOR),2)
CFLAGS+=-m386 -malign-functions=0
else
CFLAGS+=-march=i386 -falign-functions=0
endif
endif
DEFINES=-DHAVE_QE_CONFIG_H
APP_NAME=hoe

########################################################
# do not modify after this

LIBS+=-ldl
# export some qemacs symbols
LDFLAGS+=-Wl,-E
LIBS+=-lm

TARGETS+=$(APP_NAME)

OBJS=qe.o charset.o buffer.o input.o display.o util.o hex.o list.o cutils.o \
     unix.o tty.o unihex.o pylang.o clang.o latex-mode.o bufed.o dired.o \
     unicode_join.o patch-mode.o cscope.o rect_operations.o shell.o asm-mode.o qeend.o

all: $(TARGETS) plugins

.PHONY: plugins
plugins:
	@echo "(MAKE) plugins"
	@make -C plugins all

$(APP_NAME): $(OBJS) $(DEP_LIBS)
	@echo "(LINK) $@"
	@$(CC) $(LDFLAGS) -o $@ $^ $(LIBS)

qe.o: qe.c qe.h qestyles.h config.h

charset.o: charset.c qe.h qestyles.h

buffer.o: buffer.c qe.h qestyles.h

tty.o: tty.c qe.h qestyles.h

qfribidi.o: qfribidi.c qfribidi.h

%.o : %.c
	@echo "(CC) $<"
	@$(CC) $(DEFINES) $(CFLAGS) -o $@ -c $<

clean:
	make -C plugins clean
	rm -f *.o *~ TAGS gmon.out core \
           $(APP_NAME) qfribidi tests/test_rect tests/test_indent tests/test_home_end tests/test_theme_asm

.PHONY: test
test: $(APP_NAME)
	@$(CC) $(DEFINES) $(CFLAGS) -I. -o tests/test_rect tests/test_rect.c rect_operations.o buffer.o charset.o util.o cutils.o $(LIBS)
	@./tests/test_rect
	@$(CC) $(DEFINES) $(CFLAGS) -I. -o tests/test_indent tests/test_indent.c clang.o pylang.o buffer.o charset.o util.o cutils.o $(LIBS)
	@./tests/test_indent
	@$(CC) $(DEFINES) $(CFLAGS) -I. -o tests/test_home_end tests/test_home_end.c tty.o buffer.o charset.o util.o cutils.o $(LIBS)
	@./tests/test_home_end
	@$(CC) $(DEFINES) $(CFLAGS) -I. -o tests/test_theme_asm tests/test_theme_asm.c asm-mode.o clang.o buffer.o charset.o util.o cutils.o $(LIBS)
	@./tests/test_theme_asm

install: $(APP_NAME)
	install -d -m 755 $(prefix)/bin
	install -s -m 755 $(APP_NAME) $(prefix)/bin/$(APP_NAME)
	install -d -m 755 $(prefix)/share/hoe/themes
	install -m 644 themes/gruvbox $(prefix)/share/hoe/themes/gruvbox

plugin_install:
	make -C plugins install

TAGS: force
	etags *.[ch]

force:

#
# tar archive for distribution
#

FILES=Changelog COPYING README.md config.eg Makefile \
hex.c charset.c qe.c qe.h tty.c unicode_join.c input.c \
qeconfig.h qeend.c unihex.c util.c bufed.c qestyles.h buffer.c \
qfribidi.c clang.c latex-mode.c xml.c dired.c list.c qfribidi.h \
display.c display.h shell.c VERSION cutils.c cutils.h unix.c

FILE=$(APP_NAME)-$(shell cat VERSION)

tar:
	rm -rf /tmp/$(FILE)
	mkdir -p /tmp/$(FILE)
	cp -r . /tmp/$(FILE)
	( cd /tmp ; tar zcvf $(FILE).tar.gz $(FILE) )
	rm -rf /tmp/$(FILE)
