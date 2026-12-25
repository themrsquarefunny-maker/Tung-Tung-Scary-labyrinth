# PS3 homebrew build. This file is intentionally independent of the Android build.
.SUFFIXES:

# Classic ps3dev images keep PSL1GHT in $PS3DEV/psl1ght; newer images place
# ppu_rules directly in $PS3DEV. Support both layouts without external scripts.
PS3DEV ?= /usr/local/ps3dev
ifeq ($(strip $(PSL1GHT)),)
  ifeq ($(wildcard $(PS3DEV)/ppu_rules),$(PS3DEV)/ppu_rules)
    PSL1GHT := $(PS3DEV)
  else
    PSL1GHT := $(PS3DEV)/psl1ght
  endif
endif

ifeq ($(strip $(PSL1GHT)),)
$(error "Set PSL1GHT to the PSL1GHT installation directory")
endif

include $(PSL1GHT)/ppu_rules

# ppu_rules supplies the default PORTLIBS path. A command-line PORTLIBS=...
# remains available for custom SDK installations.
ifneq ($(origin PORTLIBS),command line)
PORTLIBS := $(PS3DEV)/portlibs/ppu
endif

TARGET := HBRW00001
BUILD := build
SOURCES := source

TITLE := Tung Tung Scary - PS3 Input Test
APPID := HBRW00001
CONTENTID := UP0001-$(APPID)_00-0000000000000000
PKGFILES :=

# GNU C99 is required by PSL1GHT's inline-asm syscall headers.
# Keep Cell/PPU code generation and the requested optimization/warning flags.
CFLAGS = -O2 -Wall -std=gnu99 -mcpu=cell $(MACHDEP) $(INCLUDE)
LDFLAGS = $(MACHDEP) -Wl,-Map,$(notdir $@).map

# SDL 1.2 supplies the 2D surface; the remaining libraries are PSL1GHT.
LIBS := -lSDL -laudio -lrsx -lgcm_sys -lio -lsysutil -lrt -llv2 -lm
LIBDIRS := $(PORTLIBS)

ifneq ($(BUILD),$(notdir $(CURDIR)))

export OUTPUT := $(CURDIR)/$(TARGET)
export VPATH := $(CURDIR)/$(SOURCES)
export DEPSDIR := $(CURDIR)/$(BUILD)
export BUILDDIR := $(CURDIR)/$(BUILD)
export LD := $(CC)

CFILES := $(notdir $(wildcard $(SOURCES)/*.c))
export OFILES := $(CFILES:.c=.o)

# Some SDL installations use include/SDL.h and others include/SDL/SDL.h.
export INCLUDE := -I$(PORTLIBS)/include \
                  -I$(PORTLIBS)/include/SDL \
                  $(LIBPSL1GHT_INC) \
                  -I$(CURDIR)/$(BUILD)
export LIBPATHS := -L$(PORTLIBS)/lib $(LIBPSL1GHT_LIB)

.PHONY: all $(BUILD) clean pkg

all: $(BUILD)

$(BUILD):
	@mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

# Build the ELF/SELF and then package USRDIR/EBOOT.BIN as HBRW00001.pkg.
pkg: $(BUILD)
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile $(OUTPUT).pkg

clean:
	@rm -rf $(BUILD) $(OUTPUT).elf $(OUTPUT).self $(OUTPUT).fake.self \
		$(OUTPUT).pkg $(OUTPUT).gnpdrm.pkg $(TARGET).map

else

.DEFAULT_GOAL := $(OUTPUT).self
DEPENDS := $(OFILES:.o=.d)

$(OUTPUT).self: $(OUTPUT).elf
$(OUTPUT).elf: $(OFILES)

-include $(DEPENDS)

endif
