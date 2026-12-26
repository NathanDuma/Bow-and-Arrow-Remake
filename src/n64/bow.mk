# Builds the Nintendo 64 ROM, dist/BowAndArrow.z64, in Ubuntu (WSL) with the Modern SDK (libultra 2.0L,
# NuSystem, GCC). From the repository's folder: make -f src/n64/bow.mk   (build.bat does everything)
B       := build/n64
ROM     := dist/BowAndArrow.z64
GAME    := src/core/game.c src/app/app.c src/app/synth.c src/n64/libc.c build/assets/assets_gen.c
SDK     := src/n64/draw.c src/n64/main.c
GAME_O  := $(addprefix $(B)/obj/,$(notdir $(GAME:.c=.o)))
SDK_O   := $(addprefix $(B)/obj/,$(notdir $(SDK:.c=.o)))
OBJ     := /usr/lib/n64/nusys/nusys_rom.o $(GAME_O) $(SDK_O) $(B)/obj/assets.o $(B)/asm/entry.o $(B)/asm/rom_header.o $(B)/boot.6102.o
vpath %.c src/core src/app src/n64 build/assets
CC      := mips-n64-gcc
DEFINES := -D_FINALROM=1 -DNDEBUG=1 -DF3DEX_GBI_2=1
SDK_INC := -I/usr/include/n64 -I/usr/include/n64/PR -I/usr/include/n64/nusys
ARCH    := -G 0 -mabi=32 -ffreestanding -mfix4300 -march=vr4300
CFLAGS  := -O2 -g $(ARCH) -Wall -Wextra -Isrc/app -Ibuild/assets -MMD
$(ROM): $(B)/bow.elf
	@mkdir -p dist
	mips-n64-objcopy --pad-to=0x100000 --gap-fill=0xFF $< $@ -O binary
	makemask $@
	@mips-n64-nm $< | grep -i '_codeSegmentBssEnd$$'
$(GAME_O): $(B)/obj/%.o: %.c | $(B)/obj
	$(CC) -c -std=c11 $(CFLAGS) -o $@ $<
$(SDK_O): $(B)/obj/%.o: %.c | $(B)/obj
	$(CC) -c -std=gnu11 $(CFLAGS) -Wno-unused-parameter $(DEFINES) $(SDK_INC) -o $@ $<
$(B)/obj/assets.o: src/app/assets.S build/assets/assets.bin | $(B)/obj
	$(CC) -c $(ARCH) -Wa,-Ibuild/assets -o $@ $<
$(B)/asm/%.o: src/n64/boot/%.s | $(B)/asm
	$(CC) -c $(ARCH) $(DEFINES) $(SDK_INC) -Isrc/n64/boot -Wa,-Isrc/n64/boot -x assembler-with-cpp -o $@ $<
$(B)/boot.6102.o: /usr/lib/n64/PR/bootcode/boot.6102 | $(B)/obj
	mips-n64-objcopy -I binary -B mips -O elf32-bigmips $< $@
$(B)/bow_ld.ld: src/n64/bow.ld | $(B)/obj
	cpp -P -Wno-trigraphs $(DEFINES) $(SDK_INC) -DBUILD_DIR=$(B) -o $@ $<
$(B)/bow.elf: $(OBJ) $(B)/bow_ld.ld
	mips-n64-ld -T $(B)/bow_ld.ld -Map $(B)/bow.map --no-check-sections -o $@ $(OBJ) -L/usr/lib/n64/nusys -lnusys -L/usr/lib/n64 -lultra_rom -L$(N64_LIBGCCDIR) -lgcc
$(B)/obj $(B)/asm:
	mkdir -p $@
.SECONDARY:
-include $(wildcard $(B)/obj/*.d)

# the same code with tests/scenes.c in front, for tests/n64_check.py (no NuSystem)
$(B)/check.elf: tests/scenes.c $(GAME_O) $(B)/obj/draw.o $(B)/obj/assets.o
	$(CC) -c -std=gnu11 $(CFLAGS) $(DEFINES) $(SDK_INC) -o $(B)/scenes.o $<
	mips-n64-ld -Ttext 0x80010000 -e test_scene --no-check-sections --allow-multiple-definition -o $@ $(B)/scenes.o $(GAME_O) $(B)/obj/draw.o $(B)/obj/assets.o -L/usr/lib/n64 -lultra_rom -L$(N64_LIBGCCDIR) -lgcc
