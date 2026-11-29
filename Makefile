TARGET		:= gorillatag_3ds
BUILD		:= build
SOURCES		:= .
INCLUDES	:= .

ARCH		:= -march=armv6k -mtune=mpcore -mfloat-abi=hard -ftree-vectorize
CFLAGS		:= -g -Wall -O3 $(ARCH) -ffunction-sections \
			   -I$(CURDIR) \
			   -I$(DEVKITPRO)/libctru/include \
			   -I$(DEVKITPRO)/libctru/libctru/include \
			   -I$(DEVKITPRO)/citro3d/include \
			   -I$(DEVKITPRO)/citro2d/include \
			   -I$(DEVKITPRO)/portlibs/3ds/include \
			   -I$(CURDIR)/$(BUILD) -D__3DS__

CXXFLAGS	:= $(CFLAGS) -fno-rtti -fno-exceptions
ASFLAGS		:= -g $(ARCH)
LDFLAGS		:= -specs=3dsx.specs -g $(ARCH) \
			   -L$(DEVKITPRO)/libctru/lib \
			   -L$(DEVKITPRO)/libctru/libctru/lib \
			   -L$(DEVKITPRO)/citro3d/lib \
			   -L$(DEVKITPRO)/citro2d/lib \
			   -L$(DEVKITPRO)/portlibs/3ds/lib \
			   -Wl,--start-group -lcitro2d -lcitro3d -lctru -lm -Wl,--end-group

export DEVKITPRO	?= /opt/devkitpro
export DEVKITARM	?= $(DEVKITPRO)/devkitARM
export PATH			:= $(DEVKITARM)/bin:$(PATH)

CFILES		:= $(wildcard *.c)
PICAFILES	:= $(wildcard *.v.pica)
OFILES		:= $(CFILES:.c=.o) $(PICAFILES:.v.pica=.shbin.o)

.PHONY: all clean

all: $(BUILD) $(TARGET).3dsx

$(BUILD):
	mkdir -p $(BUILD)

# Compile .v.pica shader using picasso and bin2s
$(BUILD)/%.shbin.o: %.v.pica
	picasso -o $(BUILD)/$*.shbin $<
	bin2s $(BUILD)/$*.shbin | arm-none-eabi-as -o $@
	@rm -f $(BUILD)/$*.shbin

$(BUILD)/%.o: %.c
	arm-none-eabi-gcc $(CFLAGS) -c $< -o $@

$(TARGET).elf: $(addprefix $(BUILD)/, $(OFILES))
	arm-none-eabi-gcc $(LDFLAGS) $^ -o $@

$(TARGET).3dsx: $(TARGET).elf
	3dsxtool $< $@ --smdh=$(TARGET).smdh 2>/dev/null || 3dsxtool $< $@

clean:
	rm -fr $(BUILD) $(TARGET).elf $(TARGET).3dsx $(TARGET).smdh
