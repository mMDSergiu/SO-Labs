# Lab 17: Threads Share Memory, and Race

Sergiu Cătănoi, FAF-242

## Purpose of the work

To see both sides of threads: they share the memory of their process, so one thread sees immediately what another wrote, and, for the same reason, when two threads change the same variable without protection, updates are lost.

## Before you start

```
mkdir -p ~/os-lab17 && cd ~/os-lab17
```

My VM has 2 CPUs, so two threads can really run at the same time.

## Part 1. Shared and racing

```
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
```

It is the program from the sheet; I only replaced the two `pthread_t a, b` with an array of `NTHREADS` threads (2 by default), so that Part 2 needs no second file: it is the same source compiled with `-DNTHREADS=4`.

*Figure 1.1 – fire with two threads, five runs*

The final counter was 1525918, 1216667, 1414031, 1349332 and 1531476 — always less than 2 000 000 and different every time. In the first three runs both threads started before the other had done anything (both see 0), in the last two the thread that started second already saw 156041 and 417110.

### Observe

**Thread 2 prints a non-zero counter at the start. What does that prove about the memory of the two threads?**

That the threads share the same memory: there is only one `counter` variable in the process, not a copy per thread. The thread that started second read, at its very first line, the value that the other thread had already written (156041 and 417110 in runs 4 and 5) — the changes of one thread are visible to the other immediately, without any copying or message.

**Why is the final counter less than 2000000, and different each run? Explain with the three steps of counter++.**

`counter++` is three steps: load counter into a register, add 1 to the register, store the register back. When both threads do these steps at the same time on the two CPUs, both can load the same value (say 500), both add 1 and both store 501: two increments, but the counter grew by one, so one update is lost. This happens many thousands of times in two million increments. How often it happens depends on the exact timing of the two threads (scheduling, the other CPU, interrupts, caches), which is different at every run, so the result is different every time.

## Part 2. Make it worse, then think

```
gcc -Wall -Wextra -pthread -DNTHREADS=4 -o fire4 fire.c
```

*Figure 2.1 – fire with four threads, three runs*

- 2 threads, expected 2 000 000: got 1.22 – 1.53 million, so about 0.47 – 0.78 million lost (24–39 %);
- 4 threads, expected 4 000 000: got 1.51, 2.69 and 3.19 million, so about 0.8 – 2.5 million lost (20–62 %).

Yes, the loss gets bigger: with four threads more updates are lost in absolute numbers and the results jump much more from run to run (in one run 62 % of the additions disappeared). My VM has only 2 CPUs, so only two of the four threads run at the same instant, but the scheduler also switches threads in the middle of the three steps, and every switch between a load and a store can throw away the work the other threads did meanwhile.

On paper, one way to make counter++ safe: put a lock around it, so that the load, add and store of one thread are done before another thread may start them:

```
pthread_mutex_lock(&lock);
counter++;
pthread_mutex_unlock(&lock);
```

(or make the increment one indivisible instruction, `atomic_fetch_add(&counter, 1)`).

### Observe

**In one sentence: what single idea would stop the lost updates?**

Mutual exclusion: make `counter++` a critical section (with a lock, or as one atomic operation), so that only one thread at a time can do the read–add–write on the counter.

## Conclusions

Threads of one process share all their memory: a value written by one thread is seen at once by the others, which is what makes threads fast and easy to communicate. The same sharing makes `counter++` dangerous, because it is three separate steps and the threads' steps interleave, so updates are lost, more with more threads and differently at every run. The fix is mutual exclusion around the shared update.
