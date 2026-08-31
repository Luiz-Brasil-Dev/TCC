CC = gcc
CFLAGS = -O2 -std=c11 -Wall -Wextra

OBJS_COMMON = reader.o graph_stats.o objective.o graph_load.o

all: sim optim eval_nmi

sim: sim.c $(OBJS_COMMON)
	$(CC) $(CFLAGS) -o sim sim.c $(OBJS_COMMON)

optim: optim.c partitioner.o $(OBJS_COMMON)
	$(CC) $(CFLAGS) -o optim optim.c partitioner.o $(OBJS_COMMON)

eval_nmi: eval_nmi.c reader.o
	$(CC) $(CFLAGS) -o eval_nmi eval_nmi.c reader.o -lm

reader.o: reader.c reader.h
	$(CC) $(CFLAGS) -c reader.c

graph_load.o: graph_load.c graph_load.h
	$(CC) $(CFLAGS) -c graph_load.c

graph_stats.o: graph_stats.c graph_stats.h reader.h graph_load.h variants.h
	$(CC) $(CFLAGS) -c graph_stats.c

objective.o: objective.c objective.h graph_stats.h variants.h
	$(CC) $(CFLAGS) -c objective.c

partitioner.o: partitioner.c partitioner.h graph_stats.h objective.h reader.h graph_load.h variants.h
	$(CC) $(CFLAGS) -c partitioner.c

clean:
	rm -f sim optim eval_nmi *.o

.PHONY: all clean
