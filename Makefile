# Trinity. Default target needs devkitARM; `make docker` runs it in the pinned image.
TITLE   := Trinity
# Raise it for every .cia that goes to a console: FBI shows it. Up to 63.63.15.
VERSION := 0.6.0
NAME    := Trinity
BUILD   := build
IMAGE   := devkitpro/devkitarm@sha256:116afba8df8453961de2936ffab20dd441edf4d682856c1ec8b0e53d7ed0bbf5

SOURCES := $(shell find source -name '*.cpp' | LC_ALL=C sort)
OUT     := $(BUILD)/$(NAME)

.DEFAULT_GOAL := all
.PHONY: all docker cia test package clean

ifneq ($(strip $(DEVKITARM)),)
CXX  := $(DEVKITARM)/bin/arm-none-eabi-g++
TOOL := $(DEVKITPRO)/tools/bin
CTRU := $(DEVKITPRO)/libctru
PORT := $(DEVKITPRO)/portlibs/3ds
ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
# The prefix map keeps the build directory out of the binary, so builds are reproducible.
CXXFLAGS := -std=c++17 -O2 -g -Wall -Wextra -Werror -mword-relocations -ffunction-sections \
            -fdata-sections -fno-rtti -fno-exceptions -ffile-prefix-map=$(CURDIR)=. $(ARCH) \
            -D__3DS__ -DTRINITY_VERSION='"$(VERSION)"' -Isource -I$(BUILD) -isystem $(CTRU)/include -isystem $(PORT)/include
OBJECTS := $(SOURCES:%.cpp=$(BUILD)/%.o) \
           $(BUILD)/ui.o $(BUILD)/covers.o $(BUILD)/title.o $(BUILD)/body.o $(BUILD)/small.o \
           $(BUILD)/agb_o3ds.o $(BUILD)/agb_n3ds.o $(BUILD)/games.o $(BUILD)/boxes.o $(BUILD)/roots.o

all: $(OUT).3dsx

$(BUILD)/%.o: %.cpp Makefile
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(OBJECTS): | $(BUILD)/ui.t3x $(BUILD)/covers.t3x

