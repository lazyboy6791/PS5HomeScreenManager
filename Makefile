# Home Screen Manager - PS5 payload
#
#   make            build HomeScreenManager.elf with the ps5-payload-sdk
#   make host       build a desktop copy for testing (no PS5 needed)
#   make test       run the desktop test suite against a mock app.db
#   make clean

PS5_PAYLOAD_SDK ?= /opt/ps5-payload-sdk
PS5_HOST        ?= ps5
PS5_PORT        ?= 9021

ELF     := HomeScreenManager.elf
BUILD   := build

# GitHub repository the updater checks by default (owner/name). It can also be
# set from the menu: Update settings > GitHub repository (empty = this default).
# Override it for a build with: make HH_GITHUB_REPO=owner/name
HH_GITHUB_REPO ?= lazyboy6791/PS5HomeScreenManager

SRCS    := src/main.c src/hider.c src/http.c src/strbuf.c src/updater.c src/json.c src/sha256.c \
           src/folders.c src/icons.c src/log.c src/datadir.c src/backup.c src/usbpics.c src/launch.c src/custom.c src/texture.c src/arrange.c src/tabs.c src/sysbg.c src/sysicon.c src/atrac9.c src/audioin.c src/sysmusic.c src/sysredirect.c src/avatar.c src/font.c src/notify_text.c src/animbg.c
HEADERS := src/notify_text.h src/hider.h src/datadir.h src/backup.h src/http.h src/strbuf.h src/platform.h src/updater.h src/json.h \
           src/sha256.h src/folders.h src/icons.h src/log.h src/usbpics.h src/launch.h src/custom.h src/texture.h src/arrange.h src/tabs.h src/sysbg.h src/sysicon.h src/atrac9.h src/atrac9_tables.h src/audioin.h src/sysmusic.h src/sysredirect.h src/avatar.h src/font.h src/animbg.h third_party/minimp3/minimp3.h third_party/stb/stb_image.h third_party/stb/stb_image_write.h src/webui_html.h src/folder_html.h src/fonts_data.h src/lang_data.h
DEFS    := -DHH_DEFAULT_REPO='"$(HH_GITHUB_REPO)"'

WARN    := -Wall -Wextra -Wno-unused-parameter
SQLITE_DEFS := -DSQLITE_THREADSAFE=1 -DSQLITE_OMIT_LOAD_EXTENSION \
               -DSQLITE_TEMP_STORE=3 -DSQLITE_DEFAULT_MEMSTATUS=0 \
               -DSQLITE_OMIT_DEPRECATED

all: $(ELF)

src/webui_html.h: web/index.html tools/embed.py
	python3 tools/embed.py $< $@ WEBUI_HTML

src/folder_html.h: web/folder.html tools/embed.py
	python3 tools/embed.py $< $@ FOLDER_HTML

src/lang_data.h: tools/embed_lang.py web/i18n.js $(wildcard web/lang/*.json)
	python3 tools/embed_lang.py $@ web/i18n.js $(wildcard web/lang/*.json)

src/fonts_data.h: tools/embed_fonts.py $(wildcard third_party/fonts/*.ttf)
	python3 tools/embed_fonts.py $@

# ---- PS5 build --------------------------------------------------------------
PS5_CC := $(PS5_PAYLOAD_SDK)/bin/prospero-clang
PS5_STRIP := $(PS5_PAYLOAD_SDK)/bin/prospero-strip
PS5_LIBS := -lSceSystemService -lSceUserService -lSceHttp2 -lSceSsl -lSceNet \
            -lSceAppInstUtil -lpthread

$(BUILD)/ps5/sqlite3.o: third_party/sqlite/sqlite3.c
	@mkdir -p $(dir $@)
	$(PS5_CC) -Os $(SQLITE_DEFS) -c -o $@ $<

# Animated Backgrounds: LiveShell 1.7.0 + the OnionHEN parts it needs, built by their own cmake build and carried
# inside HomeScreenManager.elf (needs cmake, ninja and python3).
ANIM_DIR := third_party/animated_backgrounds
ANIM_ELF := $(BUILD)/ps5/animated_backgrounds.elf
ANIM_SRC := $(ANIM_DIR)/build.sh $(wildcard $(ANIM_DIR)/onionhen/source/liveshell/*) $(wildcard $(ANIM_DIR)/onionhen/source/*/source/*) \
            $(wildcard $(ANIM_DIR)/onionhen/source/*/src/*) $(wildcard $(ANIM_DIR)/onionhen/source/*/CMakeLists.txt)

$(ANIM_ELF): $(ANIM_SRC)
	@mkdir -p $(BUILD)/ps5
	PS5_PAYLOAD_SDK="$(PS5_PAYLOAD_SDK)" "$(ANIM_DIR)/build.sh" "$(CURDIR)/$(BUILD)/ps5/animated_backgrounds" "$(CURDIR)/$(ANIM_ELF)"

$(ELF): $(SRCS) src/platform_ps5.c $(HEADERS) $(BUILD)/ps5/sqlite3.o $(ANIM_ELF)
	$(PS5_CC) -Os $(WARN) $(DEFS) -DHH_ANIM_ELF='"$(ANIM_ELF)"' -I. -o $@ $(SRCS) src/platform_ps5.c \
	    $(BUILD)/ps5/sqlite3.o $(PS5_LIBS)
	$(PS5_STRIP) $@

# Puts the build, its SHA-256 and a ready-to-paste release note in ./release/ (uploads nothing).
# Needs a CHANGELOG.md entry for the version in src/hider.h. See BUILDING.md, "Publishing a release".
release: $(ELF)
	python3 tools/release.py $(ELF)

deploy: $(ELF)
	$(PS5_PAYLOAD_SDK)/bin/prospero-deploy -h $(PS5_HOST) -p $(PS5_PORT) $(ELF)

# ---- desktop build (tests) --------------------------------------------------
HOST_CC ?= cc

$(BUILD)/host/sqlite3.o: third_party/sqlite/sqlite3.c
	@mkdir -p $(dir $@)
	$(HOST_CC) -O1 $(SQLITE_DEFS) -c -o $@ $<

host: $(BUILD)/host/homescreenmanager

$(BUILD)/host/homescreenmanager: $(SRCS) src/platform_host.c $(HEADERS) $(BUILD)/host/sqlite3.o
	$(HOST_CC) -g -O2 -DHH_HOST $(WARN) -DHH_DEFAULT_REPO='""' -fsanitize=address,undefined -I. -o $@ \
	    $(SRCS) src/platform_host.c $(BUILD)/host/sqlite3.o -lm -lpthread

test: host
	python3 tests/test_host.py $(BUILD)/host/homescreenmanager

clean:
	rm -rf $(BUILD) $(ELF) src/webui_html.h src/folder_html.h src/fonts_data.h src/lang_data.h

.PHONY: all host test deploy release clean
