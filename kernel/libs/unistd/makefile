include $(WSROOT)/build/makefiles/makefile.master

OBJS = lseek.o open.o read.o write.o fdescr.o sleep.o fcntl.o\
       access.o close.o block_rw.o char_rw.o ioctl.o

OBJSO = $(addprefix $(OBJPREFIX)/, $(OBJS))

all: objdirs $(OBJSO)
	$(AR) $(OBJPREFIX)_libunistd.a $(OBJSO)

clean:
	rm -rf $(OBJSO) *.a
