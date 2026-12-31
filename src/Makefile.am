# Makefile.am, was previously Makefile.in (before 2021)
#
# Copyright 1999 Niels Provos <provos@citi.umich.edu>
# Copyright 2018 Frédéric Bonnard <frediz@debian.org>
# Copyright 2019 Helmut Grohne <helmut@subdivi.de>
# Copyright 2021 Joao Eriberto Mota Filho <eriberto@eriberto.pro.br>
#
# This file is under the same license of the larpguess.

# always ask the sub-make, so an edited library source gets rebuilt
./jpeglib/libjpeg.a: FORCE
	$(MAKE) -C ./jpeglib -f makefile.ansi 'CC=$(CC)' 'CFLAGS=-O2 -DHAVE_STDC_HEADERS' libjpeg.a

AM_CPPFLAGS = -I$(srcdir) -I$(srcdir)/carriers -I$(srcdir)/crypto \
              -I$(srcdir)/core -I$(srcdir)/util

bin_PROGRAMS = larpguess larpguess-histogram

FORCE:

larpguess_DEPENDENCIES = ./jpeglib/libjpeg.a

larpguess_SOURCES = larpguess.c larpguess.h app.h \
    carriers/blob.c carriers/blob.h \
    carriers/jpg.c carriers/jpg.h \
    carriers/png.c carriers/png.h \
    carriers/pnm.c carriers/pnm.h \
    cli/args.c cli/args.h \
    cli/cmd_blob.c cli/cmd_blob.h \
    cli/cmd_clean.c cli/cmd_clean.h \
    cli/cmd_info.c cli/cmd_info.h \
    cli/cmd_keys.c cli/cmd_keys.h \
    cli/cmd_wipe.c cli/cmd_wipe.h \
    cli/help.c cli/help.h \
    cli/menu.c \
    cli/options.c cli/options.h \
    cli/update.c cli/update.h \
    core/datacodec.c core/datacodec.h \
    core/embed.c core/embed.h \
    core/extract.c core/extract.h \
    core/golay.c core/golay.h \
    core/handlers.c core/handlers.h \
    core/iterator.c core/iterator.h \
    core/memory.c core/memory.h \
    core/payload.c core/payload.h \
    crypto/arc.c crypto/arc.h \
    crypto/ed25519.c crypto/ed25519.h \
    crypto/larp.c crypto/larp.h \
    crypto/sig.c crypto/sig.h \
    crypto/strong.c crypto/strong.h \
    util/compat.c util/compat.h \
    util/files.c util/files.h \
    util/ui.c util/ui.h

if MD5MISS
larpguess_SOURCES += crypto/md5.c crypto/md5.h
endif

if ERRMISS
larpguess_SOURCES += util/err.c util/err.h
endif

larpguess_LDADD = jpeglib/libjpeg.a -lm

larpguess_histogram_SOURCES = tools/histogram.c

# Only used for compilers without getopt_long (MSVC); see windows/
EXTRA_DIST = README.md util/getopt_compat.c util/getopt_compat.h util/err.c util/err.h \
             crypto/md5.c crypto/md5.h core/fourier.c core/fourier.h

# Install seek_script
dist_bin_SCRIPTS = tools/seek_script

CLEANFILES = */*.o jpeglib/*.o jpeglib/libjpeg.a

distclean-local:
	rm -f  jpeglib/config.log jpeglib/config.status \
               jpeglib/jconfig.h

# "larp" is a short name for larpguess
install-exec-hook:
	cd "$(DESTDIR)$(bindir)" && rm -f larp$(EXEEXT) && $(LN_S) larpguess$(EXEEXT) larp$(EXEEXT)
	cd "$(DESTDIR)$(bindir)" && rm -f larp-histogram$(EXEEXT) larp-seek && $(LN_S) larpguess-histogram$(EXEEXT) larp-histogram$(EXEEXT) && $(LN_S) seek_script larp-seek

uninstall-hook:
	rm -f "$(DESTDIR)$(bindir)/larp$(EXEEXT)" "$(DESTDIR)$(bindir)/larp-histogram$(EXEEXT)" "$(DESTDIR)$(bindir)/larp-seek"
