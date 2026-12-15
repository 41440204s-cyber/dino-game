# === Dino T-Rex Run (nmake 版本; 一般使用 build.bat 即可) ===
CC      = cl
CFLAGS  = /nologo /utf-8 /O2 /W3 /D_CRT_SECURE_NO_WARNINGS
LIBS    = user32.lib gdi32.lib winmm.lib
SRC     = src\main.c src\game.c src\dino.c src\obstacle.c src\world.c ^
          src\powerup.c src\egg.c src\input.c src\render.c src\sprites.c src\audio.c

dino: $(SRC)
	@if not exist build mkdir build
	$(CC) $(CFLAGS) /Fobuild\ /Febuild\$@ $(SRC) /link $(LIBS)

clean:
	-del /q build\*.obj 2>nul
	-del /q build\dino.exe 2>nul

.PHONY: dino clean
