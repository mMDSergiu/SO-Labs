#include "kernel/types.h"
#include "user/user.h"

// One stage of the sieve: the first number read from left is a prime;
// pass on only the numbers it does not divide, to a new child stage.
void
stage(int left) __attribute__((noreturn));

void
stage(int left)
{
  int p, n;

  if(read(left, &p, sizeof(p)) != sizeof(p)){   // nothing left: end of the chain
    close(left);
    exit(0);
  }
  printf("prime %d\n", p);

  int right[2];
  pipe(right);
  if(fork() == 0){
    close(right[1]);
    close(left);
    stage(right[0]);
  }
  close(right[0]);
  while(read(left, &n, sizeof(n)) == sizeof(n))
    if(n % p != 0)
      write(right[1], &n, sizeof(n));
  close(left);
  close(right[1]);                    // lets the next stage see end of file
  wait(0);
  exit(0);
}

int
main(int argc, char *argv[])
{
  int p[2];

  pipe(p);
  if(fork() == 0){
    close(p[1]);
    stage(p[0]);
  }
  close(p[0]);
  for(int i = 2; i <= 35; i++)
    write(p[1], &i, sizeof(i));
  close(p[1]);
  wait(0);
  exit(0);
}
