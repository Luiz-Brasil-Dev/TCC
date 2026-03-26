CC = gcc
CFLAGS = -O2 -std=c11 -Wall -Wextra

OBJS_COMMON = reader.o graph_stats.o objective.o

all: sim optim

sim: sim.c $(OBJS_COMMON)
	$(CC) $(CFLAGS) -o sim sim.c $(OBJS_COMMON)

optim: optim.c partitioner.o $(OBJS_COMMON)
	$(CC) $(CFLAGS) -o optim optim.c partitioner.o $(OBJS_COMMON)

reader.o: reader.c reader.h
	$(CC) $(CFLAGS) -c reader.c

graph_stats.o: graph_stats.c graph_stats.h reader.h
	$(CC) $(CFLAGS) -c graph_stats.c

objective.o: objective.c objective.h graph_stats.h
	$(CC) $(CFLAGS) -c objective.c

partitioner.o: partitioner.c partitioner.h graph_stats.h objective.h reader.h
	$(CC) $(CFLAGS) -c partitioner.c

clean:
	rm -f sim optim *.o

.PHONY: all clean