$(BUILD)/ui.t3x: $(wildcard assets/ui/*)
$(BUILD)/covers.t3x: $(wildcard assets/covers/*.*)
$(BUILD)/%.t3x:
	@mkdir -p $(@D)
	$(TOOL)/tex3ds -i $(filter %.t3s,$^) -H $(BUILD)/$*.h -o $@

# Baked at twice the size on screen, like the other assets; see canvas.hpp.
$(BUILD)/title.bcfnt: FONT := -s 34 assets/fonts/Figtree-Bold.ttf
$(BUILD)/body.bcfnt:  FONT := -s 24 assets/fonts/Figtree-SemiBold.ttf
$(BUILD)/small.bcfnt: FONT := -s 18 assets/fonts/Figtree-Medium.ttf
$(BUILD)/title.bcfnt: assets/fonts/Figtree-Bold.ttf
$(BUILD)/body.bcfnt:  assets/fonts/Figtree-SemiBold.ttf
$(BUILD)/small.bcfnt: assets/fonts/Figtree-Medium.ttf
$(BUILD)/%.bcfnt: assets/fonts/charset.txt Makefile
	@mkdir -p $(@D)
	$(TOOL)/mkbcfnt -w $< -o $@ $(FONT)

$(BUILD)/%.o: $(BUILD)/%.t3x
	cd $(BUILD) && $(TOOL)/bin2s -a 4 $*.t3x > $*.s
	$(CXX) $(ARCH) -x assembler-with-cpp -c $(BUILD)/$*.s -o $@

$(BUILD)/%.o: $(BUILD)/%.bcfnt
	cd $(BUILD) && $(TOOL)/bin2s -a 4 $*.bcfnt > $*.s
	$(CXX) $(ARCH) -x assembler-with-cpp -c $(BUILD)/$*.s -o $@

$(BUILD)/games.o: assets/data/games.txt
	$(TOOL)/bin2s -a 4 $< > $(BUILD)/games.s
	$(CXX) $(ARCH) -x assembler-with-cpp -c $(BUILD)/games.s -o $@

$(BUILD)/boxes.o: assets/data/boxes.txt
$(BUILD)/roots.o: assets/data/roots.pem
$(BUILD)/boxes.o $(BUILD)/roots.o:
	$(TOOL)/bin2s -a 4 $< > $(@:.o=.s)
	$(CXX) $(ARCH) -x assembler-with-cpp -c $(@:.o=.s) -o $@

# Our GBA engine, built on the host by gba/build.sh.
$(BUILD)/agb_%.o: gba/build/agb_%.firm
	$(TOOL)/bin2s -a 4 $< > $(BUILD)/agb_$*.s
	$(CXX) $(ARCH) -x assembler-with-cpp -c $(BUILD)/agb_$*.s -o $@

$(OUT).elf: $(OBJECTS)
	$(CXX) -specs=3dsx.specs $(ARCH) -Wl,--gc-sections $^ -L$(CTRU)/lib -L$(PORT)/lib -lcitro2d -lcitro3d \
	    -lcurl -lmbedtls -lmbedx509 -lmbedcrypto -lpng -lz -lctru -lm -o $@

$(OUT).smdh: assets/branding/icon.png Makefile
	$(TOOL)/smdhtool --create "$(TITLE)" "Biblioteca GBA" "Glauco Nascimento" $< $@

$(OUT).3dsx: $(OUT).elf $(OUT).smdh
	$(TOOL)/3dsxtool $< $@ --smdh=$(OUT).smdh

-include $(OBJECTS:.o=.d)
else
all: docker
endif

gba/build/agb_o3ds.firm gba/build/agb_n3ds.firm: gba/build.sh $(wildcard gba/patches/* gba/panel/* gba/wrapper/*.py gba/tests/*)
	gba/build.sh

docker: gba/build/agb_o3ds.firm gba/build/agb_n3ds.firm
	docker run --rm -v "$(CURDIR)":/work -w /work $(IMAGE) make -j4 all

# Same program as the .3dsx, packed to be installed. Runs on the Mac, after the build.
cia: docker
	cia/build.sh $(subst ., ,$(firstword $(subst -, ,$(VERSION))))
	cp $(OUT).cia $(OUT)-$(VERSION).cia

test:
	@mkdir -p $(BUILD)
	c++ -std=c++17 -g -Wall -Wextra -Werror -fno-exceptions -fno-rtti -Isource \
	    -fsanitize=address,undefined -fno-sanitize-recover=all \
	    tests/host/*.cpp source/domain/*.cpp source/application/library.cpp \
	    source/infrastructure/catalog/rom_scanner.cpp source/infrastructure/catalog/catalog_file.cpp source/infrastructure/storage/preferences.cpp source/infrastructure/storage/cover_file.cpp source/infrastructure/storage/gba_engine_files.cpp source/infrastructure/storage/log_file.cpp source/infrastructure/storage/save_probe.cpp source/infrastructure/storage/old_folder.cpp \
	    source/presentation/navigation/browser.cpp \
	    -o $(BUILD)/host_tests
	$(BUILD)/host_tests

# Staging tree only: nothing here looks for or writes to a real SD card.
package: all
	rm -rf dist && mkdir -p dist/sd/3ds/$(NAME)
	cp $(OUT).3dsx dist/sd/3ds/$(NAME)/
	cd dist/sd && zip -qrX ../$(NAME)-$(VERSION).zip 3ds
	cd dist && shasum -a 256 $(NAME)-$(VERSION).zip sd/3ds/$(NAME)/$(NAME).3dsx > SHA256SUMS

clean:
	rm -rf $(BUILD) dist
