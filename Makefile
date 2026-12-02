CXX ?= g++
.DEFAULT_GOAL := all
CXXFLAGS ?= -std=c++20 -O2 -Wall -Wextra -Wno-missing-field-initializers

RAYLIB_DIR := subprojects/raylib
RAYLIB_SRC_DIR := $(RAYLIB_DIR)/src
RAYLIB_LIB := $(RAYLIB_SRC_DIR)/libraylib.a

INCLUDES := -I. -isystem subprojects/clay -isystem subprojects/raylib/src

# Windows is the primary target. The Linux and macOS branches exist so the demo
# can also be built and run headlessly - CI regenerates the README screenshots
# on Linux under Xvfb with Mesa's software rasterizer.
ifeq ($(OS),Windows_NT)
    PLATFORM_OS := Windows
else
    PLATFORM_OS := $(shell uname -s)
endif

ifeq ($(PLATFORM_OS),Windows)
    EXE := .exe
    # Static-link the GCC/C++ runtime and pthreads so the exe has no non-system
    # DLL dependencies (no libgcc_s_seh-1.dll / libstdc++-6.dll /
    # libwinpthread-1.dll). raylib is already a static .a; the font is baked in
    # via assets/generated/embedded-font.h.
    STATIC_RUNTIME := -static -static-libgcc -static-libstdc++
    LDLIBS := -lraylib -lopengl32 -lgdi32 -lwinmm
else ifeq ($(PLATFORM_OS),Darwin)
    EXE :=
    STATIC_RUNTIME :=
    LDLIBS := -lraylib -framework CoreVideo -framework IOKit -framework Cocoa -framework OpenGL
else
    EXE :=
    # No -static here: X11/GL are system libraries and are linked dynamically.
    STATIC_RUNTIME :=
    LDLIBS := -lraylib -lGL -lm -lpthread -ldl -lrt -lX11
endif

LDFLAGS := -L$(RAYLIB_SRC_DIR) $(STATIC_RUNTIME)

BUILD_DIR := build
LOG := $(BUILD_DIR)/build.log

# Hinted text. FreeType is compiled from the pinned subprojects/freetype
# submodule as the handful of unity sources the backend needs (no configure
# step); backends/raylib/freetype-config replaces FreeType's module list to
# match. FREETYPE=0 falls back to raylib's unhinted stb_truetype glyphs.
FREETYPE ?= 1
FREETYPE_CC ?= gcc
FREETYPE_DIR := subprojects/freetype
FREETYPE_LIB := $(BUILD_DIR)/libfreetype.a
FREETYPE_SRCS := $(addprefix $(FREETYPE_DIR)/src/, \
    base/ftsystem.c base/ftinit.c base/ftdebug.c base/ftbase.c base/ftbitmap.c base/ftmm.c \
    autofit/autofit.c truetype/truetype.c cff/cff.c sfnt/sfnt.c psaux/psaux.c \
    psnames/psnames.c pshinter/pshinter.c smooth/smooth.c gzip/ftgzip.c)
# Flat object names: nested build directories would need mkdir -p, which cmd.exe lacks.
FREETYPE_OBJS := $(addprefix $(BUILD_DIR)/ft-,$(notdir $(FREETYPE_SRCS:.c=.o)))
FREETYPE_CFLAGS := -O2 -DFT2_BUILD_LIBRARY -Ibackends/raylib/freetype-config -I$(FREETYPE_DIR)/include

ifeq ($(FREETYPE),1)
    TEXT_BACKEND := freetype
    INCLUDES += -isystem $(FREETYPE_DIR)/include
    CXXFLAGS += -DCLAY_WIDGETS_FREETYPE
    TEXT_LIBS := $(FREETYPE_LIB)
else
    TEXT_BACKEND := stb
    TEXT_LIBS :=
endif

APP := clay-widgets-demo$(EXE)
SRC := demo/main.cpp
OBJ := $(BUILD_DIR)/main-$(TEXT_BACKEND).o
DEP := $(OBJ:.o=.d)

# Each executable records its backend after a successful link. A change of mode
# forces a relink even when an older object is reused or timestamps coincide.
DEMO_CONFIG := $(BUILD_DIR)/demo-backend.mk
TEST_CONFIG := $(BUILD_DIR)/raylib-test-backend.mk
-include $(DEMO_CONFIG) $(TEST_CONFIG)
.PHONY: force-text-backend
ifneq ($(DEMO_TEXT_BACKEND),$(TEXT_BACKEND))
$(APP): force-text-backend
endif
ifneq ($(TEST_TEXT_BACKEND),$(TEXT_BACKEND))
build/test-raylib$(EXE): force-text-backend
endif

# Headless unit tests: the widget library driven with synthetic input and a
# fake text measurer. No raylib, no window - runs anywhere a compiler does.
TEST_APP := $(BUILD_DIR)/test-widgets$(EXE)
TEST_SRC := tests/test-widgets.cpp

