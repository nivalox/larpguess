# Makefile.am, was previously Makefile.in (before 2021)
#
# Copyright 1999 Niels Provos <provos@citi.umich.edu>
# Copyright 2018 Frédéric Bonnard <frediz@debian.org>
# Copyright 2019 Helmut Grohne <helmut@subdivi.de>
# Copyright 2021 Joao Eriberto Mota Filho <eriberto@eriberto.pro.br>
#
# This file is under the same license of the larpguess.

./jpeg-6b-steg/libjpeg.a:
	$(MAKE) -C ./jpeg-6b-steg -f makefile.ansi 'CC=$(CC)' 'CFLAGS=-O2 -DHAVE_STDC_HEADERS' libjpeg.a

AM_CPPFLAGS = -I$(srcdir) -I$(srcdir)/carriers -I$(srcdir)/crypto \
              -I$(srcdir)/stego -I$(srcdir)/util

bin_PROGRAMS = larpguess larpguess-histogram

larpguess_DEPENDENCIES = ./jpeg-6b-steg/libjpeg.a

larpguess_SOURCES = larpguess.c larpguess.h \
    carriers/blob.c carriers/blob.h \
    carriers/jpg.c carriers/jpg.h \
    carriers/png.c carriers/png.h \
    carriers/pnm.c carriers/pnm.h \
    crypto/arc.c crypto/arc.h \
    crypto/ed25519.c crypto/ed25519.h \
    crypto/larp.c crypto/larp.h crypto/strong.c crypto/strong.h \
    crypto/sig.c crypto/sig.h \
    stego/golay.c stego/golay.h \
    stego/iterator.c stego/iterator.h \
    util/compat.c util/compat.h \
    util/ui.c util/ui.h

if MD5MISS
larpguess_SOURCES += crypto/md5.c crypto/md5.h
endif

if ERRMISS
larpguess_SOURCES += util/err.c util/err.h
endif

larpguess_LDADD = jpeg-6b-steg/libjpeg.a -lm

larpguess_histogram_SOURCES = tools/histogram.c

# Only used for compilers without getopt_long (MSVC); see windows/
EXTRA_DIST = util/getopt_compat.c util/getopt_compat.h util/err.c util/err.h \
             crypto/md5.c crypto/md5.h stego/fourier.c stego/fourier.h

# Install seek_script
dist_bin_SCRIPTS = tools/seek_script

CLEANFILES = */*.o jpeg-6b-steg/*.o jpeg-6b-steg/libjpeg.a

distclean-local:
	rm -f  jpeg-6b-steg/config.log jpeg-6b-steg/config.status \
               jpeg-6b-steg/jconfig.h

# "larp" is a short name for larpguess
install-exec-hook:
	cd "$(DESTDIR)$(bindir)" && rm -f larp$(EXEEXT) && $(LN_S) larpguess$(EXEEXT) larp$(EXEEXT)
	cd "$(DESTDIR)$(bindir)" && rm -f larp-histogram$(EXEEXT) larp-seek && $(LN_S) larpguess-histogram$(EXEEXT) larp-histogram$(EXEEXT) && $(LN_S) seek_script larp-seek

uninstall-hook:
	rm -f "$(DESTDIR)$(bindir)/larp$(EXEEXT)" "$(DESTDIR)$(bindir)/larp-histogram$(EXEEXT)" "$(DESTDIR)$(bindir)/larp-seek"
