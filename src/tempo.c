#define _POSIX_C_SOURCE 199309L
#include "tempo.h"
#include <time.h>

double tempo_atual_segundos(void)
{
    struct timespec instante;
    clock_gettime(CLOCK_MONOTONIC, &instante);
    return (double)instante.tv_sec + (double)instante.tv_nsec / 1e9;
}
