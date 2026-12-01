CL65 ?= cl65
CCFLAGS ?= -Oirs
EDITOR_FLAGS ?= -Ors

# Keep the established banked-storage optimization flags separate from editor size tuning.
X16PERF.PRG: editor.o document.o machine.o
	$(CL65) -t cx16 --cpu 65c02 -m x16perfect.map -o $@ $^

editor.o: editor.c document.h
	$(CL65) -t cx16 --cpu 65c02 $(EDITOR_FLAGS) -c -o $@ $<

document.o: document.c document.h
	$(CL65) -t cx16 --cpu 65c02 $(CCFLAGS) -c -o $@ $<

machine.o: machine.s
	$(CL65) -t cx16 --cpu 65c02 -c -o $@ $<

clean:
	rm -f *.o tests/*.o x16perfect.map X16PERF.PRG STORAGE.PRG SAVETEST.PRG RETRIEVE.PRG

STORAGE.PRG: tests/storage.c document.o machine.o document.h
	$(CL65) -t cx16 --cpu 65c02 $(CCFLAGS) -o $@ $< document.o machine.o

SAVETEST.PRG: tests/save-replace.c document.o machine.o document.h
	$(CL65) -t cx16 --cpu 65c02 $(CCFLAGS) -o $@ $< document.o machine.o

RETRIEVE.PRG: tests/retrieve.c document.o machine.o document.h
	$(CL65) -t cx16 --cpu 65c02 $(CCFLAGS) -o $@ $< document.o machine.o
