#include "kernel/types.h"
#include "user/user.h"
static struct pinfo info[64];
int
main(void)
{
  
  int children[3];
  int count;
  int i, j;
  int found;
  int fd[2];
  char token;

  printf("Starting getprocs test...\n");
   if(pipe(fd) < 0) {
  printf("pipe failed\n");
  exit(1);
}
  // Cpause(2);reate three child processes.
  for(i = 0; i < 3; i++) {
    children[i] = fork();

    if(children[i] < 0) {
      printf("fork failed\n");
      exit(1);
    }

    if(children[i] == 0) {
  close(fd[1]);
  read(fd[0], &token, 1);
  close(fd[0]);
  exit(0);
     }
  }

  // Parent closes the read end of the pipe.
close(fd[0]);
pause(2);

  // Test getprocs with max = 64.
  count = getprocs(info, 64);
  printf("getprocs(max=64): %d processes\n", count);

  if(count < 0)
    printf("ERROR: getprocs failed\n");

  // Check child PID and PPID.
  for(i = 0; i < 3; i++) {
    found = 0;

    for(j = 0; j < count; j++) {
      if(info[j].pid == children[i]) {
        found = 1;
        printf("Child PID=%d PPID=%d STATE=%d\n",
       info[j].pid, info[j].ppid, info[j].state);

       if(info[j].state == 2)
       printf("SLEEPING test: PASS\n");
       else
       printf("SLEEPING test: FAIL\n");

        if(info[j].ppid == getpid())
          printf("PPID test: PASS\n");
        else
          printf("PPID test: FAIL\n");
      }
    }

    if(!found)
      printf("Child PID=%d not found\n", children[i]);
  }

  // Test max = 1.
  count = getprocs(info, 1);
  printf("getprocs(max=1): %d processes\n", count);

  // Test invalid max.
  count = getprocs(info, -1);
  printf("getprocs(max=-1): %d (expected -1)\n", count);

  // Wake up children and collect them.
write(fd[1], "abc", 3);
close(fd[1]);

  for(i = 0; i < 3; i++) {
    wait(0);
  }

  printf("getprocs test completed.\n");
  exit(0);
}
