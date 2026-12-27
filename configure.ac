dnl Copyright ?         dugsong@monkey.org and provos@citi.umich.edu
dnl Copyright 2016-2021 Joao Eriberto Mota Filho <eriberto@debian.org>
dnl
dnl This file is under the same license of the larpguess.

AC_PREREQ([2.71])
AC_INIT([larpguess],m4_esyscmd_s([tr -d '\r\n' < version.txt]),[https://github.com/nivalox/larpguess/issues])
AC_CONFIG_SRCDIR([src/larpguess.c])
AC_CONFIG_HEADERS([config.h])
AM_INIT_AUTOMAKE([foreign no-dependencies subdir-objects])

# Checks for programs.
AC_PROG_CC
AC_PROG_LN_S
AC_PROG_CPP
AC_PROG_INSTALL
AC_PROG_MAKE_SET
AC_PROG_RANLIB

# Check for jconfig.h in jpeg dir
jpegdir="src/jpeg-6b-steg"

AC_ARG_WITH([generic-jconfig],
            [AS_HELP_STRING([--with-generic-jconfig],
                            [accepted for compatibility; the generic jconfig.h is always used])])

AC_CONFIG_COMMANDS([jconfig.h],
                   [cp "$jpegdir/jconfig.cfg" "$jpegdir/jconfig.h"],
                   [jpegdir=$jpegdir])

# Checks for header files.
AC_CHECK_HEADERS([fcntl.h malloc.h netinet/in.h stddef.h stdlib.h string.h strings.h unistd.h termios.h getopt.h])

# Checks for typedefs, structures, and compiler characteristics.
AC_TYPE_SIZE_T

# Checks for library functions.
AC_FUNC_MALLOC
AC_FUNC_MMAP
AC_FUNC_REALLOC
AC_CHECK_FUNCS([memmove memset munmap sqrt strcasecmp strchr strerror strrchr])

AC_SUBST(MD5MISS)
AC_SUBST(ERRMISS)

dnl Check if we need to compile md5
needmd5=no
needincmiss=no
AC_CHECK_FUNCS(MD5Update, , [needmd5=yes; needincmiss=yes])
if test $needmd5 = yes; then
   MD5MISS="true"
fi
AM_CONDITIONAL([MD5MISS], [test x$MD5MISS = xtrue])

dnl Check if there is err()
neederr=no
AC_CHECK_FUNCS(warnx, , [neederr=yes])
if test $neederr = yes; then
   ERRMISS="true"
fi
AM_CONDITIONAL([ERRMISS], [test x$ERRMISS = xtrue])

AC_CONFIG_FILES([Makefile src/Makefile tests/Makefile
                 extras/man/larpguess.1 extras/man/seek_script.1])
AC_OUTPUT
