CC = sh-elf-gcc
CFLAGS = -O2 -ml -m4-single-only -ffreestanding -fno-builtin -nostdlib -Wall
OBJS = crt0.o main.o gd.o shim.o jvs.o jvshook.o pad.o yoko.o yokohook.o chain.o menu.o
1ST_READ.BIN: loader.elf
	sh-elf-objcopy -O binary $< $@
loader.elf: $(OBJS) link.ld
	$(CC) $(CFLAGS) -T link.ld -o $@ $(OBJS) -lgcc
%.o: %.c layout.h gd.h assets.h
	$(CC) $(CFLAGS) -c -o $@ $<
%.o: %.S
	$(CC) $(CFLAGS) -c -o $@ $<
clean:
	rm -f *.o loader.elf 1ST_READ.BIN
