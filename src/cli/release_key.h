/*
 * The public half of the release signing key, as 64 hex digits. `larp update`
 * installs only source signed by the matching secret key. Fill it in with
 * scripts/make-release-key.sh. While it is empty, `larp update` refuses.
 */
#ifndef LARP_RELEASE_KEY
#define LARP_RELEASE_KEY ""
#endif
