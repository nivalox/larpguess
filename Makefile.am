# Makefile.am, was previously Makefile.in (before 2021)
#
# Copyright 2021 Joao Eriberto Mota Filho <eriberto@eriberto.pro.br>
#
# This file is under the same license of the larpguess.

AUTOMAKE_OPTIONS = foreign no-dependencies

# re-run configure when the version changes
CONFIGURE_DEPENDENCIES = $(top_srcdir)/version.txt

SUBDIRS = src tests

man_MANS = extras/man/larpguess.1 extras/man/seek_script.1

# shell completions for larpguess and larp (see docs/DOCUMENTATION.md)
bashcompdir = $(datadir)/bash-completion/completions
dist_bashcomp_DATA = extras/completions/larpguess extras/completions/larp
zshcompdir = $(datadir)/zsh/site-functions
dist_zshcomp_DATA = extras/completions/_larpguess
fishcompdir = $(datadir)/fish/vendor_completions.d
dist_fishcomp_DATA = extras/completions/larpguess.fish

EXTRA_DIST = docs/assets/icon.png docs/assets/larpmas.png docs/assets/newlarp.png scripts/package.sh scripts/install.sh LICENSE.outguess version.txt docs/CHANGELOG.md docs/THREAT-MODEL.md docs/REFACTOR.md .editorconfig docs/CONTRIBUTING.md docs/DOCUMENTATION.md windows/build-windows.cmd \
             windows/config.h windows/run-tests.cmd \
             docs/RELEASING.md docs/vendor/LICENSE.golay docs/vendor/README.jpeg-diff \
             docs/vendor/STIRMARK-README extras/man/larpguess.txt extras/man/seek_script.txt \
             extras/man/create-man.sh

distclean-local:
	rm -f setup.log .larpguess-prefix
	rm -rf autom4te.cache \
               conf[a-zA-Z0-9][a-zA-Z0-9][a-zA-Z0-9][a-zA-Z0-9][a-zA-Z0-9][a-zA-Z0-9]
	rm -f  aclocal.m4 compile config.* configure depcomp install-sh \
               Makefile.in missing src/Makefile.in src/jpeglib/config.log \
               src/jpeglib/config.status src/jpeglib/jconfig.h test-driver \
               tests/Makefile.in
