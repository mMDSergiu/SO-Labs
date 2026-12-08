# Lab 12: Producer, Consumer and the Other Tools

Sergiu Cătănoi, FAF-242

## Purpose of the work

To make the synchronization tools work together: two semaphores and a mutex for the producer–consumer buffer, a mutex with a condition variable for "wait until ready", two semaphores for readers and writers, and finally two mutexes that deadlock when taken in opposite order, and the fix.

## Before you start

```
mkdir -p ~/os-lab12 && cd ~/os-lab12
```

Same VM and tools as in Lab 11, every program compiled with `gcc -Wall -pthread`.

## Part 1. Producer and consumer

```
/* prodcons.c - producer and consumer around a buffer of 4 slots.
 * empty = free slots (starts at SIZE), full = filled slots (starts at 0), lock = the buffer itself.
 * Build: gcc -Wall -pthread -o prodcons prodcons.c
 */
#include <stdio.h>
#include <unistd.h>
#include <pthread.h>
#include <semaphore.h>

#define SIZE 4
#define ITEMS 8

int buf[SIZE];
int in = 0, out = 0, count = 0;     /* count only for printing */
sem_t empty, full;
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

void *producer(void *arg) {
    for (int item = 1; item <= ITEMS; item++) {
        sem_wait(&empty);           /* wait for a free slot */
        pthread_mutex_lock(&lock);
        buf[in] = item;
        in = (in + 1) % SIZE;
        count++;
        printf("put %d (in buffer: %d)\n", item, count);
        pthread_mutex_unlock(&lock);
        sem_post(&full);            /* one more filled slot */
    }
    return NULL;
}

void *consumer(void *arg) {
    for (int k = 0; k < ITEMS; k++) {
        sem_wait(&full);            /* wait for something to take */
        pthread_mutex_lock(&lock);
        int item = buf[out];
        out = (out + 1) % SIZE;
        count--;
        printf("              take %d (in buffer: %d)\n", item, count);
        pthread_mutex_unlock(&lock);
        sem_post(&empty);           /* one more free slot */
        usleep(300000);             /* the consumer is slow */
    }
    return NULL;
}

int main(void) {
    sem_init(&empty, 0, SIZE);
    sem_init(&full, 0, 0);
    pthread_t p, c;
    pthread_create(&c, NULL, consumer, NULL);
    pthread_create(&p, NULL, producer, NULL);
    pthread_join(p, NULL);
    pthread_join(c, NULL);
    sem_destroy(&empty);
    sem_destroy(&full);
    return 0;
}
```

*Figure 1.1 – prodcons: the buffer never holds more than 4 items*

The producer fills the 4 slots at once, then it can put one item only after the consumer takes one (every 0.3 s), so "in buffer" goes 4, 3, 4, 3, ... and finally down to 0.

For question 3 I made a copy where the producer locks the mutex before `sem_wait(&empty)`:

*Figure 1.2 – Mutex taken before sem_wait(&empty): the program hangs*

### Observe

**1. The producer is fast, yet "in buffer" never goes above 4. Which call stops it?**

`sem_wait(&empty)` in producer(). empty starts at 4 (free slots); after 4 puts it is 0 and the producer sleeps there until the consumer frees a slot with `sem_post(&empty)`.

**2. Who waits at the start: the consumer or the producer? Which call makes it wait?**

The consumer. It is created first, but `full` starts at 0 (no filled slot), so it sleeps in `sem_wait(&full)` until the producer puts the first item and calls `sem_post(&full)`.

**3. Swap the first two lines: lock the mutex BEFORE sem_wait(&empty). What happens when the buffer is full, and why?**

The program hangs after `put 4` (I stopped it with `timeout 5`, exit code 124). When the buffer is full, the producer takes the mutex and then sleeps in `sem_wait(&empty)` while still holding the mutex. The consumer must lock the same mutex to take an item, so it waits for the producer, and the producer waits for the consumer to free a slot: a deadlock. Rule: never sleep on a semaphore while holding the lock the other side needs.

## Part 2. The condition variable

