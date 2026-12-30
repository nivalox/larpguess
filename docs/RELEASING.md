# Releasing

1. Put the new number in `version.txt`. Nothing else holds a version.
2. Add the release to the top of `docs/CHANGELOG.md`.
3. Update `README.md` and `extras/man/*.txt` if behavior or options changed, then run
   `extras/man/create-man.sh` (needs `txt2man`) to rebuild `extras/man/*.1.in`.
4. Run `./setup.sh -n -c`; on Windows, `windows\build-windows.cmd` and
   `windows\run-tests.cmd`.
5. Check the man page: `man ./man/larpguess.1` after configure.

## Signed releases

`larp update` installs only source signed with the release key.

Set up once:

1. Build and install LarpGuess, then run `sh scripts/make-release-key.sh`.
   Commit `src/cli/release_key.h`. Back up the secret key; never commit it.
2. On GitHub, under Settings, Environments, create `release`. Limit it to the
   `master` branch and add yourself as a required reviewer.
3. Add the secret: `gh secret set LARPGUESS_SIGNING_KEY --env release < ~/larpguess-release-key/release.key`

Each release: change `version.txt` and push to `master`, then approve the run.
`.github/workflows/release.yml` builds Linux, Termux and Windows files, signs
them and publishes the release. `larp update` installs the build for the device,
or the signed source with `--source`.

Signing by hand instead keeps the secret off GitHub, which is safer. Download
the files from the build run, give them the fixed names (`larpguess-<platform>.tar.gz`,
`larpguess-source.tar.gz`), then:

```sh
for f in larpguess-*.tar.gz; do larp sign "$f" ~/larpguess-release-key/release.key; done
gh release create v0.7.3 larpguess-*.tar.gz larpguess-*.sig --latest
```

If you lose the secret key or it leaks, make a new one. Installed copies trust
only the old one, so their users must reinstall by hand.
