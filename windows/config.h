/*
 * config.h for the native Windows build (windows\build-windows.cmd).
 *
 * Autoconf does not run on plain Windows, so this is the hand-written
 * equivalent of what configure would produce there. The version is read from
 * version.txt by windows\build-windows.cmd.
 *
 * This file is under the same license as the rest of the project.
 */
#ifndef LARPGUESS_WINDOWS_CONFIG_H
#define LARPGUESS_WINDOWS_CONFIG_H

#define PACKAGE "larpguess"
#define STDC_HEADERS 1
#define HAVE_SNPRINTF 1
/* no mmap on Windows: files are read with stdio */
/* #undef HAVE_MMAP */

/* VERSION comes from version.txt: windows\build-windows.cmd writes build\version.h */
#include "version.h"

#endif /* LARPGUESS_WINDOWS_CONFIG_H */
