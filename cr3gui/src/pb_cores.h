/*
 * How many threads a work that can be shared out is given: one for every core the system tells of, as long as there is memory for
 * them. A reader of 2026 has two cores; one with four gets four threads, an old one with a single core works as ever.
 */
#ifndef PB_CORES_H_INCLUDED
#define PB_CORES_H_INCLUDED

#include <stdio.h>
#include <unistd.h>

/// The memory that can be had without taking it from a program, in MB; -1: not known. (MemAvailable is not told by the old kernels.)
inline long pbFreeMemoryMb()
{
    FILE * f = fopen("/proc/meminfo", "r");
    if (f == NULL)
        return -1;
    char line[128];
    long sum = 0, kb = 0;
    bool any = false;
    while (fgets(line, sizeof(line), f) != NULL)
        if (sscanf(line, "MemFree: %ld", &kb) == 1 || sscanf(line, "Buffers: %ld", &kb) == 1 || sscanf(line, "Cached: %ld", &kb) == 1) {
            sum += kb;
            any = true;
        }
    fclose(f);
    return any ? sum / 1024 : -1;
}

/// mbEach: what every thread beside the first may take. 150 MB are left for the program itself and the firmware.
inline int pbWorkThreads(int mbEach)
{
    // (the cores there are and not those that are awake: the system puts a core to sleep while there is little to do)
    const long cores = sysconf(_SC_NPROCESSORS_CONF);
    const long spare = pbFreeMemoryMb() - 150;
    if (cores < 2 || spare < mbEach)
        return 1;
    const long fit = 1 + spare / mbEach;
    return (int)(cores < fit ? cores : fit);
}

#endif // PB_CORES_H_INCLUDED
