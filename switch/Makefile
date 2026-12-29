# fo4.nro, in the toolchain container: port/tools/nro.sh
.SUFFIXES:
include $(DEVKITPRO)/libounce/switch2_rules
comma := ,
MAIN ?= game
NAME := fo4
APP_TITLE   := Fallout 4
APP_AUTHOR  := Bugel
APP_VERSION := 1.1
O    := build
ELF  ?= out/elf
P    := ..
ARCH := $(SWITCH2_CPU) -mtp=soft -fPIE
CF   := -O2 -g1 -w $(ARCH) -D__SWITCH__ -ffp-contract=off -fno-strict-aliasing -I$(P)/dxvk/include/native/windows -I$(P)/dxvk/include/native/directx $(foreach d,$(PORTLIBS_SWITCH2) $(PORTLIBS) $(LIBNX),-I$(d)/include)
OBJ  := $(O)/$(MAIN).o $(O)/crash.o $(O)/exception.o $(patsubst $(P)/src/%.c,$(O)/%.o,$(wildcard $(P)/src/f4_*.c)) $(O)/imports.o $(O)/table.o $(O)/stubs.o
# DXVK, once tools/dxvk.sh has built it; without it the game gets the null device
DXVK := $(wildcard $(P)/out/dxvk_switch/libf4d3d11.a)
all: $(NAME).nro
$(O)/$(MAIN).o: source/$(MAIN).cpp ; @mkdir -p $(O); $(CXX) $(CF) -std=gnu++17 -fno-rtti -fno-exceptions -c $< -o $@
$(O)/exception.o: source/exception.S ; @mkdir -p $(O); $(CC) $(ARCH) -c $< -o $@
$(O)/crash.o: source/crash.c ; @mkdir -p $(O); $(CC) -std=gnu17 $(CF) -c $< -o $@
$(O)/%.o: $(P)/src/%.c ; @mkdir -p $(O); $(CC) -std=gnu17 $(CF) -c $< -o $@
$(O)/%.o: $(P)/gen/%.c ; @mkdir -p $(O); $(CC) -std=gnu17 $(CF) -c $< -o $@
$(O)/%.o: $(P)/gen/%.S ; @mkdir -p $(O); $(CC) $(ARCH) -c $< -o $@
$(O)/game.rsp: $(wildcard $(P)/$(ELF)/*.o) ; @mkdir -p $(O); ls $(P)/$(ELF)/*.o > $@
$(NAME).elf: $(OBJ) $(O)/game.rsp
	$(CXX) -specs=$(DEVKITPRO)/libnx/switch.specs -g $(ARCH) -Wl,-Map,$(O)/$(NAME).map -Wl,--no-warn-rwx-segments -Wl,-z,muldefs $(foreach f,malloc calloc realloc memalign aligned_alloc abort __assert_func exit _exit svcBreak diagAbortWithResult fatalThrow f_140ceeb90 f_140cdab70 f_140ced6f0 f_140cde9f0 f_140cdad50 f_14146d2a0 f_1413771f0 f_1413773f0 f_141330490 f_141353d30 f_141474b60 f_141326e10 f_141312e60 f_1412ea9b0 f_14147a800 f_141336ca0 f_14147fa10 f_14146c130 f_1413e70a0 f_1412cb710 f_141340230 f_14134a690 f_141356070 f_14270a8f0 f_141376bd0 f_141d31b90 nvIoctl,-Wl$(comma)--wrap=$(f)) $(OBJ) @$(O)/game.rsp $(P)/gen/names.ld $(if $(DXVK),-Wl$(comma)-u$(comma)D3D11CreateDeviceAndSwapChain -Wl$(comma)-u$(comma)CreateDXGIFactory $(DXVK)) $(foreach d,$(PORTLIBS_SWITCH2) $(PORTLIBS) $(LIBNX),-L$(d)/lib) $(P)/out/ouncevk/libouncevk.a -lvulkan -lavcodec -lavutil -lnx -lm -o $@
	python3 $(P)/tools/sysregs.py $@ --fix
$(NAME).nacp: Makefile ; $(SILENTCMD)nacptool --create "$(APP_TITLE)" "$(APP_AUTHOR)" "$(APP_VERSION)" $@
$(NAME).nro: $(NAME).elf $(NAME).nacp ; elf2nro $(NAME).elf $@ --icon=$(LIBNX)/default_icon.jpg --nacp=$(NAME).nacp