# Single-file amalgam of the library (generated, not committed). test-amalgam
# compiles the same unit tests against it - the amalgam dir shadows the split
# tree on the include path, so tests/#include "clay-widgets/widgets.h"
# resolves to the generated file and the split headers can't leak in.
AMALGAM := $(BUILD_DIR)/clay-widgets.h
AMALGAM_SHADOW := $(BUILD_DIR)/amalgam/clay-widgets/widgets.h
AMALGAM_TEST_APP := $(BUILD_DIR)/test-widgets-amalgam$(EXE)

# Header trees the single translation unit pulls in: the widget library, the
# raylib backend, the demo screens and the generated font header. Listed so an
# edit to any of them forces a rebuild even before the -MMD dependency file exists.
HEADERS := $(wildcard clay-widgets/*.h backends/raylib/*.h demo/*.h demo/screens/*.h assets/generated/*.h)

.PHONY: all raylib run test amalgam test-amalgam clean raylib-clean log font

.PHONY: test-backend

# Requires a graphics context; run locally, separately from headless CI.
build/test-raylib$(EXE): tests/test-raylib.cpp $(HEADERS) subprojects/clay/clay.h $(RAYLIB_LIB) $(TEXT_LIBS) | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(INCLUDES) tests/test-raylib.cpp $(TEXT_LIBS) -o $@ $(LDFLAGS) $(LDLIBS)
	@echo TEST_TEXT_BACKEND := $(TEXT_BACKEND)>$(TEST_CONFIG)

test-backend: build/test-raylib$(EXE)
	./build/test-raylib$(EXE)

all: $(APP)

# Regenerate the baked-in font header from the source TTF (committed, so this is
# only needed when the font changes).
font:
	python tools/embed_font.py

raylib: $(RAYLIB_LIB)

# clay and raylib are git submodules; fail with a hint instead of a cryptic
# "No rule to make target" if they haven't been fetched yet.
$(RAYLIB_LIB):
	$(if $(wildcard $(RAYLIB_SRC_DIR)/Makefile),,$(error raylib source not found in $(RAYLIB_SRC_DIR) - run: git submodule update --init))
	$(MAKE) -C $(RAYLIB_SRC_DIR) PLATFORM=PLATFORM_DESKTOP RAYLIB_BUILD_MODE=RELEASE

$(BUILD_DIR):
	-mkdir $(BUILD_DIR)

$(OBJ): $(SRC) $(HEADERS) | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -MMD -MP -c $(SRC) -o $(OBJ)

$(APP): $(OBJ) $(RAYLIB_LIB) $(TEXT_LIBS)
	$(CXX) $(OBJ) $(TEXT_LIBS) -o $(APP) $(LDFLAGS) $(LDLIBS)
	@echo DEMO_TEXT_BACKEND := $(TEXT_BACKEND)>$(DEMO_CONFIG)

$(FREETYPE_LIB): $(FREETYPE_OBJS)
	$(AR) rcs $@ $^

define FREETYPE_OBJECT_RULE
$(BUILD_DIR)/ft-$(notdir $(1:.c=.o)): $(1) | $(BUILD_DIR)
	$$(FREETYPE_CC) $$(FREETYPE_CFLAGS) -c $$< -o $$@
endef
$(foreach src,$(FREETYPE_SRCS),$(eval $(call FREETYPE_OBJECT_RULE,$(src))))

# Only runs when a source is missing, i.e. the submodule was never fetched.
$(FREETYPE_SRCS):
	$(error FreeType source not found in $(FREETYPE_DIR) - run: git submodule update --init, or build with FREETYPE=0)

run: $(APP)
	./$(APP)

$(TEST_APP): $(TEST_SRC) $(wildcard tests/*.h) $(HEADERS) subprojects/clay/clay.h | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -I. -isystem subprojects/clay $(TEST_SRC) -o $(TEST_APP) $(STATIC_RUNTIME)

test: $(TEST_APP)
	./$(TEST_APP)

$(AMALGAM): $(wildcard clay-widgets/*.h) tools/amalgamate.py | $(BUILD_DIR)
	python tools/amalgamate.py -o $(AMALGAM)

amalgam: $(AMALGAM)

$(AMALGAM_TEST_APP): $(AMALGAM) $(TEST_SRC) $(wildcard tests/*.h) subprojects/clay/clay.h
	mkdir -p $(BUILD_DIR)/amalgam/clay-widgets
	cp $(AMALGAM) $(AMALGAM_SHADOW)
	$(CXX) $(CXXFLAGS) -I$(BUILD_DIR)/amalgam -isystem subprojects/clay $(TEST_SRC) -o $(AMALGAM_TEST_APP) $(STATIC_RUNTIME)

test-amalgam: $(AMALGAM_TEST_APP)
	./$(AMALGAM_TEST_APP)

# Rebuild from scratch, capturing all compiler output into build/build.log
# (redirection syntax works under both cmd.exe and sh).
log: | $(BUILD_DIR)
	$(MAKE) -B all > $(LOG) 2>&1

clean:
	rm -f $(APP)
	rm -rf $(BUILD_DIR)

raylib-clean:
	$(MAKE) -C $(RAYLIB_SRC_DIR) clean

-include $(DEP)