```
/* condvar.c - the order.c problem, solved with a mutex and a condition variable.
 * Build: gcc -Wall -pthread -o condvar condvar.c
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>

char message[32];
int ready = 0;                                  /* the condition itself */
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t changed = PTHREAD_COND_INITIALIZER;

void *writer(void *arg) {
    sleep(1);
    pthread_mutex_lock(&lock);
    strcpy(message, "hello");
    ready = 1;
    printf("A: message written\n");
    pthread_cond_signal(&changed);              /* wake one waiter */
    pthread_mutex_unlock(&lock);
    return NULL;
}

void *reader(void *arg) {
    pthread_mutex_lock(&lock);
    while (!ready) {                            /* while, not if: re-check after waking */
        printf("B: not ready, I sleep\n");
        pthread_cond_wait(&changed, &lock);     /* unlocks, sleeps, locks again */
    }
    printf("B: I read \"%s\"\n", message);
    pthread_mutex_unlock(&lock);
    return NULL;
}

int main(void) {
    pthread_t a, b;
    pthread_create(&b, NULL, reader, NULL);
    pthread_create(&a, NULL, writer, NULL);
    pthread_join(a, NULL);
    pthread_join(b, NULL);
    return 0;
}
```

*Figure 2.1 – condvar: B sleeps until A has written*

*Figure 2.2 – The same program with if instead of while*

### Observe

**1. In order.c (Lab 11) the semaphore itself remembered that the message was ready. Here, which variable remembers it?**

The normal variable `ready` (protected by the mutex). The condition variable `changed` remembers nothing; it is only the place where B sleeps. If A signals before B waits, the signal is lost, but `ready == 1` stays, so B does not wait at all.

**2. Replace "while (!ready)" with "if (!ready)". Does it still work here?**

Yes, in this program the output is the same (Figure 2.2): there is only one waiter and one signal, and the signal comes only after `ready = 1`.

**3. Then why do we write while? Give one reason why a thread can wake up and still find ready == 0.**

Because waking up does not guarantee the condition is true. pthread_cond_wait is allowed to return without any signal (a spurious wakeup); also, with several readers, another thread can be woken first, take the mutex and change the state back (for example consume the message) before this thread gets the mutex. With `while` the thread checks `ready` again and goes back to sleep if it is still 0; with `if` it would continue with wrong data.

## Part 3. Readers and writers

```
/* readers.c - readers and writers with two semaphores.
 * Many readers may read together; a writer must be alone.
 * Build: gcc -Wall -pthread -o readers readers.c
 */
#include <stdio.h>
#include <unistd.h>
#include <pthread.h>
#include <semaphore.h>

#define READERS 3
#define WRITERS 2

int value = 0;          /* the shared data */
int readers = 0;        /* how many are reading now */
sem_t rlock;            /* protects the counter readers */
sem_t room;             /* 1 = the room is free for a writer */

void *reader(void *arg) {
    long id = (long)arg;
    sem_wait(&rlock);
    if (++readers == 1)         /* the first reader in locks out the writers */
        sem_wait(&room);
    sem_post(&rlock);

    printf("reader %ld reads %d (readers inside: %d)\n", id, value, readers);
    usleep(200000);

    sem_wait(&rlock);
    if (--readers == 0)         /* the last reader out lets the writers in */
        sem_post(&room);
    sem_post(&rlock);
    return NULL;
}

void *writer(void *arg) {
    long id = (long)arg;
    sem_wait(&room);            /* alone in the room */
    value += 10;
    printf("writer %ld writes %d (alone)\n", id, value);
    usleep(200000);
    sem_post(&room);
    return NULL;
}

int main(void) {
    sem_init(&rlock, 0, 1);
    sem_init(&room, 0, 1);
    pthread_t r[READERS], w[WRITERS];
    pthread_create(&w[0], NULL, writer, (void *)1L);
    for (long i = 0; i < READERS; i++)
        pthread_create(&r[i], NULL, reader, (void *)(i + 1));
    pthread_create(&w[1], NULL, writer, (void *)2L);
    for (int i = 0; i < READERS; i++) pthread_join(r[i], NULL);
    for (int i = 0; i < WRITERS; i++) pthread_join(w[i], NULL);
    return 0;
}
```

*Figure 3.1 – readers, three runs*

In two runs the readers got the room first and read 0, in the third writer 1 was first and the readers read 10; once two lines show the same count (3, 3). In every run the three readers are inside together and each writer writes alone.

### Observe

**1. Three readers are inside at the same time, but a writer is always alone. Which two lines of reader() make that possible?**

`if (++readers == 1) sem_wait(&room);` — only the first reader takes the room, the others just increase the counter and go in — and `if (--readers == 0) sem_post(&room);` — only the last reader out gives the room back. While at least one reader is inside, `room` is 0 and every writer sleeps in `sem_wait(&room)`.

**2. Why does the counter readers need its own lock (rlock)? What could go wrong without it?**

