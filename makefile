APP := com.presonus.studioapp7
PLUGIN := sobridge
ROOT := $(CURDIR)

BUNDLE := $(ROOT)/build/$(PLUGIN).vst3
BRIDGE_DIR := $(ROOT)/src/linux/bridge
BRIDGE_OUT := $(BUNDLE)/Contents/x86_64-linux/$(PLUGIN).so
BRIDGE_SRC := build.c

WORKER_DIR := $(ROOT)/src/windows/worker
WORKER_OUT := $(BUNDLE)/Contents/Resources/soworker.exe
WORKER_SRC := build.c
WORKER_CC := x86_64-w64-mingw32-gcc

INSTALL_DIR := $(HOME)/.vst3
STUDIO_ONE_CACHE := $(HOME)/.config/PreSonus/Studio One 7/x64
SDK := org.freedesktop.Sdk//$(word 3,$(subst /, ,$(shell flatpak info --show-runtime $(APP))))

STD := -std=c2x
WARN := -Wall -Werror -Wextra -Wpedantic
NOWARN := -Wno-unused-parameter -Wno-unused-function -Wno-unused-variable
REL := -Ofast -flto -march=native -fno-semantic-interposition -DNDEBUG

BRIDGE_DEFS := -D_GNU_SOURCE -D_POSIX_C_SOURCE=200809L -DSO_PLUGIN_NAME=\"$(PLUGIN)\"
BRIDGE_LIB := -lm -ldl

.DEFAULT_GOAL := install

.PHONY: install release bridge worker sdk clean cache

install: release
	@mkdir -p "$(INSTALL_DIR)"
	@rm -rf "$(INSTALL_DIR)/$(PLUGIN).vst3"
	@cp -r "$(BUNDLE)" "$(INSTALL_DIR)/"
	@$(MAKE) --no-print-directory cache

release: worker bridge

worker:
	@mkdir -p "$(dir $(WORKER_OUT))"
	@cd "$(WORKER_DIR)" && $(WORKER_CC) $(STD) $(WARN) $(NOWARN) $(REL) "$(WORKER_SRC)" -o "$(WORKER_OUT)"

bridge: sdk
	@flatpak run --filesystem="$(ROOT)" --cwd="$(BRIDGE_DIR)" --command=sh "$(SDK)" -c \
		'mkdir -p "$(dir $(BRIDGE_OUT))" && cc $(STD) $(WARN) $(NOWARN) $(REL) -fPIC -shared $(BRIDGE_DEFS) "$(BRIDGE_SRC)" $(BRIDGE_LIB) -o "$(BRIDGE_OUT)"'

sdk:
	@flatpak info "$(SDK)" >/dev/null 2>&1 || flatpak install -y flathub "$(SDK)"

cache:
	@rm -f \
		"$(STUDIO_ONE_CACHE)/Plugins-en.settings" \
		"$(STUDIO_ONE_CACHE)/Vstplugins.settings" \
		"$(STUDIO_ONE_CACHE)/PlugInScanner.settings" \
		"$(STUDIO_ONE_CACHE)/PluginBlocklist.settings" \
		"$(STUDIO_ONE_CACHE)/VSTPlugInScanner.log"

clean:
	@rm -rf "$(ROOT)/build"
	@rm -rf "$(INSTALL_DIR)/$(PLUGIN).vst3"
	@$(MAKE) --no-print-directory cache
