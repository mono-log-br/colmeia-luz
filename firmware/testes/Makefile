# Testes de unidade da lógica pura (components/luz) no host, com gcc e sem dependências externas.
#   make          compila e roda
#   make limpar   apaga o que foi compilado

CC ?= gcc
LUZ := ../components/luz
CFLAGS += -std=c11 -D_DEFAULT_SOURCE -Wall -Wextra -Werror -Wno-unused-parameter -g -O1 \
          -fsanitize=address,undefined -fno-omit-frame-pointer -I$(LUZ)/include -Icjson
LDFLAGS += -fsanitize=address,undefined

FONTES_LUZ := $(wildcard $(LUZ)/*.c)
FONTES_TESTES := $(wildcard *.c)
OBJ := build-host

.PHONY: tudo testes limpar
tudo: testes

# O cJSON é de fora: compila sem os avisos como erro.
$(OBJ)/cJSON.o: cjson/cJSON.c cjson/cJSON.h
	@mkdir -p $(OBJ)
	$(CC) -std=c11 -g -O1 -fsanitize=address,undefined -c -o $@ cjson/cJSON.c

$(OBJ)/testes: $(FONTES_LUZ) $(FONTES_TESTES) $(OBJ)/cJSON.o $(wildcard $(LUZ)/include/*.h) teste.h
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -o $@ $(FONTES_LUZ) $(FONTES_TESTES) $(OBJ)/cJSON.o $(LDFLAGS)

testes: $(OBJ)/testes
	./$(OBJ)/testes

limpar:
	rm -rf $(OBJ)
