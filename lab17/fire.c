/* fire.c - threads of one process share the same memory.
 * They all add to the same counter, a million times each, WITHOUT a lock.
 * Build: gcc -Wall -Wextra -pthread -o fire fire.c                  (2 threads, Part 1)
 *        gcc -Wall -Wextra -pthread -DNTHREADS=4 -o fire4 fire.c    (4 threads, Part 2)
 * Run:   ./fire
 */
#include <stdio.h>
#include <pthread.h>

#define N 1000000
#ifndef NTHREADS
#define NTHREADS 2
#endif

long counter = 0;               /* one variable, shared by all threads */

void *work(void *arg) {
    long id = (long)arg;
    printf("thread %ld sees counter = %ld\n", id, counter);
    for (int i = 0; i < N; i++)
        counter++;              /* NOT atomic: read, add, write */
    return NULL;
}

int main(void) {
    pthread_t t[NTHREADS];
    for (long i = 0; i < NTHREADS; i++)
        pthread_create(&t[i], NULL, work, (void *)(i + 1));
    for (int i = 0; i < NTHREADS; i++)
        pthread_join(t[i], NULL);
    printf("expected: %d\n", NTHREADS * N);
    printf("counter: %ld (lost updates: the race)\n", counter);
    return 0;
}
