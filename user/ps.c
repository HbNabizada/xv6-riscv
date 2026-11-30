#include "kernel/types.h"
#include "user/user.h"

char*
state_name(int state)
{
  switch(state) {
  case 0:
    return "UNUSED";
  case 1:
    return "USED";
  case 2:
    return "SLEEPING";
  case 3:
    return "RUNNABLE";
  case 4:
    return "RUNNING";
  case 5:
    return "ZOMBIE";
  default:
    return "UNKNOWN";
  }
}

int
main(void)
{
  struct pinfo info[64];
  int count;
  int i;

  count = getprocs(info, 64);

  if(count < 0) {
    printf("ps: getprocs failed\n");
    exit(1);
  }

  printf("PID\tPPID\tSTATE\tSIZE\tNAME\n");

  for(i = 0; i < count; i++) {
    printf("%d\t%d\t%s\t%d\t%s\n",
           info[i].pid,
           info[i].ppid,
           state_name(info[i].state),
           (int)info[i].sz,
           info[i].name);
  }

  exit(0);
}
