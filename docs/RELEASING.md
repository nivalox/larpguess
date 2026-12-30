# Releasing

1. Put the new number in `version.txt`. Nothing else holds a version.
2. Add the release to the top of `docs/CHANGELOG.md`.
3. Update `README.md` and `extras/man/*.txt` if behavior or options changed, then run
   `extras/man/create-man.sh` (needs `txt2man`) to rebuild `extras/man/*.1.in`.
4. Run `./setup.sh -n -c`; on Windows, `windows\build-windows.cmd` and
   `windows\run-tests.cmd`.
5. Check the man page: `man ./man/larpguess.1` after configure.

## Releases

Change `version.txt` and push to `master`. `.github/workflows/release.yml`
builds every platform and publishes the release that `larp update` downloads.
Nothing needs setting up.
