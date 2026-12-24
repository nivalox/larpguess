# Releasing

1. Put the new number in `version.txt`. Nothing else holds a version.
2. Add the release to the top of `info/CHANGELOG.md`.
3. Update `README.md` and `man/*.txt` if behavior or options changed, then run
   `man/create-man.sh` (needs `txt2man`) to rebuild `man/*.1.in`.
4. Run `./setup.sh -n -c`; on Windows, `windows\build-windows.cmd` and
   `windows\run-tests.cmd`.
5. Check the man page: `man ./man/larpguess.1` after configure.
