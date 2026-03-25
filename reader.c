#include <stdio.h>
#include <stdlib.h>
#include "reader.h"

Partition load_partition(const char *filename) {

    FILE *f = fopen(filename, "r");

    if (!f) {
        printf("Error opening partition file\n");
        exit(1);
    }

    int capacity = 1000;
    int *community = malloc(capacity * sizeof(int));

    int n = 0;
    int maxC = -1;

    while (1) {

        int c;

        if (fscanf(f, "%d", &c) != 1)
            break;

        if (n >= capacity) {
            capacity *= 2;
            community = realloc(community, capacity * sizeof(int));
        }

        community[n] = c;

        if (c > maxC)
            maxC = c;

        n++;
    }

    fclose(f);

    Partition p;

    p.community = community;
    p.n = n;
    p.num_communities = maxC + 1;

    return p;
}

void free_partition(Partition *p) {

    free(p->community);
}