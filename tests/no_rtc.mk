include Makefile
N64_ROM_RTC :=
N64_TOOLFLAGS := --toc --title "IW64 Software Clock"
N64_LDFLAGS += --wrap joybus_rtc_detect_async
build/no_rtc.o: tests/no_rtc.c
	@$(CC) -c $(CFLAGS) -o $@ $<
NoRTC.z64: tests/no_rtc.mk build/field.dfs
build/NoRTC.elf: build/no_rtc.o $(OBJ)
