include $(WSROOT)/build/makefiles/makefile.master

OBJS = disk_access_diegos.o fat.o fat_format.o fat_internals.o \
       fat_names.o fat_print.o mbr.o bpb.o

OBJSO = $(addprefix $(OBJPREFIX)/, $(OBJS))

all: objdirs $(OBJSO)
	$(AR) $(OBJPREFIX)_fat.a $(OBJSO)

clean:
	rm -rf $(OBJSO) *.a
