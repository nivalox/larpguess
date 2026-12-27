# no network during tests (--help checks for a newer version)
AM_TESTS_ENVIRONMENT = LARPGUESS_NO_UPDATE_CHECK=1; export LARPGUESS_NO_UPDATE_CHECK;

TESTS = embed_extract_jpg.sh \
        aliases.sh \
        embed_extract_pnm.sh \
        embed_extract_ppm.sh \
        embed_extract_png.sh \
        sign.sh \
        public.sh \
        robust.sh \
        blob.sh \
        clean.sh \
        compat.sh \
        strong.sh \
        defaults.sh \
        layout.sh \
        test_seek.sh

CLEANFILES =  alias-* \
              test-with-message.jpg \
              test-with-message.pnm \
              test-with-message.ppm \
              png-out.* png-msg.txt sig-* pub-* rob-* seek-message.txt clean.tmp compat.tmp strong.tmp defaults.tmp

EXTRA_DIST = $(TESTS) compat message.txt test.jpg test.pnm test.ppm \
             test*.png make_png_fixtures.py

distclean-local:
	rm -f out.jpg
