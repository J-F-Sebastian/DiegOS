include $(WSROOT)/build/makefiles/makefile.master

OBJS = fs.o fs_print.o partition.o

OBJSO = $(addprefix $(OBJPREFIX)/, $(OBJS))

CFLAGS+= -I$(WSROOT)/fat

all: objdirs $(OBJSO)
	$(AR) $(OBJPREFIX)_fs.a $(OBJSO)

clean:
	rm -rf $(OBJSO) *.a
