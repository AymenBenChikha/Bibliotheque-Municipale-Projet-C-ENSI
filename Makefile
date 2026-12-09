# Makefile : alternative en ligne de commande au projet Code::Blocks.
CC     = gcc
CFLAGS = -Wall -Wextra -std=c99 -Iinclude

SRC = $(wildcard src/*.c)
OBJ = $(SRC:src/%.c=obj/%.o)

ifeq ($(OS),Windows_NT)
BIN = bin/bibliotheque.exe
MKDIR_BIN = if not exist bin mkdir bin
MKDIR_OBJ = if not exist obj mkdir obj
MINGW = $(CC)
else
BIN = bin/bibliotheque
MKDIR_BIN = mkdir -p bin
MKDIR_OBJ = mkdir -p obj
endif

.PHONY: all debug run valgrind exe gui clean

all: CFLAGS += -O2
all: $(BIN)

# Faire "make clean" avant de passer de all à debug (ou l'inverse).
debug: CFLAGS += -g -O0
debug: $(BIN)

$(BIN): $(OBJ)
	@$(MKDIR_BIN)
	$(CC) $(OBJ) -o $@

# -MMD -MP : dépendances automatiques vers les fichiers d'en-tête.
obj/%.o: src/%.c
	@$(MKDIR_OBJ)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

# À lancer depuis la racine du projet pour que data/ soit trouvé.
ifeq ($(OS),Windows_NT)
run: all
	$(BIN)
else
run: all
	./$(BIN)
endif

valgrind: debug
	valgrind --leak-check=full --error-exitcode=1 ./$(BIN)

# ---- Versions Windows, compilées depuis Linux avec MinGW (à tester avec wine) ----
MINGW   = x86_64-w64-mingw32-gcc
GUI_SRC = gui/gui_win32.c $(filter-out src/main.c src/menu.c, $(SRC))

# Application console pour Windows.
exe:
	@$(MKDIR_BIN)
	$(MINGW) $(CFLAGS) -O2 $(SRC) -o bin/Bibliotheque.exe

# Interface graphique Win32 : main.c et menu.c sont remplacés par gui/gui_win32.c.
gui:
	@$(MKDIR_BIN)
	$(MINGW) $(CFLAGS) -O2 $(GUI_SRC) -o bin/BibliothequeGUI.exe -mwindows -lcomctl32

ifeq ($(OS),Windows_NT)
clean:
	@if exist obj rmdir /s /q obj
	@if exist bin rmdir /s /q bin
else
clean:
	rm -rf obj bin
endif

-include $(OBJ:.o=.d)
