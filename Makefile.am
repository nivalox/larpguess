# Makefile.am, was previously Makefile.in (before 2021)
#
# Copyright 2021 Joao Eriberto Mota Filho <eriberto@eriberto.pro.br>
#
# This file is under the same license of the larpguess.

AUTOMAKE_OPTIONS = foreign no-dependencies

# re-run configure when the version changes
CONFIGURE_DEPENDENCIES = $(top_srcdir)/version.txt

SUBDIRS = src tests

man_MANS = man/larpguess.1 man/seek_script.1

EXTRA_DIST = assets/icon.png assets/larpmas.png scripts/package.sh scripts/install.sh LICENSE.outguess version.txt info/CHANGELOG.md info/CONTRIBUTING.md info/DOCUMENTATION.md windows/build-windows.cmd \
             windows/config.h windows/run-tests.cmd \
             docs/RELEASING.md docs/LICENSE.golay docs/README.jpeg-diff \
             docs/STIRMARK-README man/larpguess.txt man/seek_script.txt \
             man/create-man.sh

distclean-local:
	rm -f setup.log .larpguess-prefix
	rm -rf autom4te.cache \
               conf[a-zA-Z0-9][a-zA-Z0-9][a-zA-Z0-9][a-zA-Z0-9][a-zA-Z0-9][a-zA-Z0-9]
	rm -f  aclocal.m4 compile config.* configure depcomp install-sh \
               Makefile.in missing src/Makefile.in src/jpeg-6b-steg/config.log \
               src/jpeg-6b-steg/config.status src/jpeg-6b-steg/jconfig.h test-driver \
               tests/Makefile.in
