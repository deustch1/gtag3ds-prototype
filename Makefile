TARGET		:= gorillatag_3ds
BUILD		:= build
SOURCES		:= .
DATA		:= data
INCLUDES	:= include
ROMFS		:= romfs

# 3DS Graphics & DevkitPro Definitions
ARCH		:= armv6k
CFLAGS		:= -g -Wall -O3 -mfloat-abi=hard -mtune=mpcore -march=$(ARCH) -ffunction-sections $(DEFINES)
CFLAGS		+= $(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) -I$(CURDIR)/$(BUILD)
CXXFLAGS	:= $(CFLAGS) -fno-rtti -fno-exceptions

ASFLAGS		:= -g $(ARCH)
LDFLAGS		:= -specs=3dsx.specs -g $(ARCH) -Wl,--start-group -lcitro3d -lctru -lm -Wl,--end-group

LIBS		:= 

# Build rules
ifeq ($(strip $(DEVKITPRO)),)
export DEVKITPRO	:=	/opt/devkitpro
endif

export PATH		:=	$(DEVKITPRO)/tools/bin:$(PATH)

PREFIX		:=	arm-none-eabi-
CC			:=	$(PREFIX)gcc
CXX			:=	$(PREFIX)g++
AS			:=	$(PREFIX)as
AR			:=	$(PREFIX)ar
OBJCOPY		:=	$(PREFIX)objcopy
STRIP		:=	$(PREFIX)strip
ELF2SMDH	:=	smdhtool

.PHONY: all clean

all: $(TARGET).3dsx

$(TARGET).3dsx: $(TARGET).elf
	@echo "Building $@"
	@$(ELF2SMDH) $(TARGET).smdh $(TARGET).smdh 2>/dev/null || true
	@3dsxtool $< $@ --smdh=$(TARGET).smdh

$(TARGET).elf: $(OBJECTS)
	@$(CC) $(LDFLAGS) $(OBJECTS) $(LIBS) -o $@

clean:
	@echo "Cleaning..."
	@rm -fr $(BUILD) $(TARGET).elf $(TARGET).3dsx
