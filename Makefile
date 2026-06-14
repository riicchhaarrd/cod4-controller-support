# Linux-hosted Windows x86 build.
# GNU make has a built-in CXX=g++, so do not use `CXX ?=` here.
# Override from the command line if needed: make CROSS=i686-w64-mingw32-

PROJECT := iw3-controller-proxy
VERSION := v14-github-ready

CROSS ?= i686-w64-mingw32-
CXX := $(CROSS)g++
STRIP := $(CROSS)strip

OUT_DIR := build
DIST_DIR := dist
OUT_DLL := $(OUT_DIR)/mss32.dll
DIST_ZIP := $(DIST_DIR)/$(PROJECT)-$(VERSION)-source.zip

CXXFLAGS := -O2 -std=c++17 -Wall -Wextra -fno-exceptions -fno-rtti
LDFLAGS := -shared -static-libgcc -static-libstdc++ -Wl,--enable-stdcall-fixup
LIBS := -lkernel32 -luser32

SOURCE_FILES := \
	README.md \
	LICENSE \
	NOTICE.md \
	CHANGELOG.md \
	CONTRIBUTING.md \
	SECURITY.md \
	Makefile \
	build_linux_mingw.sh \
	controller_proxy.ini \
	mss32.def \
	src/controller_proxy.cpp \
	tools/scan_iw3mp_hooks.py \
	tools/inspect_installshield_singleimage.py \
	docs/BUILDING.md \
	docs/CONFIG.md \
	docs/CONTROLS.md \
	docs/INSTALL.md \
	docs/KNOWN_EXES.md \
	docs/TECHNICAL.md \
	docs/TROUBLESHOOTING.md \
	.github/workflows/build.yml \
	.github/ISSUE_TEMPLATE/bug_report.md \
	.github/ISSUE_TEMPLATE/exe_profile.md \
	.github/ISSUE_TEMPLATE/config.yml \
	.gitignore \
	.editorconfig

all: $(OUT_DLL)

check-tools:
	@command -v "$(CXX)" >/dev/null 2>&1 || { \
		echo "error: $(CXX) not found"; \
		echo "This project must be built with the 32-bit Windows MinGW-w64 cross-compiler, not native g++."; \
		echo "Debian/Ubuntu: sudo apt install g++-mingw-w64-i686"; \
		echo "Arch:          sudo pacman -S mingw-w64-gcc"; \
		echo "Fedora:        install the 32-bit MinGW-w64 C++ compiler package"; \
		exit 1; \
	}
	@"$(CXX)" -v 2>&1 | grep -qiE 'mingw|w64' || { \
		echo "error: $(CXX) does not look like a MinGW-w64 compiler"; \
		echo "Do not build this DLL with native Linux g++; it cannot provide windows.h or emit a PE32 DLL."; \
		exit 1; \
	}

$(OUT_DIR):
	mkdir -p $(OUT_DIR)

$(OUT_DLL): check-tools src/controller_proxy.cpp mss32.def | $(OUT_DIR)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ src/controller_proxy.cpp mss32.def $(LIBS)
	-$(STRIP) $@

prepare-dist:
	mkdir -p $(DIST_DIR)

dist: prepare-dist
	@rm -f $(DIST_ZIP)
	zip -q $(DIST_ZIP) $(SOURCE_FILES)
	@echo "created $(DIST_ZIP)"

clean:
	rm -rf $(OUT_DIR)

clean-dist:
	rm -rf $(DIST_DIR)

.PHONY: all clean clean-dist check-tools prepare-dist dist
