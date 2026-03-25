#ifndef PARTITION_READER_H
#define PARTITION_READER_H

typedef struct {

    int *community;
    int n;
    int num_communities;

} Partition;

Partition load_partition(const char *filename);
void free_partition(Partition *p);

#endif