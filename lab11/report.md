# Lab 11: The Race and the Semaphore

Sergiu Cătănoi, FAF-242

## Purpose of the work

To see a race condition happen (two threads increment the same counter and lose additions), then to fix it with a mutex and with a semaphore, and to use the same semaphore in three ways: as a lock (start value 1), as a signal (start value 0) and as a counter (start value 3).

## Before you start

```
mkdir -p ~/os-lab11 && cd ~/os-lab11
```

Every program is compiled with `-pthread` and without `-O2`, so the optimizer does not hide the race.

## Part 1. See the race

```
/* race.c - two threads add to the same counter, with no protection.
 * Build: gcc -Wall -pthread -o race race.c   (no -O2: keep counter++ in memory)
 * Run:   ./race (several times)
 */
#include <stdio.h>
#include <pthread.h>

#define N 1000000

long counter = 0;                 /* shared by both threads */

void *add(void *arg) {            /* read, add 1, write back: three steps */
    for (int i = 0; i < N; i++)
        counter++;
    return NULL;
}

int main(void) {
    pthread_t a, b;
    pthread_create(&a, NULL, add, NULL);
    pthread_create(&b, NULL, add, NULL);
    pthread_join(a, NULL);
    pthread_join(b, NULL);
    printf("counter = %ld (expected %d)\n", counter, 2 * N);
    return 0;
}
```

*Figure 1.1 – race, three runs: never 2 000 000*

I got 1491237, 1347316 and 1276462 instead of 2000000.

### Observe

**1. counter++ looks like one step. Write the three steps the CPU really does.**

1) load: read `counter` from memory into a register; 2) add: register = register + 1; 3) store: write the register back into `counter`.

**2. Describe, with those steps, how two threads can lose one addition.**

counter is 100. Thread A loads 100 into its register. Before A stores, thread B also loads 100 (A has not written yet). A adds 1 and stores 101; B adds 1 and also stores 101. Two increments were done, but the counter grew only by one: one addition is lost.

**3. Why is the result different at every run?**

Because it depends on how the two threads are interleaved, and this is decided by the scheduler, the two CPUs, interrupts and caches, which are different every time. The number of "collisions" between the steps of A and B changes from run to run, so the number of lost additions changes too.

## Part 2. Fix it: mutex, then semaphore

mutex.c is race.c with `pthread_mutex_lock(&lock)` / `pthread_mutex_unlock(&lock)` around `counter++`; sem.c uses a semaphore that starts at 1, `sem_wait(&s)` before and `sem_post(&s)` after:

```
/* mutex.c - the same counter, now protected by a mutex. */
long counter = 0;
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

void *add(void *arg) {
    for (int i = 0; i < N; i++) {
        pthread_mutex_lock(&lock);      /* only one thread past this line */
        counter++;                      /* the critical section */
        pthread_mutex_unlock(&lock);    /* let the other one in */
    }
    return NULL;
}
```

```
/* sem.c - the same counter, protected by a semaphore that starts at 1. */
long counter = 0;
sem_t s;

void *add(void *arg) {
    for (int i = 0; i < N; i++) {
        sem_wait(&s);       /* 1 -> 0: I go in; at 0: wait */
        counter++;
        sem_post(&s);       /* 0 -> 1: the next one may go in */
    }
    return NULL;
}
/* in main: sem_init(&s, 0, 1); ... sem_destroy(&s); */
```

(the full files are mutex.c and sem.c in this folder; main is the same as in race.c)

*Figure 2.1 – mutex and sem, three runs each: always 2 000 000*

```
time ./race
time ./mutex
time ./sem
```

*Figure 2.2 – The price of the lock*

On my VM: race 0.034 s (and wrong), mutex 0.303 s, sem 0.439 s. The same order as on the reference machine.

Then I made a copy of sem.c with start value 2:

*Figure 2.3 – sem.c with sem_init(&s, 0, 2): the race is back*

### Observe

**1. Run mutex and sem three times each. Is the answer always 2 000 000?**

Yes, all six runs printed `counter = 2000000 (expected 2000000)`.

**2. What would happen in sem.c with sem_init(&s, 0, 2)? Try it and explain.**

