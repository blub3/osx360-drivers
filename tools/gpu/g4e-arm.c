/* Administrator helper. Arm one live scanout attempt for the current WindowServer PID. */
#include "XenosGPUProtocol.h"
#include <IOKit/IOKitLib.h>
#include <mach/mach.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
  char *end;
  unsigned long pid;
  io_service_t service;
  io_connect_t client;
  kern_return_t result;
  if (argc != 2 || argv[1][0] < '1' || argv[1][0] > '9') {
    fprintf(stderr, "usage: g4e-arm WINDOWSERVER_PID\n");
    return 2;
  }
  errno = 0;
  pid = strtoul(argv[1], &end, 10);
  if (errno || *end || pid > 0x7ffffffful) return 2;
  service = IOServiceGetMatchingService(kIOMasterPortDefault, IOServiceMatching("XenosGPU"));
  if (!service) { fprintf(stderr, "XenosGPU is not loaded\n"); return 1; }
  result = IOServiceOpen(service, mach_task_self(), kXenosGPUClientType, &client);
  IOObjectRelease(service);
  if (result == KERN_SUCCESS) {
    result = IOConnectMethodScalarIScalarO(client, kXenosGPUScanoutTest, 2, 0, kXenosGPUScanoutArmLive, (unsigned)pid);
    IOServiceClose(client);
  }
  if (result != KERN_SUCCESS) {
    fprintf(stderr, "g4e-arm: PID %lu refused: 0x%08x\n", pid, result);
    return 1;
  }
  printf("g4e-arm: WindowServer PID %lu armed\n", pid);
  return 0;
}
