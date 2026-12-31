# This is a host tool, won't use the makefile infra of DiegOS
.PHONY: all clean

OBJSC = fat_format.o fat_internals.o fat_names.o
OBJSB = main_floppy.o mkimgfd.o
OBJSA = main.o mkimg.o mbr.o
OBJSR = mkimgfdraw.o
CFLAGS += -O1 -Wall -Wextra -Winline -Wcast-align -g3
CFLAGS += -I.
CFLAGS += -D_MKIMAGE_

all: $(OBJSC) $(OBJSB) $(OBJSA) $(OBJSR)
	$(CC) -o mkimage $(OBJSA) $(OBJSC)
	$(CC) -o mkfloppy $(OBJSB) $(OBJSC)
	$(CC) -o mkfloppyraw $(OBJSR)

clean:
	rm -f *.o mkimage mkfloppy mkfloppyraw
