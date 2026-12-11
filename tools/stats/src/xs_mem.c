/*
 * XenonStats: the memory source.
 *
 * The four kinds of pages (wired, active, inactive, free) from HOST_VM_INFO,
 * in MB; the total from hw.memsize. One Mach call per sample, no allocation.
 * "In use" is wired + active: the system takes inactive pages back when it
 * needs them. See DESIGN.md, 2.
 */

#include <stdint.h>
#include <string.h>
#include <sys/types.h>
#include <sys/sysctl.h>

#include "xs_sources.h"

static unsigned int xs_pages_to_mb(const xs_mem *m, natural_t pages) {
  // Rounded, as top rounds. Below 2^32 KB here (a 4 TB machine), so this stays in 32 bits.
  return (unsigned int) (((pages * m->page_kb) + 512u) >> 10);
}

int xs_mem_open(xs_mem *m) {
  vm_size_t page = 0;
  uint64_t  memsize = 0;
  size_t    length = sizeof(memsize);

  memset(m, 0, sizeof(*m));
  m->host   = mach_host_self();
  m->status = XS_WARMING;

  if ((host_page_size(m->host, &page) != KERN_SUCCESS) || (page < 1024)) {
    page = 4096;
  }
  m->page_kb = (unsigned int) (page >> 10);

  if ((sysctlbyname("hw.memsize", &memsize, &length, NULL, 0) == 0) && (length == sizeof(memsize))) {
    m->total_mb = (unsigned int) (memsize >> 20);
  }
  return 0;
}

xs_status xs_mem_sample(xs_mem *m) {
  vm_statistics_data_t    vm;
  mach_msg_type_number_t  count = HOST_VM_INFO_COUNT;
  kern_return_t           kr;

  kr = host_statistics(m->host, HOST_VM_INFO, (host_info_t) &vm, &count);
  if (kr != KERN_SUCCESS) {
    m->status = XS_FAILED;
    m->error  = kr;
    return m->status;
  }

  m->wired_mb    = xs_pages_to_mb(m, vm.wire_count);
  m->active_mb   = xs_pages_to_mb(m, vm.active_count);
  m->inactive_mb = xs_pages_to_mb(m, vm.inactive_count);
  m->free_mb     = xs_pages_to_mb(m, vm.free_count);
  m->used_mb     = xs_pages_to_mb(m, vm.wire_count + vm.active_count);
  if (m->total_mb == 0) {
    m->total_mb = xs_pages_to_mb(m, vm.wire_count + vm.active_count + vm.inactive_count + vm.free_count);
  }
  m->status = XS_OK;
  m->error  = 0;
  return m->status;
}

void xs_mem_close(xs_mem *m) {
  if (m->host != MACH_PORT_NULL) {
    mach_port_deallocate(mach_task_self(), m->host);
    m->host = MACH_PORT_NULL;
  }
}
