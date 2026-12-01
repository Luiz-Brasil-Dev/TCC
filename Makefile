CC = gcc
CFLAGS = -O2 -std=c11 -Wall -Wextra
# -MMD -MP: gera *.d com as dependências de header de cada objeto (ver DEC-013 em docs/decisoes.md).
DEPFLAGS = -MMD -MP

OBJS_COMMON = util.o reader.o graph_load.o graph_stats.o objective.o

all: optim sim eval_nmi

optim: optim.o partitioner.o leiden_twins.o $(OBJS_COMMON)
	$(CC) $(CFLAGS) -o $@ $^ -lm

sim: sim.o tau_alt.o $(OBJS_COMMON)
	$(CC) $(CFLAGS) -o $@ $^ -lm

eval_nmi: eval_nmi.o reader.o util.o
	$(CC) $(CFLAGS) -o $@ $^ -lm

%.o: %.c
	$(CC) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

# Utilitários avulsos (não usados pelo pipeline principal).
tools: conversor generator

conversor: conversor.c
	$(CC) $(CFLAGS) -o $@ $<

generator: generator.c
	$(CC) $(CFLAGS) -o $@ $<

# Build de diagnóstico: AddressSanitizer + UBSan + auto-verificações internas do particionador.
asan: optim.c partitioner.c leiden_twins.c util.c reader.c graph_load.c graph_stats.c objective.c
	$(CC) -O1 -g -std=c11 -Wall -Wextra -fsanitize=address,undefined -fno-omit-frame-pointer \
		-DPARTITIONER_GREEDY_SELF_CHECK -DPARTITIONER_MERGE_SELF_CHECK -o optim_asan $^ -lm

clean:
	rm -f optim sim eval_nmi optim_asan conversor generator *.o *.d

-include $(wildcard *.d)

.PHONY: all tools asan clean
