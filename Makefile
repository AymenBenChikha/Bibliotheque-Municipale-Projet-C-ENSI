# Makefile : alternative en ligne de commande au projet Code::Blocks.
CC     = gcc
CFLAGS = -Wall -Wextra -std=c99 -Iinclude

SRC = $(wildcard src/*.c)
OBJ = $(SRC:src/%.c=obj/%.o)
BIN = bin/bibliotheque

.PHONY: all debug run valgrind exe gui clean

all: CFLAGS += -O2
all: $(BIN)

# Faire "make clean" avant de passer de all à debug (ou l'inverse).
debug: CFLAGS += -g -O0
debug: $(BIN)

$(BIN): $(OBJ)
	@mkdir -p bin
	$(CC) $(OBJ) -o $@

# -MMD -MP : dépendances automatiques vers les fichiers d'en-tête.
obj/%.o: src/%.c
	@mkdir -p obj
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

# À lancer depuis la racine du projet pour que data/ soit trouvé.
run: all
	./$(BIN)

valgrind: debug
	valgrind --leak-check=full --error-exitcode=1 ./$(BIN)

# ---- Versions Windows, compilées depuis Linux avec MinGW (à tester avec wine) ----
MINGW   = x86_64-w64-mingw32-gcc
GUI_SRC = gui/gui_win32.c $(filter-out src/main.c src/menu.c, $(SRC))

# Application console pour Windows.
exe:
	@mkdir -p bin
	$(MINGW) $(CFLAGS) -O2 $(SRC) -o bin/Bibliotheque.exe

# Interface graphique Win32 : main.c et menu.c sont remplacés par gui/gui_win32.c.
gui:
	@mkdir -p bin
	$(MINGW) $(CFLAGS) -O2 $(GUI_SRC) -o bin/BibliothequeGUI.exe -mwindows -lcomctl32

clean:
	rm -rf obj bin

-include $(OBJ:.o=.d)
