/*
 * Larpguess - Universal Steganograpy Tool
 *
 * Copyright 1999-2001 Niels Provos <provos@citi.umich.edu>
 * Copyright 2002      Samuele Giovanni Tonon <samu@debian.org>
 * Copyright 2016      Joao Eriberto Mota Filho <eriberto@debian.org>
 * Copyright 2017      Chris Rorvick <chris@rorvick.com>
 * Copyright 2020      Robin Vobruba <hoijui.quaero@gmail.com>
 * Copyright 2021      Daniel T. Borelli <daltomi@disroot.org>
 * Features
 * - preserves frequency count based statistics
 * - multiple data embedding
 * - PRNG driven selection of bits
 * - error correcting encoding
 * - modular architecture for different selection and embedding algorithms
 */

/*
 * Copyright 1999-2001 Niels Provos <provos@citi.umich.edu>
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 * 3. All advertising materials mentioning features or use of this software
 *    must display the following acknowledgement:
 *      This product includes software developed by Niels Provos.
 * 4. The name of the author may not be used to endorse or promote products
 *    derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
 * IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
 * OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 * IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
 * NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "app.h"

#if defined(_WIN32) && defined(__MINGW32__)
/* cmd.exe and PowerShell do not expand *.jpg: let the C runtime do it */
int _dowildcard = -1;
#endif

