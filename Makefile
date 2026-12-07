# Compilação com gcc (Linux, macOS ou Windows com MinGW/MSYS2).
#   make        -> programa de terminal e biblioteca compartilhada
#   make run    -> roda a demonstração em terminal
#   make lib    -> só a biblioteca usada pela interface web
#   make clean  -> apaga os arquivos gerados

CC     = gcc
CFLAGS = -Wall -Wextra -std=c99

ifeq ($(OS),Windows_NT)
    EXE = sac.exe
    LIB = libsac.dll
else ifeq ($(shell uname),Darwin)
    EXE = sac
    LIB = libsac.dylib
else
    EXE = sac
    LIB = libsac.so
endif

all: $(EXE) $(LIB)

lib: $(LIB)

$(EXE): main.c sac.c fila.c sac.h fila.h
	$(CC) $(CFLAGS) -o $@ main.c sac.c fila.c

$(LIB): sac.c fila.c sac.h fila.h
	$(CC) $(CFLAGS) -shared -fPIC -DSAC_BUILD_DLL -o $@ sac.c fila.c

run: $(EXE)
	./$(EXE)

clean:
	rm -f $(EXE) $(LIB) *.o *.obj *.lib *.exp

.PHONY: all lib run clean
