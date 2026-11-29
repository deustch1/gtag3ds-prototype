TARGET		:= gorillatag_3ds
BUILD		:= build
SOURCES		:= .
INCLUDES	:= .

ARCH		:= -march=armv6k -mtune=mpcore -mfloat-abi=hard -ftree-vectorize
CFLAGS		:= -g -Wall -O3 $(ARCH) -ffunction-sections $(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) -I$(CURDIR)/$(BUILD)
CXXFLAGS	:= $(CFLAGS) -fno-rtti -fno-exceptions
ASFLAGS		:= -g $(ARCH)
LDFLAGS		:= -specs=3dsx.specs -g $(ARCH) -Wl,--start-group -lcitro3d -lctru -lm -Wl,--end-group

export DEVKITPRO	?= /opt/devkitpro
export DEVKITARM	?= $(DEVKITPRO)/devkitARM
export PATH			:= $(DEVKITARM)/bin:$(PATH)

CFILES		:= $(wildcard *.c)
PICAFILES	:= $(wildcard *.v.pica)
OFILES		:= $(CFILES:.c=.o) $(PICAFILES:.v.pica=.o)

.PHONY: all clean

all: $(BUILD) $(TARGET).3dsx

$(BUILD):
	mkdir -p $(BUILD)

%.o: %.v.pica
	picasso $< $(BUILD)/$*.gsh
	bin2s $(BUILD)/$*.gsh | $(PREFIX)as -o $(BUILD)/$*.o

$(BUILD)/%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

$(TARGET).elf: $(addprefix $(BUILD)/, $(OFILES))
	$(CC) $(LDFLAGS) $^ -o $@

$(TARGET).3dsx: $(TARGET).elf
	3dsxtool $< $@ --smdh=$(TARGET).smdh 2>/dev/null || 3dsxtool $< $@

clean:
	rm -fr $(BUILD) $(TARGET).elf $(TARGET).3dsx $(TARGET).smdh
