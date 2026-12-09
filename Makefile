ifeq ($(strip $(DEVKITARM)),)
$(error "Bitte DEVKITARM in der Umgebung setzen")
endif

ifeq ($(strip $(DEVKITPRO)),)
$(error "Bitte DEVKITPRO in der Umgebung setzen")
endif

PREFIX		:=	$(DEVKITARM)/bin/arm-none-eabi-
CC			:=	$(PREFIX)gcc
AS			:=	$(PREFIX)as
OBJCOPY		:=	$(PREFIX)objcopy
STRIP		:=	$(PREFIX)strip

TARGET		:=	panem_2ds
BUILD		:=	build
SOURCES		:=	source
INCLUDES	:=	include
ROMFS		:=	romfs

APP_SHORT_DESC	:=	Tribute von Panem
APP_LONG_DESC	:=	Survival & Hauptquartier (2DS)
APP_AUTHOR		:=	Panem Dev
APP_ICON		:=	$(BUILD)/icon.png

ARCH	:=	-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft

CFLAGS	:=	-g -Wall -O2 -mword-relocations -ffunction-sections -std=c11 $(ARCH) \
			-I$(INCLUDES) \
			-I$(DEVKITPRO)/libctru/include \
			-D__3DS__
CFLAGS := -g -Wall -O2 -mword-relocations -ffunction-sections -Iinclude $(ARCH) $(INCLUDE)

ASFLAGS	:=	-g $(ARCH)
LDFLAGS	:=	-specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(BUILD)/$(TARGET).map
LIBS	:=	-L$(DEVKITPRO)/libctru/lib -lctru -lm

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
	@python3 -c "import zlib, struct; w, h = 48, 48; raw = b''.join(b'\x00' + b'\x1e\x3a\x5f\xff'*w for _ in range(h)); ihdr = struct.pack('!IIBBBBB', w, h, 8, 6, 0, 0, 0); idat = zlib.compress(raw); png = b'\x89PNG\r\n\x1a\n' + struct.pack('!I', 13) + b'IHDR' + ihdr + struct.pack('!I', zlib.crc32(b'IHDR' + ihdr) & 0xffffffff) + struct.pack('!I', len(idat)) + b'IDAT' + idat + struct.pack('!I', zlib.crc32(b'IDAT' + idat) & 0xffffffff) + struct.pack('!I', 0) + b'IEND' + struct.pack('!I', zlib.crc32(b'IEND') & 0xffffffff); open('$(APP_ICON)', 'wb').write(png)"
	@smdhtool --create "$(APP_SHORT_DESC)" "$(APP_LONG_DESC)" "$(APP_AUTHOR)" "$(APP_ICON)" $@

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
