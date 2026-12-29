# Installing BASIC-32

BASIC-32 package version: **0.21.0** (Stage 21). The bytecode container is
B32C 1.5. This release adds DOUBLE floating-point support; it is not yet the
1.0 release.

## Build and test

```sh
make clean
make
```

## Install to the default prefix

```sh
sudo make install
```

The default installation locations are:

- executable: `/usr/local/bin/basic32`
- documentation: `/usr/local/share/doc/basic32`
- examples: `/usr/local/share/basic32/examples`
- man page: `/usr/local/share/man/man1/basic32.1`

## Custom prefix

```sh
sudo make install PREFIX=/opt/basic32
```

## Package staging

Package builders can stage files without modifying the host:

```sh
make install DESTDIR=/tmp/basic32-package PREFIX=/usr
```

The resulting executable is `/tmp/basic32-package/usr/bin/basic32`.

## Uninstall

Use the same prefix used during installation:

```sh
sudo make uninstall
# or
sudo make uninstall PREFIX=/opt/basic32
```

## Verify platform boundaries and conformance

`make` includes source/bytecode conformance tests, a platform-boundary audit,
CLI smoke tests and a staged install/uninstall test. See `CONFORMANCE.md` and
`PORTABILITY-MATRIX.md`.
