CC ?= gcc
AVISOS = -std=c99 -Wall -Wextra -Wshadow -Wstrict-prototypes -Werror
VUELO = $(wildcard vuelo/src/*.c)
SIM = sim/planta.c sim/tierra.c
INC = -Ivuelo/inc -Isim
.PHONY: todo prueba campana monte tierra memoria limpia
todo: sonda pruebas/unidad
obj/%.o: vuelo/src/%.c $(wildcard vuelo/inc/*.h)
	@mkdir -p obj
	$(CC) $(AVISOS) -Wconversion -O2 $(INC) -c $< -o $@
OBJ = $(patsubst vuelo/src/%.c,obj/%.o,$(VUELO))
sonda: $(OBJ) $(SIM) sim/main.c sim/planta.h
	$(CC) $(AVISOS) -O2 $(INC) $(OBJ) $(SIM) sim/main.c -o $@ -lm
pruebas/unidad: pruebas/unidad.c $(OBJ) $(SIM)
	$(CC) $(AVISOS) -O2 $(INC) $^ -o $@ -lm
prueba: todo
	./pruebas/unidad
	./sonda --campana
	python3 tierra/estacion.py autoprueba
campana: sonda
	./sonda --campana
monte: sonda
	./sonda --monte 200
memoria:   # la misma campaña con detectores de errores de memoria y aritmética
	$(CC) $(AVISOS) -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all $(INC) $(VUELO) $(SIM) sim/main.c -o sonda_mem -lm
	./sonda_mem --campana
limpia:
	rm -rf obj sonda sonda_mem pruebas/unidad
