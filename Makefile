ifeq ($(strip $(DEVKITARM)),)
$(error "Bitte DEVKITARM in der Umgebung setzen (z. B. export DEVKITARM=/opt/devkitpro/devkitARM)")
endif

ifeq ($(strip $(DEVKITPRO)),)
$(error "Bitte DEVKITPRO in der Umgebung setzen (z. B. export DEVKITPRO=/opt/devkitpro)")
endif

TOPDIR ?= $(CURDIR)
include $(DEVKITARM)/3ds_rules

TARGET		:=	panem_2ds
BUILD		:=	build
SOURCES		:=	source
INCLUDES	:=	include
ROMFS		:=	romfs

APP_TITLE		:=	Tribute von Panem
APP_DESCRIPTION	:=	Survival & Hauptquartier (2DS Homebrew)
APP_AUTHOR		:=	Panem Dev

ARCH	:=	-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft

CFLAGS	:=	-g -Wall -O2 -mword-relocations -ffunction-sections -std=c11 $(ARCH)
CFLAGS	+=	$(INCLUDE) -D__3DS__

ASFLAGS	:=	-g $(ARCH)
LDFLAGS	:=	-specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)
LIBS	:=	-lctru -lm

ifneq ($(wildcard $(ROMFS)),)
	export _3DSXDEPS += $(ROMFS)
	export ROMFS_ARG := --romfs-dir=$(CURDIR)/$(ROMFS)
endif

ifneq ($(BUILD),$(CURDIR))
export OUTPUT	:=	$(CURDIR)/$(TARGET)
export VPATH	:=	$(foreach dir,$(SOURCES),$(CURDIR)/$(dir))
export DEPSDIR	:=	$(CURDIR)/$(BUILD)

CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
SFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
OFILES		:=	$(CFILES:.c=.o) $(SFILES:.s=.o)

export INCLUDE	:=	$(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
					$(foreach dir,$(LIBDIRS),-I$(dir)/include) \
					-I$(CURDIR)/$(BUILD)

export LIBPATHS	:=	$(foreach dir,$(LIBDIRS),-L$(dir)/lib)

.PHONY: all clean

all: $(BUILD)
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

$(BUILD):
	@mkdir -p $@

clean:
	@echo "clean ..."
	@rm -fr $(BUILD) $(TARGET).3dsx $(TARGET).smdh $(TARGET).elf

else

$(OUTPUT).3dsx: $(OUTPUT).elf $(if $(NO_SMDH),,$(OUTPUT).smdh)
$(OUTPUT).elf: $(OFILES)

$(OFILES): $(BUILD)

%.o: %.c
	@echo $(notdir $<)
	@$(CC) -MMD -MP -MF $(DEPSDIR)/$*.d $(CFLAGS) -c $< -o $@

%.o: %.s
	@echo $(notdir $<)
	@$(AS) -MMD -MP -MF $(DEPSDIR)/$*.d $(ASFLAGS) -c $< -o $@

-include $(DEPSDIR)/*.d

endif
