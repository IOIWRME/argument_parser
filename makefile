# =============================================================================
# Makefile for a header-only library
#
#   make install               copy headers to $(INCLUDEDIR)/$(INCSUBDIR)
#   make install PREFIX=/usr/local
#   make install DESTDIR=/tmp/pkgroot PREFIX=/usr     (for packagers)
#   make install INCSUBDIR=     put headers directly in include/ (no subfolder)
#   make check                 compile every header on its own (sanity check)
#   make test                  build every test_src/**/*.cpp into test_bin/
#                              (debug: test_bin/foo-debug, -g, no optimization)
#   make test BUILD=release    optimized tests: test_bin/foo
#   make clean | uninstall     clean removes both builds' tests
#
# Any variable marked "?=" can be overridden on the command line or via the
# environment, so most people never need to edit this file.
# =============================================================================

# ---- Project settings (edit these) ------------------------------------------
# Library name. Defaults to the project folder name.
NAME       ?= $(notdir $(CURDIR))
incdir     ?= inc
# Tests: each .cpp under testsrcdir becomes its own binary under testdir,
# e.g. test_src/foo.cpp -> test_bin/foo
testsrcdir ?= test_src
testdir    ?= test_bin
# Language flags the headers require (used by `make check`).
CXXSTD     ?= -std=c++26 -freflection

# ---- Where things get installed ---------------------------------------------
PREFIX     ?= $(HOME)/.local
INCLUDEDIR ?= $(PREFIX)/include
# Headers go in $(INCLUDEDIR)/$(INCSUBDIR)/. Set empty for a flat include dir.
INCSUBDIR  ?= $(NAME)
# Staging root for packagers; leave empty for a normal install.
DESTDIR    ?=

# ---- Where local (non-system) dependencies live -----------------------------
DEPS_PREFIX ?= $(HOME)/.local

# ---- Build modes (for the tests) ---------------------------------------------
# BUILD=debug (the default) or BUILD=release. A release test has the bare
# name (test_bin/foo); a debug one has DEBUG_SUFFIX on it (test_bin/foo-debug).
BUILD         ?= debug
DEBUG_FLAGS   ?= -g -O0
RELEASE_FLAGS ?= -O2 -g
DEBUG_SUFFIX  ?= -debug

# ---- Standard user-facing flags (override freely) ---------------------------
# Added after the mode's flags, so they can override them.
CPPFLAGS ?=
CXXFLAGS ?= -Wall
LDFLAGS  ?=
LDLIBS   ?=

# ---- Internals (rarely need editing) ----------------------------------------
ifeq ($(BUILD),release)
MODE_FLAGS := $(RELEASE_FLAGS)
SUFFIX     :=
else ifeq ($(BUILD),debug)
MODE_FLAGS := $(DEBUG_FLAGS)
SUFFIX     := $(DEBUG_SUFFIX)
else
$(error BUILD must be debug or release, not '$(BUILD)')
endif

hdr := $(patsubst $(incdir)/%,%,$(shell find $(incdir) -type f \( -name '*.h' -o -name '*.hpp' \)))

test_src := $(shell find $(testsrcdir) -name '*.cpp' 2>/dev/null)
test_bin := $(patsubst $(testsrcdir)/%.cpp,$(testdir)/%$(SUFFIX),$(test_src))
test_dep := $(addsuffix .d,$(test_bin))

.PHONY: all install uninstall check test clean
all:
	@echo "Header-only library: nothing to build. Try 'make test', 'make check' or 'make install'."

test: $(test_bin)

$(test_bin): $(testdir)/%$(SUFFIX): $(testsrcdir)/%.cpp
	@mkdir -p $(@D)
	$(CXX) -I$(incdir) -I$(DEPS_PREFIX)/include $(CPPFLAGS) $(CXXSTD) $(MODE_FLAGS) $(CXXFLAGS) \
		-MMD -MP -MT $@ -MF $@.d $< -L$(DEPS_PREFIX)/lib $(LDFLAGS) -o $@ $(LDLIBS)

clean:
	rm -rf $(testdir)

install:
	install -d $(DESTDIR)$(INCLUDEDIR)/$(INCSUBDIR)
	tar -cf - -C $(incdir) $(hdr) | tar -xf - -C $(DESTDIR)$(INCLUDEDIR)/$(INCSUBDIR)

# This uses $(if) and not ifneq, which make would check before it has read the rest of this
# file. If INCSUBDIR was set to nothing further down, then that removed all of INCLUDEDIR.
uninstall:
	$(if $(strip $(INCSUBDIR)),rm -rf $(DESTDIR)$(INCLUDEDIR)/$(INCSUBDIR),cd $(DESTDIR)$(INCLUDEDIR) && rm -f $(hdr))

# Each header must compile when included by itself.
check:
	@for h in $(hdr); do \
		echo "checking $$h"; \
		echo "#include \"$$h\"" | $(CXX) -x c++ $(CXXSTD) $(MODE_FLAGS) $(CXXFLAGS) \
			-I$(incdir) -I$(DEPS_PREFIX)/include $(CPPFLAGS) -fsyntax-only - || exit 1; \
	done

-include $(test_dep)
