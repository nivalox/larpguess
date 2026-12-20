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

bin_PROGRAMS = larpguess larpguess-histogram

larpguess_DEPENDENCIES = ./jpeg-6b-steg/libjpeg.a

larpguess_SOURCES = larpguess.c \
                   ui.c ui.h \
                   golay.c golay.h \
                   arc.c arc.h \
                   pnm.c pnm.h \
                   png.c png.h \
                   jpg.c jpg.h \
                   compat.c compat.h \
                   ed25519.c ed25519.h \
                   sig.c sig.h \
                   iterator.c iterator.h

if MD5MISS
larpguess_SOURCES += md5.c md5.h
endif

if ERRMISS
larpguess_SOURCES += err.c err.h
endif

larpguess_LDADD = jpeg-6b-steg/libjpeg.a -lm

larpguess_histogram_SOURCES = histogram.c

# Only used for compilers without getopt_long (MSVC); see windows/
EXTRA_DIST = getopt_compat.c getopt_compat.h err.c err.h

# Install seek_script
dist_bin_SCRIPTS = seek_script

CLEANFILES = jpeg-6b-steg/*.o jpeg-6b-steg/libjpeg.a

distclean-local:
	rm -f  src/jpeg-6b-steg/config.log src/jpeg-6b-steg/config.status \
               src/jpeg-6b-steg/jconfig.h
