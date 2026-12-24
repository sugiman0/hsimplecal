# Build:   make
# Install: sudo make install            (PREFIX=/usr/local by default)
#
# Build needs a C++17 compiler, pkg-config and the GTK3 headers (libgtk-3-dev).
# Running needs only GTK3. No Python, no hijridate: the Umm al-Qura data is
# compiled in (src/HijriData.hpp).
#
# For maintainers (these two need Python and the hijridate package):
#   make regen [HIJRIDATE_SRC=/path/to/hijridate/src]   refresh src/HijriData.hpp
#   make check [HIJRIDATE_SRC=...]                      compare with hijridate
# `make selftest` runs the checks that need no Python.

PREFIX  ?= /usr/local
DESTDIR ?=
BINDIR  := $(PREFIX)/bin
DATADIR := $(PREFIX)/share/hsimplecal
MANDIR  ?= $(PREFIX)/share/man

CXX        ?= g++
PKG_CONFIG ?= pkg-config
CXXFLAGS   ?= -O2

# Flags the build cannot do without are kept apart from CPPFLAGS, CXXFLAGS and
# LDFLAGS, so distributions can override those on the make command line (Void's
# gnu-makefile build style does) without breaking the build.
# TIME64 keeps "today" working after 19 January 2038 on 32-bit systems (no effect
# on 64-bit ones).
TIME64        := -D_TIME_BITS=64 -D_FILE_OFFSET_BITS=64
PKGS          := gtk+-3.0
NEED_CXXFLAGS := -std=c++17 -Wall -Wextra $(TIME64) $(shell $(PKG_CONFIG) --cflags $(PKGS))
NEED_LIBS     := $(shell $(PKG_CONFIG) --libs $(PKGS))

SRC := $(wildcard src/*.cpp)
OBJ := $(patsubst src/%.cpp,build/%.o,$(SRC))
HDR := $(wildcard src/*.hpp)

# Tests do not need GTK.
TESTFLAGS := -std=c++17 -O2 -Wall -Wextra $(TIME64) -Isrc
PYTHON    ?= python3
HIJRIDATE_ARG = $(if $(HIJRIDATE_SRC),--hijridate-src "$(HIJRIDATE_SRC)")

all: hsimplecal

hsimplecal: $(OBJ)
	$(CXX) $(LDFLAGS) -o $@ $^ $(NEED_LIBS) $(LDLIBS)

build/%.o: src/%.cpp $(HDR) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(NEED_CXXFLAGS) -c -o $@ $<

build:
	mkdir -p build

build/selftest: tests/selftest.cpp src/Hijri.cpp $(HDR) | build
	$(CXX) $(TESTFLAGS) -o $@ tests/selftest.cpp src/Hijri.cpp

build/dump: tests/dump.cpp src/Hijri.cpp $(HDR) | build
	$(CXX) $(TESTFLAGS) -o $@ tests/dump.cpp src/Hijri.cpp

selftest: build/selftest
	./build/selftest

check: selftest build/dump
	$(PYTHON) tests/compare_with_hijridate.py build/dump $(HIJRIDATE_ARG)

regen:
	$(PYTHON) tools/gen_hijri_data.py $(HIJRIDATE_ARG) -o src/HijriData.hpp

install: all
	install -Dm755 hsimplecal $(DESTDIR)$(BINDIR)/hsimplecal
	install -Dm644 doc/hsimplecal.1 $(DESTDIR)$(MANDIR)/man1/hsimplecal.1
	install -Dm644 config.example $(DESTDIR)$(DATADIR)/config.example
	install -Dm644 third_party/LICENSE-hijridate $(DESTDIR)$(DATADIR)/LICENSE-hijridate

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/hsimplecal $(DESTDIR)$(MANDIR)/man1/hsimplecal.1
	rm -rf $(DESTDIR)$(DATADIR)

clean:
	rm -rf build hsimplecal

.PHONY: all selftest check regen install uninstall clean