int
main(int argc, char **argv)
{
	char *progname;
	FILE *fin = stdin, *fout = stdout;
	image *image;
	handler *srch = NULL, *dsth = NULL;
	char *param = NULL;
	unsigned char *encdata;
	bitmap bitmap;	/* Extracted bits that we may modify */
	iterator iter;
	int j, ch, derive = 0;
	stegres cumres, tmpres;
	config cfg1, cfg2;
	u_char *data = NULL, *data2 = NULL;
	int datalen;
	char *key = "Default key", *key2 = NULL;
	struct arc4_stream as, tas;
	char mark = 0, doretrieve = 0;
	char seen[512] = { 0 };	/* which flags were given */
	int markview = 0, doupdate = 0, yes = 0, from_source = 0;	/* -m <image>: show where the data sits */
	char doerror = 0, doerror2 = 0;
	char *cp, *envkey;
	int extractonly = 0, foil = 1;
	int dohelp = 0, doversion = 0, domenu = 0;
	int verb = VERB_NONE, doscan = 0, scan_child = 0, single_ok = 0;
	int nfound = 0, scan_variant = 0, scan_variants = 1;
	char defout[1024];
	char *outpath = NULL, *hidden_args[3];
	char *sig_text = NULL, *sign_path = NULL, *verify_path = NULL;
	char *keygen_name = NULL;
	int dosig = 0, dopublic = 0, key_given = 0, public_ok = 0;
	int dolarp = 0, larp_ok = 0;
	int doinfo = 0, doclean = 0, dryrun = 0, dowipe = 0, dostrong = 0, doclassic = 0;
	char *clean_out = NULL;
	const char *wipe_msg = NULL;	/* the message file as typed, before framing */
	const char *wipe_key = NULL;	/* the passphrase as typed, before key derivation */
	lgo_keys lk;
	int scan_saved_fd = -1;
	char **orig_argv;
#ifdef FOURIER
	char dofourier = 0;
#endif /* FOURIER */

	progname = argv[0];
	steg_stat = 0;
	lg_term_init();

	/* `scan` runs this program again for every image; keep the arguments
	 * as they were typed (getopt reorders them below) */
	orig_argv = checkedmalloc((argc + 1) * sizeof(*orig_argv));
	memcpy(orig_argv, argv, (argc + 1) * sizeof(*orig_argv));

	memset(&cfg1, 0, sizeof(cfg1));
	memset(&cfg2, 0, sizeof(cfg2));

	envkey = getenv("LARPGUESS_KEY");
	if (envkey != NULL && *envkey != '\0')
		key = envkey;

	if (argc == 1 && lg_isatty(STDIN_FILENO) && lg_isatty(STDERR_FILENO))
		domenu = 1;

	cp = (char *)lg_basename(argv[0]);
	if (!strcmp("larpguess-extract", cp)) {
		extractonly = 1;
		doretrieve = 1;
		argv++;
		argc--;
		goto aftergetop;
	}

	/* friendly command word: larpguess hide|read|scan ... */
	if (argc >= 2 && argv[1][0] != '-' &&
	    (verb = parse_verb(argv[1])) != VERB_NONE) {
		argv[1] = argv[0];
		argv++;
		argc--;
		domenu = 0;
		switch (verb) {
		case VERB_HELP:    dohelp = 1; break;
		case VERB_VERSION: doversion = 1; break;
		case VERB_MENU:    domenu = 1; break;
		case VERB_READ:    doretrieve = 1; single_ok = 1; break;
		case VERB_SCAN:    doretrieve = 1; doscan = 1; break;
		case VERB_SELFTEST:
			cmd_selftest();
			break;
		case VERB_UPDATE:
			doupdate = 1;
			break;
		case VERB_SIGN:
			cmd_sign_file(progname, argc, argv);
			break;
		case VERB_VERIFY:
			cmd_verify_file(progname, argc, argv);
			break;
		case VERB_FINGERPRINT:
			cmd_fingerprint(progname, argc, argv);
			break;
		case VERB_INFO:
			doinfo = 1;
			break;
		case VERB_CLEAN:
			doclean = 1;
			break;
		case VERB_KEYGEN:
			if (argc >= 2)
				keygen_name = argv[1];
			else {
				ui_err("usage: %s keygen <name>\n", progname);
				exit(1);
			}
			break;
		}
	}
	atexit(at_exit_cleanup);

	/* read command line arguments */
	while ((ch = getopt_long(argc, argv, "hVMeErmftp:s:S:i:I:k:d:D:K:x:F:o:",
	    longopts, NULL)) != -1) {
		if (ch >= 0 && ch < (int)sizeof(seen))
			seen[ch] = 1;
		if (ch == 'p' || ch == 's' || ch == 'S' || ch == 'i' ||
		    ch == 'I' || ch == 'x')
			need_number(ch, optarg);
		switch (ch) {
		case 'h':
			dohelp = 1;
			break;
		case 'V':
			doversion = 1;
			break;
		case 'M':
			domenu = 1;
			break;
		case OPT_COLOR: {
			int mode = ui_parse_mode(optarg);

			if (mode < 0) {
				ui_err("invalid --color value '%s' "
				    "(use auto, always or never)\n", optarg);
				exit(1);
			}
			ui_set_mode(mode);
			break;
		}
		case OPT_NOCOLOR:
			ui_set_mode(UI_COLOR_NEVER);
			break;
		case OPT_SIGNATURE:
			dosig = 1;
			sig_text = optarg;	/* NULL: default stamp */
			break;
		case OPT_SIGN:
			sign_path = optarg;
			break;
		case OPT_VERIFY:
			verify_path = optarg;
			break;
		case OPT_KEYGEN:
			keygen_name = optarg;
			break;
		case OPT_PUBLIC:
			dopublic = 1;
			break;
		case OPT_LARPONLY:
			dolarp = 1;
			break;
		case 'o':
			clean_out = optarg;
			break;
		case OPT_CLEAN:
			doclean = 1;
			break;
		case OPT_DRYRUN:
			dryrun = 1;
			break;
		case OPT_STRONG:	/* a --larponly variant */
			dostrong = 1;
			dolarp = 1;
			break;
		case OPT_SOURCE:
			from_source = 1;
			break;
		case OPT_YES:
			yes = 1;
			break;
		case OPT_CLASSIC:
			doclassic = 1;
			break;
		case OPT_WIPE:
			dowipe = 1;
			break;
		case OPT_NOFOIL:
			foil = 0;
			break;
		case 'F':
			if (optarg[0] == '-')
				foil = 0;
			break;
		case 'k':
			key = optarg;
			key_given = 1;
			break;
		case 'K':
			key2 = optarg;
			break;
		case 'p':
			param = optarg;
			break;
		case 'x':
			derive = atoi(optarg);
			break;
		case 'i':
			cfg1.siter = atoi(optarg);
			break;
		case 'I':
			cfg2.siter = atoi(optarg);
			break;
		case 'r':
			doretrieve = 1;
			break;
		case 't':
			steg_stat++;
			break;
		case 's':
			cfg1.siterstart = atoi(optarg);
			break;
		case 'S':
			cfg2.siterstart = atoi(optarg);
			break;
#ifdef FOURIER
		case 'f':
			dofourier = 1;
			break;
#endif /* FOURIER */
#ifndef FOURIER
		case 'f':
			ui_err("-f (Fourier transform) is not built into this copy\n");
			exit(1);
#endif
		case 'm':
			mark = 1; /* Mark bytes we modified with 255 */
			break;
		case 'd':
			data = (u_char *)optarg;
			break;
		case 'D':
			data2 = (u_char *)optarg;
			break;
		case 'e':
			doerror = 1;
			break;
		case 'E':
			doerror2 = 1;
			break;
		default:
			ui_err("try '%s --help' for usage\n", progname);
			exit(1);
		}
	}

	if (doupdate && !dohelp && !doversion) {
		if (argc != optind) {
			ui_err("usage: %s update [--source] [--yes]\n", progname);
			exit(1);
		}
		cmd_update(yes, from_source);
	}

	if (data != NULL && strcmp((char *)data, "-") == 0)
		data = (u_char *)stdin_message();

	if (dohelp) {
		print_help(stdout, progname);
		exit(0);
	}
	if (doversion) {
		print_version(stdout);
		exit(0);
	}
	if (domenu) {
		menu_run(lg_self_path(progname));
		exit(0);
	}

	if (keygen_name != NULL)
		cmd_keygen(keygen_name);

	argc -= optind;
	argv += optind;

	if (clean_out != NULL && !doclean) {
		ui_err("-o only applies to clean\n");
		exit(1);
	}
	if (doinfo || doclean) {
		int i;

		if (doinfo && doclean) {
			ui_err("use either info or --clean, not both\n");
			exit(1);
		}
		/* `hide a.png b.png --clean` must not clean (and replace) anything */
		if ((verb != VERB_NONE && verb != VERB_INFO && verb != VERB_CLEAN) ||
		    doretrieve || data != NULL || dosig || sign_path != NULL ||
		    dryrun || dowipe) {
			ui_err("%s can't be combined with hide, read or signing options\n",
			    doinfo ? "info" : "--clean");
			exit(1);
		}
		if (argc < 1 || (clean_out != NULL && argc != 1)) {
			ui_err("usage: %s %s\n", progname, doinfo ? "info <file>..." :
			    "clean <file>...   or   clean <file> -o <output>");
			exit(1);
		}
		if (doclean)
			for (i = 0; i < argc; i++)	/* check all before touching any */
				clean_check(argv[i], clean_out);
		for (i = 0; i < argc; i++)
			if (doinfo)
				info_run(argv[i], param);
			else
				clean_run(argv[i], clean_out, param);
		exit(0);
	}

	/* `-m <image> [out]` with nothing to hide: paint where the data is */
	if (mark && verb == VERB_NONE && !doretrieve && !extractonly &&
	    data == NULL && data2 == NULL && !dosig && sign_path == NULL &&
	    !dowipe && !dryrun && (argc == 1 || argc == 2)) {
		if (blob_type(argv[0])) {
			ui_err("-m marks pixels, and text, audio and video have "
			    "none; try: %s info %s\n", progname, argv[0]);
			exit(1);
		}
		if (get_handler(argv[0]) == NULL)
			unsupported_format(argv[0]);
		if (get_handler(argv[0]) == &jpg_handler) {
			ui_err("-m needs a PNG or PPM: JPEG keeps hidden data in "
			    "frequency coefficients, not in pixels\n");
			exit(1);
		}
		if (argc == 1) {
			char *dot = strrchr(argv[0], '.');

			if (dot == NULL || dot < lg_basename(argv[0])) {
				ui_err("name the output file: %s -m <image> "
				    "<output>\n", progname);
				exit(1);
			}
			snprintf(defout, sizeof(defout), "%.*s-marked%s",
			    (int)(dot - argv[0]), argv[0], dot);
			hidden_args[0] = argv[0];
			hidden_args[1] = defout;
			hidden_args[2] = NULL;
			argv = hidden_args;
			argc = 2;
		}
		if (get_handler(argv[1]) != get_handler(argv[0]) ||
		    same_file(argv[0], argv[1])) {
			ui_err("-m needs a different output file of the same "
			    "type as the image\n");
			exit(1);
		}
		markview = 1;
		doretrieve = 1;
		steg_trace = 1;	/* remember every bit the reader uses */
	}

	{
		/* hide <message> <cover words...>, or read <file words...> */
		int skip = (verb == VERB_HIDE && data == NULL) ? 1 : 0;
		char *name;

		if ((verb == VERB_HIDE || verb == VERB_READ) &&
		    argc - skip >= 2 &&
		    (name = join_name(argv + skip, argc - skip)) != NULL) {
			argv[skip] = name;
			argc = skip + 1;
			argv[argc] = NULL;
		}
	}

	if (verb == VERB_HIDE && !dohelp && !doversion && !domenu) {
		/* hide --signature <cover> <out>: a stamp, no message text */
		int stamp_only = data == NULL && (dosig || sign_path != NULL) &&
		    argc == 2 &&
		    (blob_type(argv[0]) || get_handler(argv[0]) != NULL) &&
		    (blob_type(argv[1]) || get_handler(argv[1]) != NULL);

		if (data == NULL && !stamp_only && argc >= 2 && argc <= 3) {
			/* hide <message|text> <cover> [out] */
			FILE *probe;

			if (strcmp(argv[0], "-") == 0)
				data = (u_char *)stdin_message();
			else if ((probe = fopen(argv[0], "rb")) != NULL) {
				fclose(probe);
				data = (u_char *)argv[0];
			} else
				data = (u_char *)literal_message_file(argv[0]);
			argv++;
			argc--;
		}
		if (data != NULL && argc == 1) {
			/* hide <cover>: invent an output name, cover-hidden.ext */
			char *dot = strrchr(argv[0], '.');
			const char *slash = lg_basename(argv[0]);

			if (dot == NULL || dot < slash) {
				ui_err("name the output file: %s hide <message> "
				    "<cover> <output>\n", progname);
				exit(1);
			}
			snprintf(defout, sizeof(defout), "%.*s-hidden%s",
			    (int)(dot - argv[0]), argv[0], dot);
			hidden_args[0] = argv[0];
			hidden_args[1] = defout;
			hidden_args[2] = NULL;
			argv = hidden_args;
			argc = 2;
		}
		if (data == NULL || argc != 2) {
			ui_err("usage: %s hide <message file or text> <cover image> "
			    "[output image]\n", progname);
			ui_info("put names with spaces in quotes: "
			    "\"My Song.mp3\"\n");
			exit(1);
		}
	}

	if (dopublic && (key_given || key2 != NULL || data2 != NULL)) {
		ui_err("--public stores a plain text payload that needs no passphrase; "
		    "it cannot be combined with %s\n",
		    key_given ? "-k" : (key2 != NULL ? "-K" : "-D"));
		exit(1);
	}

	/* No passphrase: hide a public message, unless an option needs the
	 * older default-key format or --classic asks for it. */
	if (!doretrieve && (data != NULL || dosig || sign_path != NULL) &&
	    !dopublic && !key_given && !(envkey != NULL && *envkey != '\0')) {
		if (dostrong) {
			ui_err("--strong needs a passphrase (-k)\n");
			exit(1);
		}
		if (!doclassic && !dolarp && key2 == NULL && data2 == NULL &&
		    ((argc >= 1 && blob_type(argv[0])) ||
		    (cfg1.siter == 0 && cfg1.siterstart == 0))) {
			struct stat st;

			/* the public frame would hide the fact that there is
			 * nothing to say */
			if (data != NULL && stat((char *)data, &st) == 0 &&
			    st.st_size == 0 && !dosig && sign_path == NULL) {
				ui_err("the message is empty\n");
				exit(1);
			}
			dopublic = 1;
			ui_warn("no passphrase: hiding a public message that anyone "
			    "with LarpGuess can read (-k KEY encrypts it)\n");
		} else
			ui_warn("no passphrase: the built-in default key is used, "
			    "so anyone with LarpGuess can read this (use -k)\n");
	}
	if (doclassic && dopublic) {
		ui_err("--classic and --public can't be combined\n");
		exit(1);
	}
	wipe_msg = (const char *)data;
	wipe_key = key;
	if (dryrun && (doretrieve || data == NULL)) {
		ui_err("--dry-run applies to hide only\n");
		exit(1);
	}
	if (dowipe) {
		if (doretrieve || data == NULL || argc != 2 || dryrun) {
			ui_err("--wipe needs: %s hide <message> <cover> <output> "
			    "--wipe -k KEY\n", progname);
			exit(1);
		}
		if (!key_given && !(envkey != NULL && *envkey != '\0') &&
		    !dopublic && !dolarp) {
			ui_err("--wipe needs -k KEY, --public or --lo, so the output "
			    "can be read back before the original is destroyed\n");
			exit(1);
		}
		if (same_file(argv[0], argv[1])) {
			ui_err("--wipe refused: the cover and the output are the same "
			    "file\n");
			exit(1);
		}
		{
			struct stat st;

			plain_file("--wipe", argv[0], &st);
			if (st.st_nlink > 1) {
				ui_err("--wipe refused: '%s' has other hard links, which "
				    "would be overwritten too\n", argv[0]);
				exit(1);
			}
			if (is_symlink(argv[1]) || stat(argv[1], &st) == 0)
				plain_file("--wipe", argv[1], &st);
			if (same_file(wipe_msg, argv[1])) {
				ui_err("--wipe refused: the output would replace the "
				    "message file\n");
				exit(1);
			}
		}
		if (data2 != NULL || key2 != NULL || doerror || doerror2 || mark ||
		    dosig || sign_path != NULL || verify_path != NULL ||
		    param != NULL || derive != 0 || cfg1.siter != 0 ||
		    cfg1.siterstart != 0) {
			ui_err("--wipe can't be combined with -D, -K, -e, -E, -m, -p, -x, "
			    "-i, -s, --signature, --sign or --verify\n");
			exit(1);
		}
	}

	if (argc >= 1 && !doscan && blob_type(argv[0])) {
		if (data2 != NULL || doerror || mark) {
			ui_err("-D, -e and -m only work with image covers\n");
			exit(1);
		}
		if (!doretrieve && !dopublic)
			dolarp = 1;
	}

	if (dolarp && (dopublic || key2 != NULL || data2 != NULL)) {
		ui_err("--larponly can't be combined with %s\n",
		    dopublic ? "--public" : (key2 != NULL ? "-K" : "-D"));
		exit(1);
	}
	if (!doretrieve && data2 != NULL && key2 == NULL) {
		ui_err("-D needs a passphrase for the second message (-K)\n");
		exit(1);
	}
	if (!doretrieve && data2 == NULL && key2 != NULL)
		ui_warn("-K is ignored without -D\n");

	if (!doretrieve && (dosig || sign_path != NULL)) {
		unsigned char seed[ED_SEEDLEN], *msg = NULL, *payload;
		unsigned char *mapped = NULL;
		const char *err = NULL;
		size_t plen;
		int mlen = 0;
		FILE *tf;

		if (sign_path != NULL) {
			int rc = lgs_load_secret(sign_path, seed);

			if (rc != 0) {
				ui_err(rc == -1 ? "can't open key file '%s': %s\n"
				    : "'%s' is not a LarpGuess secret key%s\n",
				    sign_path, rc == -1 ? strerror(errno) : "");
				exit(1);
			}
		}
		if (data != NULL) {
			mmap_file((char *)data, &mapped, &mlen);
			msg = mapped;
		} else if (sign_path != NULL && !dosig) {
			ui_err("nothing to sign: give a message with -d\n");
			exit(1);
		}
		payload = lgs_build(msg, (size_t)mlen,
		    dosig ? (sig_text ? sig_text : LGS_DEFAULT_STAMP) : NULL,
		    sign_path ? seed : NULL, &plen, &err);
		memset(seed, 0, sizeof(seed));
		if (mapped != NULL)
			munmap_file(mapped, mlen);
		if (payload == NULL) {
			ui_err("%s\n", err);
			exit(1);
		}
		if (lg_make_temp(tmp_sig_path, sizeof(tmp_sig_path), "larpguess-sig") != 0) {
			tmp_sig_path[0] = '\0';
			ui_err("can't create a temporary file: %s\n", strerror(errno));
			exit(1);
		}
		tf = fopen(tmp_sig_path, "wb");
		if (tf == NULL || fwrite(payload, 1, plen, tf) != plen ||
		    fclose(tf) != 0) {
			ui_err("can't write the temporary payload file\n");
			exit(1);
		}
		free(payload);
		data = (u_char *)tmp_sig_path;
		ui_print(stderr, "{cyn}Signature:{/} %s%s%s\n",
		    dosig ? "stamp " : "", dosig ? (sig_text ? sig_text : LGS_DEFAULT_STAMP) : "",
		    sign_path ? (dosig ? " + Ed25519 signature" : "Ed25519 signature") : "");
	}

	if (!doretrieve && dolarp && data != NULL) {
		unsigned char *mapped = NULL, *sealed;
		const char *err = NULL;
		size_t slen;
		int mlen = 0;
		FILE *tf;

		lgo_derive(key, &lk);
		mmap_file((char *)data, &mapped, &mlen);
		sealed = dostrong ?
		    lgo_seal_strong(&lk, mapped, (size_t)mlen, &slen, &err) :
		    lgo_seal(&lk, mapped, (size_t)mlen, &slen, &err);
		munmap_file(mapped, mlen);
		if (sealed == NULL) {
			ui_err("%s\n", err);
			exit(1);
		}
		if (lg_make_temp(tmp_pub_path, sizeof(tmp_pub_path), "larpguess-only") != 0) {
			tmp_pub_path[0] = '\0';
			ui_err("can't create a temporary file: %s\n", strerror(errno));
			exit(1);
		}
		tf = fopen(tmp_pub_path, "wb");
		if (tf == NULL || fwrite(sealed, 1, slen, tf) != slen ||
		    fclose(tf) != 0) {
			ui_err("can't write the temporary payload file\n");
			exit(1);
		}
		free(sealed);
		data = (u_char *)tmp_pub_path;
		ui_print(stderr, "{cyn}Payload:{/} {yel}larponly{/}\n");
		if (strcmp(key, "Default key") == 0)
			ui_print(stderr, "{dim}(no -k: anyone with LarpGuess can read it){/}\n");
		key = lk.place;
	}

	if (!doretrieve && dopublic && data != NULL) {
		/* frame the payload as "LGP1" + payload + CRC-32; it is then
		 * hidden as plain text with the fixed public key */
		unsigned char *mapped = NULL, *framed;
		const char *err = NULL;
		size_t flen;
		int mlen = 0;
		FILE *tf;

		mmap_file((char *)data, &mapped, &mlen);
		framed = lgs_pub_wrap(mapped, (size_t)mlen, &flen, &err);
		munmap_file(mapped, mlen);
		if (framed == NULL) {
			ui_err("%s\n", err);
			exit(1);
		}
		if (lg_make_temp(tmp_pub_path, sizeof(tmp_pub_path), "larpguess-pub") != 0) {
			tmp_pub_path[0] = '\0';
			ui_err("can't create a temporary file: %s\n", strerror(errno));
			exit(1);
		}
		tf = fopen(tmp_pub_path, "wb");
		if (tf == NULL || fwrite(framed, 1, flen, tf) != flen ||
		    fclose(tf) != 0) {
			ui_err("can't write the temporary payload file\n");
			exit(1);
		}
		free(framed);
		data = (u_char *)tmp_pub_path;
		key = LGS_PUBLIC_KEY;
		cfg1.flags |= STEG_PUBLIC;
		ui_print(stderr, "{cyn}Payload:{/} {yel}public{/} - plain text, no passphrase; "
		    "anyone can read it%s\n", sign_path != NULL ? "" :
		    " {dim}(unsigned: use --sign so readers can check the author){/}");
	}

	if (doscan) {
		if (argc < 1) {
			ui_err("usage: %s scan [-k key] <image>...\n", progname);
			exit(1);
		}
		scan_variants = doerror ? 1 : 2;	/* plain, then error-correcting */

		/* We are the child of a `scan`: look at one image only, as a
		 * quiet `read`. The parent says which image and variant. */
		if ((cp = getenv(SCAN_ENV)) != NULL && *cp != '\0') {
			int sk = -1, sv = 0;

			if (sscanf(cp, "%d,%d", &sk, &sv) == 2 && sk >= 0 &&
			    sk < argc) {
				scan_child = 1;
				argv += sk;
				argc = 1;
				if (doerror || sv == 1)
					doerror = 1;
			}
		}
	}

 aftergetop:
	if (doscan && !scan_child) {
		int k;

		fflush(NULL);
		for (k = 0; k < argc; k++) {
			int found = 0;

			if (get_handler(argv[k]) == NULL) {
				ui_print(stderr, "{yel}skip{/}  %s {dim}(not a JPEG/PNG/PNM image){/}\n",
				    argv[k]);
				continue;
			}
			for (scan_variant = 0; scan_variant < scan_variants && !found;
			    scan_variant++) {
				char spec[32];
				int rc;

				/* run ourselves again as a quiet `read` of this file */
				snprintf(spec, sizeof(spec), "%d,%d", k, scan_variant);
				lg_setenv(SCAN_ENV, spec);
				rc = lg_spawn_wait(lg_self_path(progname), orig_argv);
				lg_unsetenv(SCAN_ENV);
				if (rc < 0) {
					ui_err("could not run %s: %s\n", progname,
					    strerror(errno));
					exit(1);
				}
				if (rc == 0)
					found = 1;
			}
			if (found)
				nfound++;
			else
				ui_print(stderr, "{dim}none{/}  %s {dim}(no message with this key){/}\n",
				    argv[k]);
		}
		exit(nfound ? 0 : 1);
	}

	/* with no file named, the image comes from stdin: not from a person */
	if (argc == 0 && !scan_child && (doretrieve || data != NULL) &&
	    lg_isatty(STDIN_FILENO)) {
		ui_err("name a file: %s %s\n", progname, doretrieve ?
		    "r <file> [output]" : "h <message> <cover> [output]");
		exit(1);
	}

	if (!doscan && !extractonly && !scan_child && !markview)
		warn_ignored(seen, doretrieve, data2 != NULL,
		    argc >= 1 && blob_type(argv[0]),
		    argc >= 2 && get_handler(argv[1]) == &jpg_handler);

	/* `-r file` prints to the screen, like `read file` */
	if (doretrieve && !doscan && argc == 1)
		single_ok = 1;

	if ((argc != 2 && argc != 0 && !(argc == 1 && (single_ok || scan_child))) ||
	    (extractonly && argc != 2) ||
	    (!doretrieve && !extractonly && data == NULL)) {
		if (!doretrieve && !extractonly && data == NULL && argc == 0)
			ui_err("nothing to do: give a message with -d or use -r "
			    "to extract\n");
		else if (argc == 1 && data == NULL && !doretrieve &&
		    !extractonly)
			ui_err("nothing to hide in '%s'. To read it: %s r %s   "
			    "To hide in it: %s h <message> %s\n", argv[0],
			    progname, argv[0], progname, argv[0]);
		else
			ui_err("expected <input file> and <output file>\n");
		ui_info("try '%s --help' for usage\n", progname);
		exit(1);
	}

	if (argc >= 1 && !doscan && !extractonly && blob_type(argv[0])) {
		if (!doretrieve && blob_type(argv[1]) != blob_type(argv[0])) {
			ui_err("the output must be the same kind of file as the "
			    "cover\n");
			exit(1);
		}
		if (doretrieve && argc == 2 && same_file(argv[0], argv[1])) {
			ui_err("refusing to overwrite the cover with the "
			    "extracted message\n");
			exit(1);
		}
		blob_run(blob_type(argv[0]), argv, argc,
		    doretrieve ? NULL : (const char *)data, key, verify_path,
		    dopublic, !dopublic && (dolarp || key_given ||
		    (envkey != NULL && *envkey != '\0')), dryrun);
		if (dowipe)
			wipe_cover(lg_self_path(progname), wipe_msg, argv[0],
			    argv[1], wipe_key, dopublic, dolarp);
		return 0;
	}

	if (argc >= 1) {
		srch = get_handler(argv[0]);
		if (srch == NULL) {
			unsupported_format(argv[0]);
		}
		if (!doretrieve) {
			dsth = get_handler(argv[1]);
			if (dsth == NULL) {
				unsupported_format(argv[1]);
			}
		}
		fin = fopen(argv[0], "rb");
		if (fin == NULL) {
			ui_err("Can't open input file '%s': ", argv[0]);
			perror("fopen");
			exit(1);
		}
		if (argc == 2) {
			if (doretrieve && same_file(argv[0], argv[1])) {
				ui_err("refusing to overwrite the image with the "
				    "extracted message\n");
				exit(1);
			}
			outpath = argv[1];
		} else if (scan_child) {
			fout = lg_tmpfile();
			if (fout == NULL)
				exit(1);
			scan_saved_fd = lg_dup(STDERR_FILENO);
			if (freopen(LG_DEVNULL, "w", stderr) == NULL)
				exit(1);
		} else {
			fout = stdout;
			if (!lg_isatty(STDOUT_FILENO))
				lg_set_binary(stdout);
		}
	} else {
		fin = stdin;
		fout = stdout;
		/* PPM filter: raw bytes in, raw bytes out */
		lg_set_binary(stdin);
		lg_set_binary(stdout);

		srch = dsth = get_handler(".ppm");
	}

	/* Initialize Golay-Tables for 12->23 bit error correction */
	if (doerror || doerror2) {
		fprintf(stderr, "Initialize encoding/decoding tables\n");
		init_golay();
	}

	ui_print(stderr, "{cyn}Reading{/} %s....\n", argc > 0 ? argv[0] : "(stdin)");
	image = srch->read(fin);

	if (extractonly) {
		int bits;
		/* Wen extracting get the bitmap from the source handler */
		srch->get_bitmap(&bitmap, image, STEG_RETRIEVE);

		fprintf(stderr, "Writing %d bits\n", bitmap.bits);
		if (outpath != NULL)
			fout = open_output(outpath);
		bits = (int)lg_htonl((u_int32_t)bitmap.bits);
		fwrite(&bits, 1, sizeof(int), fout);
		fwrite(bitmap.bitmap, bitmap.bytes, sizeof(char), fout);
		if (fflush(fout) != 0 || ferror(fout)) {
			ui_err("error while writing the output\n");
			exit(1);
		}
		cleanup_path = NULL;
		exit (0);
	} else if (doretrieve)
		/* Wen extracting get the bitmap from the source handler */
		srch->get_bitmap(&bitmap, image, STEG_RETRIEVE);
	else {
		/* Initialize destination data handler */
		dsth->init(param);
		/* When embedding the destination format determines the bits */
		dsth->get_bitmap(&bitmap, image, 0);
	}
	ui_print(stderr, "{cyn}Extracting usable bits:{/}   %d bits\n", bitmap.bits);

	if (doerror)
		cfg1.flags |= STEG_ERROR;

	if (!doretrieve) {
		if (mark) {
			if (dsth == &jpg_handler)
				ui_warn("-m has no effect on JPEG; use a PNG or PPM\n");
			cfg1.flags |= STEG_MARK;
		}
		if (foil) {
			dsth->preserve(&bitmap, -1);
			if (bitmap.maxcorrect)
				fprintf(stderr,
					"Correctable message size: %zu bits, %0.2f%%\n",
					bitmap.maxcorrect,
					(float)100*bitmap.maxcorrect/bitmap.bits);
		}

		if (do_embed(&bitmap, data, key, strlen(key), &cfg1, &cumres) < 0) {
			ui_err("nothing was written: use a larger image, a smaller "
			    "message or another passphrase\n");
			exit(1);
		}

		if (key2 && data2) {
			char *derivekey;
			size_t dlen = strlen(key2) + 16;
			int i;

			/* Flags from first configuration are being copied */
			cfg2.flags = cfg1.flags;
			if (doerror2)
				cfg2.flags |= STEG_ERROR;
			else
				cfg2.flags &= ~STEG_ERROR;

			derivekey = checkedmalloc(dlen);
			for (j = -1, i = 0; i <= derive && j < 0; i++) {
				/* the first try is the key itself, in full */
				if (i == 0)
					snprintf(derivekey, dlen, "%s", key2);
				else
					snprintf(derivekey, dlen, "%s%d", key2, i);

				j = do_embed(&bitmap, data2,
					     derivekey, strlen(derivekey),
					     &cfg2, &tmpres);
			}
			free(derivekey);

			if (j < 0) {
				ui_err("Failed to find embedding.\n");
				exit (1);
			}

			cumres.changed += tmpres.changed;
			cumres.bias += tmpres.bias;
		}

		if (foil) {
			int i, count;
			double mean, dev;
			int n;
			u_char cbit;
			u_char *pbits = bitmap.bitmap;
			signed char *bdata = bitmap.data;
			u_char *plocked = bitmap.locked;

			memset(steg_offset, 0, sizeof(steg_offset));
			steg_foil = steg_foilfail = 0;

			for (i = 0; i < bitmap.bits; i++) {
				if (!TEST_BIT(plocked, i))
					continue;

				cbit = TEST_BIT(pbits, i) ? 1 : 0;

				if (cbit == (bdata[i] & 0x01))
					continue;

				n = bitmap.preserve(&bitmap, i);
				if (n > 0) {
					/* Actual modificaton */
					n = abs(n - i);
					if (n > MAX_SEEK)
						n = MAX_SEEK;

					steg_offset[n - 1]++;
				}
			}

			/* Indicates that we are done with the image */
			bitmap.preserve(&bitmap, bitmap.bits);

			/* Calculate statistics */
			count = 0;
			mean = 0;
			for (i = 0; i < MAX_SEEK; i++) {
				count += steg_offset[i];
				mean += steg_offset[i] * (i + 1);
			}
			if (count > 0)
				mean /= count;

			dev = 0;
			for (i = 0; i < MAX_SEEK; i++) {
				const double sq = (i + 1 - mean) * (i + 1 - mean);
				dev += steg_offset[i] * sq;
			}

			fprintf(stderr, "Foiling statistics: "
				"corrections: %d, failed: %d, "
				"offset: %f +- %f\n",
				steg_foil, steg_foilfail,
				mean, count > 1 ? sqrt(dev / (count - 1)) : 0.0);
		}

		ui_print(stderr, "{grn}{b}Total bits changed:{/} %d (change %d + bias %d)\n",
			cumres.changed + cumres.bias,
			cumres.changed, cumres.bias);
		if (dryrun) {
			ui_print(stderr, "{grn}dry run:{/} the message fits; nothing "
			    "was written\n");
			exit(0);
		}
		fprintf(stderr, "Storing bitmap into data...\n");
		dsth->put_bitmap (image, &bitmap, cfg1.flags);

#ifdef FOURIER
		if (dofourier)
			fft_image(image->x, image->y, image->depth,
				  image->img);
#endif /* FOURIER */

		ui_print(stderr, "{grn}Writing{/} %s....\n", argc > 1 ? argv[1] : "(stdout)");
		if (outpath != NULL)
			fout = open_output(outpath);
		dsth->write(fout, image);
		finish_output(fout);
	} else {
		/*
		 * Public payloads need no passphrase. With --public only they
		 * are looked for; with no -k/$LARPGUESS_KEY they are tried
		 * first and the classic default-key path is the fallback.
		 * With a passphrase only the classic (encrypted) path runs.
		 */
		if (!dolarp && (dopublic || !(key_given ||
		    (envkey != NULL && *envkey != '\0')))) {
			int prc;

			if (markview)
				memset(bitmap.locked, 0, bitmap.bytes);
			prc = public_retrieve(&bitmap, cfg1.flags, &data,
			    &datalen);

			if (prc == LGP_DAMAGED) {
				ui_err("damaged public payload: it is truncated or its "
				    "checksum does not match (the image was altered or "
				    "recompressed?)\n");
				exit(1);
			}
			if (prc == LGP_OK)
				public_ok = 1;
			else if (dopublic) {
				ui_err("no public payload found in %s (not hidden with --public; "
				    "if it was hidden with -e, add -e)\n",
				    argc > 0 ? argv[0] : "(stdin)");
				exit(1);
			}
		}

		if (!public_ok) {
			if (markview)
				memset(bitmap.locked, 0, bitmap.bytes);
			if (larp_retrieve(&bitmap, cfg1.flags, key, &data,
			    &datalen) == 0) {
				larp_ok = 1;
				ui_print(stderr, "{cyn}Payload:{/} {yel}larponly{/}\n");
			} else if (dolarp) {
				ui_err("no --larponly payload found (wrong passphrase, "
				    "altered image, or add -e if it was used)\n");
				exit(1);
			}
		}

		if (!public_ok && !larp_ok) {
			/* Initialize random data stream */
			arc4_initkey(&as,  "Encryption", key, strlen(key));
			tas = as;

			iterator_init(&iter, &bitmap, key, strlen(key));

			if (markview)
				memset(bitmap.locked, 0, bitmap.bytes);
			encdata = steg_retrieve(&datalen, &bitmap, &iter, &as,
			    cfg1.flags | (markview ? STEG_PROBE : 0));
			if (encdata == NULL) {
				ui_err("no hidden data found in %s%s. -m shows where "
				    "data sits, so hide something first: %s hide "
				    "<message> %s out.png\n", argv[0],
				    key_given ? " with this passphrase" :
				    " (if it has a passphrase, add -k)",
				    progname, argv[0]);
				exit(1);
			}

			data = decode_data(encdata, &datalen, &tas, cfg1.flags);
			free(encdata);
			if (datalen < 0) {
				ui_err("error-correcting decode failed (wrong passphrase, "
				    "or not hidden with -e)\n");
				exit(1);
			}
		}

		check_trailer(data, &datalen, verify_path, public_ok);
		if (markview) {
			size_t i, n = 0;

			for (i = 0; i < (size_t)bitmap.bits; i++)
				n += TEST_BIT(bitmap.locked, i) != 0;
			srch->put_bitmap(image, &bitmap, STEG_MARK);
			fout = open_output(outpath);
			srch->write(fout, image);
			finish_output(fout);
			cleanup_path = NULL;
			ui_print(stderr, "{grn}marked:{/} %lu of %lu colour samples "
			    "hold the message; they are the bright dots in %s\n",
			    (unsigned long)n, (unsigned long)bitmap.bits, outpath);
			if (!public_ok && !larp_ok)
				ui_warn("the old format has no check: if nothing was "
				    "hidden with this key, these marks mean nothing\n");
			return 0;
		}
		if (outpath != NULL)
			fout = open_output(outpath);
		fwrite(data, datalen, sizeof(u_char), fout);
		if (!scan_child)
			finish_output(fout);
		free(data);

		if (scan_child) {
			FILE *rep = lg_fdopen(scan_saved_fd, "w");

			if (rep == NULL)
				exit(1);
			fflush(fout);
			rewind(fout);
			{
				int c0, text = 1, maybe;
				long cnt = 0, ok = 0;

				while (cnt < 60 && (c0 = fgetc(fout)) != EOF) {
					cnt++;
					if (c0 == '\n' || c0 == '\r' || c0 == '\t' ||
					    (c0 >= 32 && c0 <= 126))
						ok++;
				}
				text = cnt > 0 && ok * 10 >= cnt * 9;
				maybe = !text;
				if (maybe)
					ui_print(rep, "{yel}{b}MAYBE{/} %s {dim}(%d bytes%s){/}\n",
					    argv[0], datalen,
					    doerror ? ", error-correcting" : "");
				else
					ui_print(rep, "{grn}{b}FOUND{/} %s {dim}(%d bytes%s){/}\n",
					    argv[0], datalen,
					    doerror ? ", error-correcting" : "");
			}
			print_preview(rep, fout, datalen);
			fflush(rep);
			exit(0);
		}
	}

	free(bitmap.bitmap);
	free(bitmap.locked);

	free_pnm(image);

	if (dowipe && !doretrieve && data != NULL && outpath != NULL)
		cleanup_path = NULL;	/* never delete the hidden copy from here on */
	if (dowipe && !doretrieve && data != NULL && outpath != NULL)
		wipe_cover(lg_self_path(progname), wipe_msg, argv[0],
		    outpath, wipe_key, dopublic, dolarp);
	cleanup_path = NULL;	/* success: keep the output file */
	lgo_wipe(&lk);
	return 0;
}
