#define _GNU_SOURCE
#include <linux/perf_event.h>
#include <linux/hw_breakpoint.h>
#include <sys/syscall.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <signal.h>
#include <ucontext.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
volatile int arr[8];
static volatile long hits; static volatile uintptr_t lastip;
static void h(int sig, siginfo_t* si, void* uc) { hits++; lastip = ((ucontext_t*)uc)->uc_mcontext.gregs[REG_RIP]; }
__attribute__((noinline)) int reader(void) { return arr[2]; }
int main(){
  struct sigaction sa; memset(&sa,0,sizeof sa); sa.sa_sigaction=h; sa.sa_flags=SA_SIGINFO; sigaction(SIGTRAP,&sa,0);
  struct perf_event_attr a; memset(&a,0,sizeof a);
  a.type=PERF_TYPE_BREAKPOINT; a.size=sizeof a; a.bp_type=HW_BREAKPOINT_RW; a.bp_addr=(uintptr_t)&arr[2]; a.bp_len=HW_BREAKPOINT_LEN_4;
  a.sample_period=1; a.sigtrap=1; a.remove_on_exec=1; a.exclude_kernel=1; a.exclude_hv=1; a.disabled=1;
  int fd=syscall(__NR_perf_event_open,&a,0,-1,-1,PERF_FLAG_FD_CLOEXEC);
  if(fd<0){perror("open");return 1;}
  ioctl(fd, PERF_EVENT_IOC_ENABLE, 0);
  int x = reader();
  printf("hits %ld ip %lx reader %p\n", hits, (long)lastip, (void*)reader);
  struct timespec t0,t1; clock_gettime(CLOCK_MONOTONIC,&t0);
  for(int i=0;i<100000;i++) x+=reader();
  clock_gettime(CLOCK_MONOTONIC,&t1);
  printf("hits %ld, %.2f us/trap\n", hits, ((t1.tv_sec-t0.tv_sec)*1e9+(t1.tv_nsec-t0.tv_nsec))/1e3/100000);
  ioctl(fd, PERF_EVENT_IOC_DISABLE, 0);
  clock_gettime(CLOCK_MONOTONIC,&t0);
  for(int i=0;i<1000;i++){ ioctl(fd, PERF_EVENT_IOC_ENABLE, 0); ioctl(fd, PERF_EVENT_IOC_DISABLE, 0);}
  clock_gettime(CLOCK_MONOTONIC,&t1);
  printf("enable+disable %.2f us\n", ((t1.tv_sec-t0.tv_sec)*1e9+(t1.tv_nsec-t0.tv_nsec))/1e3/1000);
  return x&0;
}