`++readers` and `--readers` are load–add–store, the same race as counter++ in Lab 11. Without rlock two readers could both read 0 and both write 1: both would think they are the first and both call `sem_wait(&room)`, so the second one blocks forever (or two readers leaving could both see a wrong value and the room is never released, or released twice and a writer enters while a reader is inside).

**3. Imagine readers that keep arriving without a pause. What happens to writer 2?**

It never gets in: as long as there is always at least one reader inside, `readers` never goes back to 0, `room` is never posted, and writer 2 waits forever although the system is working. This is starvation (this solution favours the readers).

## Part 4. Build a deadlock, then remove it

The original version: one() takes A then B, two() takes B then A, with `sleep(1)` in between:

```
void *two(void *arg) {           /* ORIGINAL version (deadlock_orig.c) */
    pthread_mutex_lock(&B);
    printf("two: I have B, I want A\n");
    sleep(1);
    pthread_mutex_lock(&A);        /* waits for one */
    printf("two: I have both\n");
    pthread_mutex_unlock(&A);
    pthread_mutex_unlock(&B);
    return NULL;
}
```

```
timeout 5 ./deadlock_orig; echo "exit code: $?"
```

*Figure 4.1 – The deadlock: two lines, then nothing, killed after 5 s*

The fix (deadlock.c, the version I hand in): two() also takes A first, then B, like one():

```
/* deadlock.c - two threads, two mutexes (FIXED version: both take A, then B).
 * The original version took B first in two(), which deadlocks.
 * Build: gcc -Wall -pthread -o deadlock deadlock.c
 * Run:   timeout 5 ./deadlock; echo "exit code: $?"   (124 = killed by timeout)
 */
#include <stdio.h>
#include <unistd.h>
#include <pthread.h>

pthread_mutex_t A = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t B = PTHREAD_MUTEX_INITIALIZER;

void *one(void *arg) {
    pthread_mutex_lock(&A);
    printf("one: I have A, I want B\n");
    sleep(1);
    pthread_mutex_lock(&B);
    printf("one: I have both\n");
    pthread_mutex_unlock(&B);
    pthread_mutex_unlock(&A);
    return NULL;
}

void *two(void *arg) {
    pthread_mutex_lock(&A);        /* the fix: lock A first here too */
    printf("two: I have B, I want A\n");
    sleep(1);
    pthread_mutex_lock(&B);
    printf("two: I have both\n");
    pthread_mutex_unlock(&B);
    pthread_mutex_unlock(&A);
    return NULL;
}

int main(void) {
    pthread_t t1, t2;
    pthread_create(&t1, NULL, one, NULL);
    pthread_create(&t2, NULL, two, NULL);
    pthread_join(t1, NULL);
    pthread_join(t2, NULL);
    printf("done\n");
    return 0;
}
```

*Figure 4.2 – The fixed version finishes: done, exit code 0*

This time two got A first, so its lines came first; both threads finish.

Then I removed the two `sleep(1)` lines from the original version and ran it ten times:

*Figure 4.3 – The original without sleep, ten runs*

### Observe

**1. In the stuck run, which thread holds which mutex, and which one is each thread waiting for? Draw the circle.**

one holds A and waits for B; two holds B and waits for A.

```
   one ──holds──> A
    ^              |
 waits for      wanted by
    |              v
    B <──holds── two
```

one → waits for B → held by two → waits for A → held by one: a circle, so nobody can continue.

**2. Remove both sleep(1) lines from the ORIGINAL version and run it ten times. Does it still always hang? Why is that worse, not better?**

No: in my ten runs it hung 2 times (exit code 124) and finished 8 times (exit code 0); in 200 runs it hung 57 times. Without the sleep, one thread often takes both locks before the other starts. This is worse, because the bug is still there but appears only sometimes: the program passes the tests most of the time and then freezes randomly in real use, and it is very hard to reproduce and debug.

**3. In one sentence: why can taking the locks in the same order never deadlock?**

If everyone takes A before B, a thread that holds B already holds A, so no thread can hold B while waiting for A, and the circle of waiting can never close.

## Conclusions

The producer–consumer buffer needs three tools: a counting semaphore for the free slots, one for the filled slots and a mutex for the buffer itself, and the order matters: sleeping on a semaphore while holding the mutex deadlocks. A condition variable is only a place to sleep; the real state is a normal variable checked in a `while` loop under the mutex. Readers–writers lets many readers in together but can starve the writers. A deadlock needs a circle of threads each holding a lock the next one wants; taking the locks always in the same global order breaks the circle, while removing the sleep only hides the bug.
