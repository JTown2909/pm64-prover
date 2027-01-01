#include <linux/perf_event.h>
#include <linux/hw_breakpoint.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
volatile short arr[8];
int main(){
  struct perf_event_attr a; memset(&a,0,sizeof a);
  a.type=PERF_TYPE_BREAKPOINT; a.size=sizeof a; a.bp_type=HW_BREAKPOINT_RW; a.bp_addr=(uintptr_t)&arr[2]; a.bp_len=HW_BREAKPOINT_LEN_2;
  a.exclude_kernel=1; a.exclude_hv=1;
  int fd=syscall(__NR_perf_event_open,&a,0,-1,-1,0);
  if(fd<0){perror("perf_event_open");return 1;}
  long long c; read(fd,&c,8); printf("c0=%lld\n",c);
  short x=arr[1]; read(fd,&c,8); printf("after read other=%lld\n",c);
  x=arr[2]; read(fd,&c,8); printf("after read watched=%lld\n",c);
  for(int i=0;i<1000000;i++){ x+=arr[2]; } read(fd,&c,8); printf("after 1M=%lld\n",c);
  return x&0;
}
