#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------

ifeq ($(strip $(DEVKITPRO)),)
export DEVKITPRO	:=	/opt/devkitpro
endif

export DEVKITARM	:=	$(DEVKITPRO)/devkitARM
export CTRULIB		:=	$(DEVKITPRO)/libctru
export PATH			:=	$(DEVKITARM)/bin:$(PATH)

#---------------------------------------------------------------------------------
# Target configuration
#---------------------------------------------------------------------------------
TARGET		:=	gorillatag_3ds
BUILD		:=	build
SOURCES		:=	.
INCLUDES	:=	.
DATA		:=	data
GRAPHICS	:=	gfx

#---------------------------------------------------------------------------------
# Options
#---------------------------------------------------------------------------------
ARCH		:=	-march=armv6k -mtune=mpcore -mfloat-abi=hard -ftree-vectorize
CFLAGS		:=	-g -Wall -O3 $(ARCH) -ffunction-sections \
				-I$(CURDIR) \
				-I$(CTRULIB)/include \
				-I$(DEVKITPRO)/portlibs/3ds/include \
				-I$(CURDIR)/$(BUILD) -D__3DS__

CXXFLAGS	:=	$(CFLAGS) -fno-rtti -fno-exceptions

ASFLAGS		:=	-g $(ARCH)
LDFLAGS		:=	-specs=3dsx.specs -g $(ARCH) \
				-L$(CTRULIB)/lib \
				-L$(DEVKITPRO)/portlibs/3ds/lib \
				-Wl,--start-group -lcitro3d -lctru -lm -Wl,--end-group

#---------------------------------------------------------------------------------
ifneq ($(BUILD),$(notdir $(CURDIR)))
#---------------------------------------------------------------------------------

export OUTPUT	:=	$(CURDIR)/$(TARGET)
export VPATH	:=	$(foreach dir,$(SOURCES),$(CURDIR)/$(dir))

CFILES		:=	$(notdir $(wildcard $(foreach dir,$(SOURCES),$(dir)/*.c)))
PICAFILES	:=	$(notdir $(wildcard $(foreach dir,$(SOURCES),$(dir)/*.v.pica)))

export OFILES	:=	$(CFILES:.c=.o) $(PICAFILES:.v.pica=.o)

export INCLUDE	:=	-I$(CURDIR) -I$(CTRULIB)/include -I$(CURDIR)/$(BUILD)

export BUILD	:=	$(CURDIR)/$(BUILD)

.PHONY: all clean

all:
	@[ -d $(BUILD) ] || mkdir -p $(BUILD)
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

clean:
	@echo "cleaning ..."
	@rm -fr $(BUILD) $(TARGET).elf $(TARGET).3dsx $(TARGET).smdh

#---------------------------------------------------------------------------------
else
#---------------------------------------------------------------------------------

include $(DEVKITARM)/3ds_rules

#---------------------------------------------------------------------------------
endif
