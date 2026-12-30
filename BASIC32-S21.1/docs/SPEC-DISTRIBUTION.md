# BASIC-32 Distribution and Installation

The executable is built as `build/basic32`. `make install` installs the
executable, README, installation instructions, all `SPEC-*.md` documents,
user/porting/debugger guides, BASIC examples and `man/basic32.1`.

Variables:

- `PREFIX` defaults to `/usr/local`.
- `BINDIR` defaults to `$(PREFIX)/bin`.
- `DATADIR` defaults to `$(PREFIX)/share`.
- `DOCDIR`, `EXAMPLESDIR` and `MANDIR` can be overridden individually.
- `DESTDIR` provides package staging without changing the final paths.

Use `make uninstall` with the same prefix and directory overrides to remove the
installed files. See `INSTALL.md`.