The answer is wrong again (1914302, 1951011, 1838955). A semaphore that starts at 2 lets two threads pass `sem_wait` at the same time, and we have only two threads, so both can be inside the critical section together and `counter++` races exactly like in race.c (a little less often, because they still slow each other down with the semaphore operations). To be a lock, a semaphore must start at 1.

**3. Why is the locked version slower?**

Every one of the 2 000 000 increments now also costs a lock and an unlock (atomic instructions and, when the other thread holds the lock, a wait and sometimes a futex system call to sleep and wake up: see the large "sys" time). Also only one thread can be inside at a time, so the two threads mostly wait for each other instead of running in parallel.

## Part 3. A semaphore as a signal

```
/* order.c - thread B must wait until thread A has written the message.
 * A semaphore that starts at 0 is a signal: sem_wait blocks until someone posts.
 */
char message[32];           /* starts at 0: nothing is ready yet */
sem_t ready;

void *writer(void *arg) {
    sleep(1);               /* pretend the work takes a while */
    strcpy(message, "hello");
    printf("A: message written\n");
    sem_post(&ready);       /* 0 -> 1: wake up B */
    return NULL;
}

void *reader(void *arg) {
    printf("B: waiting for the message...\n");
    sem_wait(&ready);       /* blocks while the value is 0 */
    printf("B: I read \"%s\"\n", message);
    return NULL;
}
/* main: sem_init(&ready, 0, 0); create B first, then A; join both */
```

*Figure 3.1 – order: B waits one second for A*

B printed its first line at once, then nothing happened for one second, then A wrote the message and B read "hello".

*Figure 3.2 – order.c with start value 1*

### Observe

**1. Change the start value to 1, compile, run. What does B read now, and why?**

B reads an empty string: `B: I read ""`, and only after that A writes the message. With start value 1 the door is already open, so `sem_wait` in B does not wait at all (1 -> 0), and B reads `message` while it is still all zeros, before A has written anything.

**2. Put it back to 0. In one sentence: what does a semaphore that starts at 0 mean?**

"Nothing has happened yet": whoever calls sem_wait sleeps until another thread signals with sem_post that the event (here, the message is ready) has happened.

## Part 4. A semaphore as a counter: the parking lot

```
/* parking.c - 6 cars, 3 places. A semaphore that starts at 3 counts the free places. */
#define PLACES 3
#define CARS 6

sem_t places;                           /* free places */
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
int inside = 0;                         /* only for printing */

void *car(void *arg) {
    long id = (long)arg;
    sem_wait(&places);                  /* take a place, or wait */
    pthread_mutex_lock(&lock);
    inside++;
    printf("car %ld enters (inside: %d)\n", id, inside);
    pthread_mutex_unlock(&lock);

    sleep(1);                           /* parked */

    pthread_mutex_lock(&lock);
    inside--;
    printf("car %ld leaves (inside: %d)\n", id, inside);
    pthread_mutex_unlock(&lock);
    sem_post(&places);                  /* give the place back */
    return NULL;
}
/* main: sem_init(&places, 0, PLACES); create 6 car threads; join them */
```

*Figure 4.1 – parking: never more than 3 cars inside*

*Figure 4.2 – parking with PLACES 1*

### Observe

**1. What is the largest value of "inside" you see? Which line of code guarantees it?**

3. It is guaranteed by `sem_wait(&places);` in car(), together with `sem_init(&places, 0, PLACES)`: the semaphore starts at 3, each car that enters takes one unit, and the 4th car sleeps in sem_wait until a car leaving calls `sem_post(&places)`.

**2. Set PLACES to 1. What does the semaphore become?**

A lock (a mutex): only one car can be inside at a time, so the cars go strictly one after another: enter, leave, enter, leave (inside is always 1 or 0).

## Conclusions

`counter++` is three steps (load, add, store), so two threads lose additions when their steps interleave, and the result changes every run. A mutex or a semaphore that starts at 1 makes the increment a critical section and gives the right answer, at the price of being about ten times slower. The same semaphore is a lock when it starts at 1, a signal when it starts at 0 (wait for an event), and a counter of free resources when it starts at N (here 3 parking places); with a wrong start value (2 for the lock, 1 for the signal) the protection is gone.
