/*
 * Internal header for the program in src/: system headers, carrier and crypto
 * headers, then what each module shares. See src/README.md.
 */
#ifndef LG_APP_H
#define LG_APP_H

#include <sys/types.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <io.h>		/* _commit */
#endif
#include <sys/stat.h>
#include "config.h"

#ifdef HAVE_MMAP
#include <sys/mman.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <fcntl.h>
#include <math.h>
#include <string.h>
#include <errno.h>

#include "compat.h"
#ifdef LARP_NEED_GETOPT
#include <sys/stat.h>
#include "getopt_compat.h"	/* after the system headers: renames optarg etc. */
#else
#include <getopt.h>
#endif

#include "arc.h"
#include "larpguess.h"
#include "golay.h"
#include "pnm.h"
#include "jpg.h"
#include "png.h"
#include "iterator.h"
#include "ui.h"
#include "sig.h"
#include "larp.h"
#include "strong.h"
#include "blob.h"

#if defined(_WIN32) && defined(__MINGW32__)
/* cmd.exe and PowerShell do not expand *.jpg: let the C runtime do it */
extern int _dowildcard;
#endif

#ifndef MAP_FAILED
/* Some Linux systems are missing this */
#define MAP_FAILED	(void *)-1
#endif /* MAP_FAILED */

#ifdef VERSION
#define LARP_VERSION VERSION
#else
#define LARP_VERSION "unknown"
#endif
#define SCAN_ENV	"LARPGUESS_SCAN_CHILD"

#include "cli/args.h"
#include "cli/cmd_blob.h"
#include "cli/cmd_clean.h"
#include "cli/cmd_info.h"
#include "cli/cmd_keys.h"
#include "cli/cmd_wipe.h"
#include "cli/help.h"
#include "cli/options.h"
#include "cli/update.h"
#include "core/datacodec.h"
#include "core/embed.h"
#include "core/extract.h"
#include "core/handlers.h"
#include "core/memory.h"
#include "core/payload.h"
#include "util/files.h"

#endif /* LG_APP_H */
