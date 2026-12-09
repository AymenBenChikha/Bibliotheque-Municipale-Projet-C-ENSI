# Makefile : alternative en ligne de commande au projet Code::Blocks.
CC     = gcc
CFLAGS = -Wall -Wextra -std=c99 -Iinclude

SRC = $(wildcard src/*.c)
OBJ = $(SRC:src/%.c=obj/%.o)

.PHONY: all debug run valgrind exe gui clean

ifeq ($(OS),Windows_NT)
EXEEXT = .exe
MKDIR_P = if not exist "$1" mkdir "$1"
RM_DIR = if exist "$1" rmdir /s /q "$1"
RUN = .\$(BIN)
else
EXEEXT =
MKDIR_P = mkdir -p $1
RM_DIR = rm -rf $1
RUN = ./$(BIN)
endif

BIN = bin/bibliotheque$(EXEEXT)

all: CFLAGS += -O2
all: $(BIN)

# Faire "make clean" avant de passer de all à debug (ou l'inverse).
debug: CFLAGS += -g -O0
debug: $(BIN)

$(BIN): $(OBJ)
	@$(call MKDIR_P,bin)
	$(CC) $(OBJ) -o $@

# -MMD -MP : dépendances automatiques vers les fichiers d'en-tête.
obj/%.o: src/%.c
	@$(call MKDIR_P,obj)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

# À lancer depuis la racine du projet pour que data/ soit trouvé.
run: all
	$(RUN)

ifeq ($(OS),Windows_NT)
valgrind:
	@echo Valgrind is not available for native Windows builds; run this target from Linux or WSL with Valgrind installed.
	@exit /b 1
else
valgrind: debug
	valgrind --leak-check=full --error-exitcode=1 ./$(BIN)
endif

# ---- Versions Windows, compilées depuis Linux avec MinGW (à tester avec wine) ----
MINGW   = x86_64-w64-mingw32-gcc
GUI_SRC = gui/gui_win32.c $(filter-out src/main.c src/menu.c, $(SRC))

# Application console pour Windows.
exe:
	@$(call MKDIR_P,bin)
	$(MINGW) $(CFLAGS) -O2 $(SRC) -o bin/Bibliotheque.exe

# Interface graphique Win32 : main.c et menu.c sont remplacés par gui/gui_win32.c.
gui:
	@$(call MKDIR_P,bin)
	$(MINGW) $(CFLAGS) -O2 $(GUI_SRC) -o bin/BibliothequeGUI.exe -mwindows -lcomctl32

clean:
	@$(call RM_DIR,obj)
	@$(call RM_DIR,bin)

-include $(OBJ:.o=.d)
