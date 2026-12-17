EE_BIN = vu0_round.elf
EE_OBJS = main.o
EE_LIBS = -ldebug

all: $(EE_BIN)

# cases.h and expected.md are written by cases.py (python3 cases.py) and kept in the repository.

clean:
	rm -f $(EE_BIN) $(EE_OBJS)

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
