/*
 * xenos_backend_tiger.h
 * libxenos: the XenosGPU backend for xenos_context.h (Tiger only; GPU plan step 2.1).
 */

#ifndef xenos_backend_tiger_h
#define xenos_backend_tiger_h

#include "xenos_client.h"
#include "xenos_context.h"

#ifdef __cplusplus
extern "C" {
#endif

/* client stays open for the life of every context that uses the backend. */
void xenos_backend_tiger(XenosBackend *backend, XenosClient *client);
XenosResult xenos_result_from_kernel(kern_return_t kr);

#ifdef __cplusplus
}
#endif

#endif
