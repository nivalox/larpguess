# windows

Native build, no autotools. Run from the project root:

```bat
windows\build-windows.cmd            :: or add msvc, gcc or clang
windows\run-tests.cmd
```

The result is `build\larpguess.exe`. `installer.iss` is the Inno Setup script
for the per-user installer, and `config.h` replaces the one `configure` writes
on other systems.
