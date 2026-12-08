ifeq ($(strip $(DEVKITARM)),)
$(error "Bitte DEVKITARM in der Umgebung setzen (z. B. export DEVKITARM=/opt/devkitpro/devkitARM)")
endif

ifeq ($(strip $(DEVKITPRO)),)
$(error "Bitte DEVKITPRO in der Umgebung setzen (z. B. export DEVKITPRO=/opt/devkitpro)")
endif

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

CFLAGS	:=	-g -Wall -O2 -mword-relocations -ffunction-sections -std=c11 $(ARCH) \
			-I$(INCLUDES) -D__3DS__

ASFLAGS	:=	-g $(ARCH)
LDFLAGS	:=	-specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(BUILD)/$(TARGET).map
LIBS	:=	-lctru -lm

CFILES	:=	$(wildcard $(SOURCES)/*.c)
SFILES	:=	$(wildcard $(SOURCES)/*.s)
OFILES	:=	$(patsubst $(SOURCES)/%.c,$(BUILD)/%.o,$(CFILES)) \
			$(patsubst $(SOURCES)/%.s,$(BUILD)/%.o,$(SFILES))

DFILES	:=	$(OFILES:.o=.d)

ROMFS_FLAGS :=
ifneq ($(wildcard $(ROMFS)),)
	ROMFS_FLAGS := --romfs-dir=$(ROMFS)
endif

.PHONY: all clean

all: $(TARGET).3dsx

$(TARGET).3dsx: $(BUILD)/$(TARGET).elf $(BUILD)/$(TARGET).smdh
	@3dsxtool $(BUILD)/$(TARGET).elf $@ $(ROMFS_FLAGS) --smdh=$(BUILD)/$(TARGET).smdh

$(BUILD)/$(TARGET).elf: $(OFILES)
	@mkdir -p $(dir $@)
	@$(CC) $(OFILES) $(LDFLAGS) $(LIBS) -o $@

$(BUILD)/$(TARGET).smdh:
	@mkdir -p $(dir $@)
	@smdhtool --create "$(APP_TITLE)" "$(APP_DESCRIPTION)" "$(APP_AUTHOR)" $@

$(BUILD)/%.o: $(SOURCES)/%.c
	@mkdir -p $(dir $@)
	@echo $(notdir $<)
	@$(CC) -MMD -MP -MF $(BUILD)/$*.d $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: $(SOURCES)/%.s
	@mkdir -p $(dir $@)
	@echo $(notdir $<)
	@$(AS) -MMD -MP -MF $(BUILD)/$*.d $(ASFLAGS) -c $< -o $@

-include $(DFILES)

clean:
	@echo "clean ..."
	@rm -fr $(BUILD) $(TARGET).3dsx
