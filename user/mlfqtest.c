#include "kernel/types.h"
#include "user/user.h"

#define SJF_CHILDREN 3
#define SJF_WAIT_TICKS 805
#define SJF_RUN_TICKS 120

#define AGING_CHILDREN 8
#define AGING_WAIT_TICKS 1650
#define AGING_RUN_TICKS 1700

static struct pinfo info[64];

static void
show_processes(char *label)
{
  int count = getprocs(info, 64);

  printf("\nmlfqtest: %s\n", label);
  if (count < 0) {
    printf("mlfqtest: getprocs failed\n");
    return;
  }

  printf("PID\tPPID\tSTATE\tQUEUE\tWAIT\tBURST\tCONF\n");
  for (int i = 0; i < count; i++) {
    printf("%d\t%d\t%d\t%d\t%d\t%d\t%d\n",
           info[i].pid, info[i].ppid, info[i].state,
           info[i].queue_level, (int)info[i].waiting_time,
           info[i].burst_time, info[i].confidence);
  }
}

static void
burn_ticks(int ticks)
{
  uint start = uptime();
  while (uptime() - start < (uint)ticks) {
    // CPU-bound work: deliberately do not sleep or yield.
  }
}

// Let each child set its scheduler metadata and block on a shared pipe.
// The parent releases all children together, so their burst estimates are
// already installed before the scheduler chooses among them.
static int
make_gate(void)
{
  int fd[2];
  if (pipe(fd) < 0)
    return -1;
  return fd[0] | (fd[1] << 16);
}

static void
release_gate(int gate, int count)
{
  int readfd = gate & 0xffff;
  int writefd = (gate >> 16) & 0xffff;
  char token = 'x';

  close(readfd);
  for (int i = 0; i < count; i++) {
    if (write(writefd, &token, 1) != 1)
      printf("mlfqtest: gate write failed\n");
  }
  close(writefd);
}

static void
wait_at_gate(int gate, int burst, int confidence)
{
  int readfd = gate & 0xffff;
  int writefd = (gate >> 16) & 0xffff;
  char token;

  close(writefd);
  if (setburst(burst, confidence) < 0) {
    printf("mlfqtest: setburst failed\n");
    exit(1);
  }
  if (read(readfd, &token, 1) != 1) {
    printf("mlfqtest: gate read failed\n");
    exit(1);
  }
  close(readfd);
}

static void
run_sjf_test(void)
{
  int bursts[SJF_CHILDREN] = {10, 2, 5};
  int gate = make_gate();
  int created = 0;

  printf("\nmlfqtest: SJF phase; burst estimates are 10, 2, 5\n");
  if (gate < 0) {
    printf("mlfqtest: pipe failed\n");
    return;
  }

  for (int i = 0; i < SJF_CHILDREN; i++) {
    int pid = fork();
    if (pid < 0)
      break;
    if (pid == 0) {
      wait_at_gate(gate, bursts[i], 100);
      printf("mlfqtest: SJF worker started, burst=%d\n", bursts[i]);
      burn_ticks(SJF_RUN_TICKS);
      exit(0);
    }
    created++;
    // Give the child time to set its burst and block at the gate.
    pause(1);
  }

  release_gate(gate, created);
  burn_ticks(SJF_WAIT_TICKS);
  show_processes("SJF candidates after the 800-tick aging threshold");

  for (int i = 0; i < created; i++)
    wait(0);

  printf("mlfqtest: SJF phase completed\n");
}

static void
run_aging_test(void)
{
  int gate = make_gate();
  int created = 0;

  printf("\nmlfqtest: aging phase; %d CPU-bound children\n",
         AGING_CHILDREN);
  if (gate < 0) {
    printf("mlfqtest: pipe failed\n");
    return;
  }

  for (int i = 0; i < AGING_CHILDREN; i++) {
    int pid = fork();
    if (pid < 0)
      break;
    if (pid == 0) {
      wait_at_gate(gate, 2 + (i % 5), 50 + (i % 2) * 10);
      burn_ticks(AGING_RUN_TICKS);
      exit(0);
    }
    created++;
    pause(1);
  }

  release_gate(gate, created);

  // On CPUS=1 all workers wait; on CPUS=3 at least five wait.
  // They should pass queue 3 -> queue 2 -> queue 1 after two 800-tick
  // RUNNABLE waiting intervals.
  burn_ticks(AGING_WAIT_TICKS);
  show_processes("after two possible 800-tick aging promotions");

  for (int i = 0; i < created; i++)
    wait(0);

  printf("mlfqtest: aging phase completed\n");
}

int
main(void)
{
  printf("mlfqtest: new processes should initially enter queue 3\n");
  show_processes("initial process queues");

  run_sjf_test();
  run_aging_test();

  printf("\nmlfqtest: all scheduler tests completed\n");
  exit(0);
}
