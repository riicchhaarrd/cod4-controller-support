# Building

## Linux with MinGW-w64

Debian/Ubuntu:

```bash
sudo apt install g++-mingw-w64-i686 make
make clean
make
```

Arch:

```bash
sudo pacman -S mingw-w64-gcc make
make clean
make CROSS=i686-w64-mingw32-
```

Fedora package names vary by release; use the 32-bit MinGW-w64 C++ compiler package and set `CROSS` if needed.

## Output

```text
build/mss32.dll
```

## Common build failure

```text
fatal error: windows.h: No such file or directory
```

Cause: native Linux `g++` was used instead of MinGW-w64. Build with `i686-w64-mingw32-g++`.

## Clean build

```bash
make clean
make
```

## Release source archive

```bash
make dist
```

This creates a source-only archive in `dist/`. It does not include game files, the original Miles DLL, SDL2, or built binaries.
