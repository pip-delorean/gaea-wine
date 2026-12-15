/*
 * Unix half of the Wine HIP forwarding shims. Receives argument blocks from
 * hip_shim_pe.c through WINE_UNIX_CALL and forwards each call to the host
 * ROCm HIP runtime (libamdhip64.so).
 */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hip_shim.h"

typedef int32_t NTSTATUS;

/**
 * Three-dimensional grid or block dimension matching HIP's dim3 layout.
 */
typedef struct {
    unsigned int x;
    unsigned int y;
    unsigned int z;
} hip_shim_dim3;

/**
 * HIP stream callback using the Unix System V calling convention.
 */
typedef void (*hip_shim_stream_callback_t)(void *stream, int status, void *user_data);

/* Native ROCm HIP runtime entry points, using the Linux System V ABI. */
extern int hipDeviceCanAccessPeer(int *can_access_peer, int device_id, int peer_device_id);
extern int hipDeviceEnablePeerAccess(int peer_device_id, unsigned int flags);
extern int hipDeviceGetStreamPriorityRange(int *least_priority, int *greatest_priority);
extern int hipDriverGetVersion(int *driver_version);
extern int hipEventCreate(void **event);
extern int hipEventDestroy(void *event);
extern int hipEventElapsedTime(float *ms, void *start, void *stop);
extern int hipEventQuery(void *event);
extern int hipEventRecord(void *event, void *stream);
extern int hipEventSynchronize(void *event);
extern int hipFree(void *ptr);
extern int hipGetDevice(int *device_id);
extern int hipGetDeviceCount(int *count);
extern int hipGetDevicePropertiesR0600(void *prop, int device_id);
extern int hipHostFree(void *ptr);
extern int hipHostMalloc(void **ptr, size_t size, unsigned int flags);
extern int hipLaunchKernel(const void *function_address, hip_shim_dim3 num_blocks,
                           hip_shim_dim3 block_dims, void **args, size_t shared_mem_bytes,
                           void *stream);
extern int hipMalloc(void **ptr, size_t size);
extern int hipMallocManaged(void **ptr, size_t size, unsigned int flags);
extern int hipMemAdvise(const void *dev_ptr, size_t count, int advice, int device_id);
extern int hipMemGetInfo(size_t *free_bytes, size_t *total_bytes);
extern int hipMemPrefetchAsync(const void *dev_ptr, size_t count, int device_id, void *stream);
extern int hipMemcpy2DAsync(void *dst, size_t dpitch, const void *src, size_t spitch, size_t width,
                            size_t height, int kind, void *stream);
extern int hipMemcpy3DAsync(const void *copy_params, void *stream);
extern int hipMemcpyAsync(void *dst, const void *src, size_t size_bytes, int kind, void *stream);
extern int hipMemsetAsync(void *dst, int value, size_t size_bytes, void *stream);
extern int hipModuleGetFunction(void **function, void *module, const char *name);
extern int hipModuleLaunchKernel(void *function, unsigned int grid_x, unsigned int grid_y,
                                 unsigned int grid_z, unsigned int block_x, unsigned int block_y,
                                 unsigned int block_z, unsigned int shared_mem_bytes, void *stream,
                                 void **kernel_params, void **extra);
extern int hipModuleLoadData(void **module, const void *image);
extern int hipModuleUnload(void *module);
extern int hipPointerGetAttributes(void *attributes, const void *ptr);
extern int hipSetDevice(int device_id);
extern int hipStreamAddCallback(void *stream, hip_shim_stream_callback_t callback, void *user_data,
                                unsigned int flags);
extern int hipStreamCreateWithFlags(void **stream, unsigned int flags);
extern int hipStreamCreateWithPriority(void **stream, unsigned int flags, int priority);
extern int hipStreamDestroy(void *stream);
extern int hipStreamQuery(void *stream);
extern int hipStreamSynchronize(void *stream);
extern int hipStreamWaitEvent(void *stream, void *event, unsigned int flags);
extern int __hipPopCallConfiguration(hip_shim_dim3 *grid_dim, hip_shim_dim3 *block_dim,
                                     size_t *shared_mem, void **stream);
extern int __hipPushCallConfiguration(hip_shim_dim3 grid_dim, hip_shim_dim3 block_dim,
                                      size_t shared_mem, void *stream);
extern void **__hipRegisterFatBinary(const void *data);
extern void __hipRegisterFunction(void **modules, const void *host_function,
                                  char *device_function, const char *device_name,
                                  unsigned int thread_limit, void *tid, void *bid,
                                  void *block_dim, void *grid_dim, int *w_size);
extern void __hipUnregisterFatBinary(void **modules);

/**
 * Return whether GAEA_HIP_SHIM_DEBUG is set, caching the answer.
 *
 * @return Non-zero when debug logging is enabled.
 */
static int shim_debug_enabled(void)
{
    static int cached = -1;

    if (cached < 0)
        cached = getenv("GAEA_HIP_SHIM_DEBUG") != NULL ? 1 : 0;
    return cached;
}

/**
 * Closure carrying a Windows stream callback and its user data.
 */
struct shim_callback_closure {
    void *pe_callback;
    void *pe_user_data;
};

/**
 * Windows x64 ABI callback type passed through the Unix side.
 */
typedef void(__attribute__((ms_abi)) *shim_ms_callback_t)(void *stream, int status,
                                                          void *user_data);

/**
 * Trampoline that invokes a Windows stream callback from ROCm's SysV thread.
 *
 * @param stream HIP stream passed by the runtime.
 * @param status Callback status code.
 * @param closure_ptr Closure allocated in shim_op_stream_add_callback.
 */
static void shim_sysv_callback(void *stream, int status, void *closure_ptr)
{
    struct shim_callback_closure *closure = closure_ptr;
    shim_ms_callback_t callback = (shim_ms_callback_t)closure->pe_callback;
    void *user_data = closure->pe_user_data;

    callback(stream, status, user_data);
    free(closure);
}

static NTSTATUS shim_op_register_fatbinary(struct hip_shim_call *call)
{
    const void *data = (const void *)(uintptr_t)call->a[0];

    call->ret = (int64_t)(uintptr_t)__hipRegisterFatBinary(data);
    return 0;
}

static NTSTATUS shim_op_register_function(struct hip_shim_call *call)
{
    void **modules = (void **)(uintptr_t)call->a[0];
    const void *host_function = (const void *)(uintptr_t)call->a[1];
    char *device_function = (char *)(uintptr_t)call->a[2];
    const char *device_name = (const char *)(uintptr_t)call->a[3];
    unsigned int thread_limit = (unsigned int)call->a[4];
    void *tid = (void *)(uintptr_t)call->a[5];
    void *bid = (void *)(uintptr_t)call->a[6];
    void *block_dim = (void *)(uintptr_t)call->a[7];
    void *grid_dim = (void *)(uintptr_t)call->a[8];
    int *w_size = (int *)(uintptr_t)call->a[9];

    __hipRegisterFunction(modules, host_function, device_function, device_name, thread_limit, tid,
                          bid, block_dim, grid_dim, w_size);
    call->ret = 0;
    return 0;
}

static NTSTATUS shim_op_unregister_fatbinary(struct hip_shim_call *call)
{
    void **modules = (void **)(uintptr_t)call->a[0];

    __hipUnregisterFatBinary(modules);
    call->ret = 0;
    return 0;
}

static NTSTATUS shim_op_push_call_configuration(struct hip_shim_call *call)
{
    hip_shim_dim3 grid_dim = {(unsigned int)call->a[0], (unsigned int)call->a[1],
                              (unsigned int)call->a[2]};
    hip_shim_dim3 block_dim = {(unsigned int)call->a[3], (unsigned int)call->a[4],
                               (unsigned int)call->a[5]};
    size_t shared_mem = (size_t)call->a[6];
    void *stream = (void *)(uintptr_t)call->a[7];

    call->ret = __hipPushCallConfiguration(grid_dim, block_dim, shared_mem, stream);
    return 0;
}

static NTSTATUS shim_op_pop_call_configuration(struct hip_shim_call *call)
{
    hip_shim_dim3 *grid_dim = (hip_shim_dim3 *)(uintptr_t)call->a[0];
    hip_shim_dim3 *block_dim = (hip_shim_dim3 *)(uintptr_t)call->a[1];
    size_t *shared_mem = (size_t *)(uintptr_t)call->a[2];
    void **stream = (void **)(uintptr_t)call->a[3];

    call->ret = __hipPopCallConfiguration(grid_dim, block_dim, shared_mem, stream);
    return 0;
}

static NTSTATUS shim_op_launch_kernel(struct hip_shim_call *call)
{
    const void *function_address = (const void *)(uintptr_t)call->a[0];
    hip_shim_dim3 num_blocks = {(unsigned int)call->a[1], (unsigned int)call->a[2],
                                (unsigned int)call->a[3]};
    hip_shim_dim3 block_dims = {(unsigned int)call->a[4], (unsigned int)call->a[5],
                                (unsigned int)call->a[6]};
    void **args = (void **)(uintptr_t)call->a[7];
    size_t shared_mem_bytes = (size_t)call->a[8];
    void *stream = (void *)(uintptr_t)call->a[9];

    call->ret = hipLaunchKernel(function_address, num_blocks, block_dims, args, shared_mem_bytes,
                                stream);
    return 0;
}

static NTSTATUS shim_op_device_can_access_peer(struct hip_shim_call *call)
{
    call->ret = hipDeviceCanAccessPeer((int *)(uintptr_t)call->a[0], (int)call->a[1],
                                       (int)call->a[2]);
    return 0;
}

static NTSTATUS shim_op_device_enable_peer_access(struct hip_shim_call *call)
{
    call->ret = hipDeviceEnablePeerAccess((int)call->a[0], (unsigned int)call->a[1]);
    return 0;
}

static NTSTATUS shim_op_device_get_stream_priority_range(struct hip_shim_call *call)
{
    call->ret = hipDeviceGetStreamPriorityRange((int *)(uintptr_t)call->a[0],
                                                (int *)(uintptr_t)call->a[1]);
    return 0;
}

static NTSTATUS shim_op_driver_get_version(struct hip_shim_call *call)
{
    call->ret = hipDriverGetVersion((int *)(uintptr_t)call->a[0]);
    return 0;
}

static NTSTATUS shim_op_event_create(struct hip_shim_call *call)
{
    call->ret = hipEventCreate((void **)(uintptr_t)call->a[0]);
    return 0;
}

static NTSTATUS shim_op_event_destroy(struct hip_shim_call *call)
{
    call->ret = hipEventDestroy((void *)(uintptr_t)call->a[0]);
    return 0;
}

static NTSTATUS shim_op_event_elapsed_time(struct hip_shim_call *call)
{
    call->ret = hipEventElapsedTime((float *)(uintptr_t)call->a[0], (void *)(uintptr_t)call->a[1],
                                    (void *)(uintptr_t)call->a[2]);
    return 0;
}

static NTSTATUS shim_op_event_query(struct hip_shim_call *call)
{
    call->ret = hipEventQuery((void *)(uintptr_t)call->a[0]);
    return 0;
}

static NTSTATUS shim_op_event_record(struct hip_shim_call *call)
{
    call->ret = hipEventRecord((void *)(uintptr_t)call->a[0], (void *)(uintptr_t)call->a[1]);
    return 0;
}

static NTSTATUS shim_op_event_synchronize(struct hip_shim_call *call)
{
    call->ret = hipEventSynchronize((void *)(uintptr_t)call->a[0]);
    return 0;
}

static NTSTATUS shim_op_free(struct hip_shim_call *call)
{
    call->ret = hipFree((void *)(uintptr_t)call->a[0]);
    return 0;
}

static NTSTATUS shim_op_get_device(struct hip_shim_call *call)
{
    call->ret = hipGetDevice((int *)(uintptr_t)call->a[0]);
    return 0;
}

static NTSTATUS shim_op_get_device_count(struct hip_shim_call *call)
{
    call->ret = hipGetDeviceCount((int *)(uintptr_t)call->a[0]);
    return 0;
}

static NTSTATUS shim_op_get_device_properties_r0600(struct hip_shim_call *call)
{
    call->ret = hipGetDevicePropertiesR0600((void *)(uintptr_t)call->a[0], (int)call->a[1]);
    return 0;
}

static NTSTATUS shim_op_host_free(struct hip_shim_call *call)
{
    call->ret = hipHostFree((void *)(uintptr_t)call->a[0]);
    return 0;
}

static NTSTATUS shim_op_host_malloc(struct hip_shim_call *call)
{
    call->ret = hipHostMalloc((void **)(uintptr_t)call->a[0], (size_t)call->a[1],
                              (unsigned int)call->a[2]);
    return 0;
}

static NTSTATUS shim_op_malloc(struct hip_shim_call *call)
{
    call->ret = hipMalloc((void **)(uintptr_t)call->a[0], (size_t)call->a[1]);
    return 0;
}

static NTSTATUS shim_op_malloc_managed(struct hip_shim_call *call)
{
    call->ret = hipMallocManaged((void **)(uintptr_t)call->a[0], (size_t)call->a[1],
                                 (unsigned int)call->a[2]);
    return 0;
}

static NTSTATUS shim_op_mem_advise(struct hip_shim_call *call)
{
    call->ret = hipMemAdvise((const void *)(uintptr_t)call->a[0], (size_t)call->a[1],
                             (int)call->a[2], (int)call->a[3]);
    return 0;
}

static NTSTATUS shim_op_mem_get_info(struct hip_shim_call *call)
{
    call->ret = hipMemGetInfo((size_t *)(uintptr_t)call->a[0], (size_t *)(uintptr_t)call->a[1]);
    return 0;
}

static NTSTATUS shim_op_mem_prefetch_async(struct hip_shim_call *call)
{
    call->ret = hipMemPrefetchAsync((const void *)(uintptr_t)call->a[0], (size_t)call->a[1],
                                    (int)call->a[2], (void *)(uintptr_t)call->a[3]);
    return 0;
}

static NTSTATUS shim_op_memcpy_2d_async(struct hip_shim_call *call)
{
    call->ret = hipMemcpy2DAsync((void *)(uintptr_t)call->a[0], (size_t)call->a[1],
                                 (const void *)(uintptr_t)call->a[2], (size_t)call->a[3],
                                 (size_t)call->a[4], (size_t)call->a[5], (int)call->a[6],
                                 (void *)(uintptr_t)call->a[7]);
    return 0;
}

static NTSTATUS shim_op_memcpy_3d_async(struct hip_shim_call *call)
{
    call->ret = hipMemcpy3DAsync((const void *)(uintptr_t)call->a[0],
                                 (void *)(uintptr_t)call->a[1]);
    return 0;
}

static NTSTATUS shim_op_memcpy_async(struct hip_shim_call *call)
{
    call->ret = hipMemcpyAsync((void *)(uintptr_t)call->a[0], (const void *)(uintptr_t)call->a[1],
                               (size_t)call->a[2], (int)call->a[3],
                               (void *)(uintptr_t)call->a[4]);
    return 0;
}

static NTSTATUS shim_op_memset_async(struct hip_shim_call *call)
{
    call->ret = hipMemsetAsync((void *)(uintptr_t)call->a[0], (int)call->a[1], (size_t)call->a[2],
                               (void *)(uintptr_t)call->a[3]);
    return 0;
}

static NTSTATUS shim_op_module_get_function(struct hip_shim_call *call)
{
    call->ret = hipModuleGetFunction((void **)(uintptr_t)call->a[0],
                                     (void *)(uintptr_t)call->a[1],
                                     (const char *)(uintptr_t)call->a[2]);
    return 0;
}

static NTSTATUS shim_op_module_launch_kernel(struct hip_shim_call *call)
{
    call->ret = hipModuleLaunchKernel(
        (void *)(uintptr_t)call->a[0], (unsigned int)call->a[1], (unsigned int)call->a[2],
        (unsigned int)call->a[3], (unsigned int)call->a[4], (unsigned int)call->a[5],
        (unsigned int)call->a[6], (unsigned int)call->a[7], (void *)(uintptr_t)call->a[8],
        (void **)(uintptr_t)call->a[9], (void **)(uintptr_t)call->a[10]);
    return 0;
}

static NTSTATUS shim_op_module_load_data(struct hip_shim_call *call)
{
    call->ret = hipModuleLoadData((void **)(uintptr_t)call->a[0],
                                  (const void *)(uintptr_t)call->a[1]);
    return 0;
}

static NTSTATUS shim_op_module_unload(struct hip_shim_call *call)
{
    call->ret = hipModuleUnload((void *)(uintptr_t)call->a[0]);
    return 0;
}

static NTSTATUS shim_op_pointer_get_attributes(struct hip_shim_call *call)
{
    call->ret = hipPointerGetAttributes((void *)(uintptr_t)call->a[0],
                                        (const void *)(uintptr_t)call->a[1]);
    return 0;
}

static NTSTATUS shim_op_set_device(struct hip_shim_call *call)
{
    call->ret = hipSetDevice((int)call->a[0]);
    return 0;
}

static NTSTATUS shim_op_stream_add_callback(struct hip_shim_call *call)
{
    void *stream = (void *)(uintptr_t)call->a[0];
    void *pe_callback = (void *)(uintptr_t)call->a[1];
    void *pe_user_data = (void *)(uintptr_t)call->a[2];
    unsigned int flags = (unsigned int)call->a[3];
    struct shim_callback_closure *closure;

    closure = malloc(sizeof(*closure));
    if (!closure) {
        call->ret = 1;
        return 0;
    }
    closure->pe_callback = pe_callback;
    closure->pe_user_data = pe_user_data;

    call->ret = hipStreamAddCallback(stream, shim_sysv_callback, closure, flags);
    if (call->ret != 0) {
        free(closure);
    } else if (shim_debug_enabled()) {
        fprintf(stderr, "[hip-shim] hipStreamAddCallback registered trampoline %p for %p\n",
                (void *)shim_sysv_callback, pe_callback);
    }
    return 0;
}

static NTSTATUS shim_op_stream_create_with_flags(struct hip_shim_call *call)
{
    call->ret = hipStreamCreateWithFlags((void **)(uintptr_t)call->a[0],
                                         (unsigned int)call->a[1]);
    return 0;
}

static NTSTATUS shim_op_stream_create_with_priority(struct hip_shim_call *call)
{
    call->ret = hipStreamCreateWithPriority((void **)(uintptr_t)call->a[0],
                                            (unsigned int)call->a[1], (int)call->a[2]);
    return 0;
}

static NTSTATUS shim_op_stream_destroy(struct hip_shim_call *call)
{
    call->ret = hipStreamDestroy((void *)(uintptr_t)call->a[0]);
    return 0;
}

static NTSTATUS shim_op_stream_query(struct hip_shim_call *call)
{
    call->ret = hipStreamQuery((void *)(uintptr_t)call->a[0]);
    return 0;
}

static NTSTATUS shim_op_stream_synchronize(struct hip_shim_call *call)
{
    call->ret = hipStreamSynchronize((void *)(uintptr_t)call->a[0]);
    return 0;
}

static NTSTATUS shim_op_stream_wait_event(struct hip_shim_call *call)
{
    call->ret = hipStreamWaitEvent((void *)(uintptr_t)call->a[0], (void *)(uintptr_t)call->a[1],
                                   (unsigned int)call->a[2]);
    return 0;
}

/**
 * Dispatch table entry for one forwarded HIP operation.
 */
typedef NTSTATUS (*shim_entry_t)(struct hip_shim_call *);

/**
 * Table of Unix call handlers indexed by enum hip_shim_opcode.
 */
const shim_entry_t __wine_unix_call_funcs[HIP_SHIM_OP_COUNT] = {
    [HIP_SHIM_OP_REGISTER_FATBINARY] = shim_op_register_fatbinary,
    [HIP_SHIM_OP_REGISTER_FUNCTION] = shim_op_register_function,
    [HIP_SHIM_OP_UNREGISTER_FATBINARY] = shim_op_unregister_fatbinary,
    [HIP_SHIM_OP_PUSH_CALL_CONFIGURATION] = shim_op_push_call_configuration,
    [HIP_SHIM_OP_POP_CALL_CONFIGURATION] = shim_op_pop_call_configuration,
    [HIP_SHIM_OP_LAUNCH_KERNEL] = shim_op_launch_kernel,
    [HIP_SHIM_OP_DEVICE_CAN_ACCESS_PEER] = shim_op_device_can_access_peer,
    [HIP_SHIM_OP_DEVICE_ENABLE_PEER_ACCESS] = shim_op_device_enable_peer_access,
    [HIP_SHIM_OP_DRIVER_GET_VERSION] = shim_op_driver_get_version,
    [HIP_SHIM_OP_EVENT_CREATE] = shim_op_event_create,
    [HIP_SHIM_OP_EVENT_DESTROY] = shim_op_event_destroy,
    [HIP_SHIM_OP_EVENT_ELAPSED_TIME] = shim_op_event_elapsed_time,
    [HIP_SHIM_OP_EVENT_QUERY] = shim_op_event_query,
    [HIP_SHIM_OP_EVENT_RECORD] = shim_op_event_record,
    [HIP_SHIM_OP_EVENT_SYNCHRONIZE] = shim_op_event_synchronize,
    [HIP_SHIM_OP_FREE] = shim_op_free,
    [HIP_SHIM_OP_GET_DEVICE] = shim_op_get_device,
    [HIP_SHIM_OP_GET_DEVICE_COUNT] = shim_op_get_device_count,
    [HIP_SHIM_OP_GET_DEVICE_PROPERTIES_R0600] = shim_op_get_device_properties_r0600,
    [HIP_SHIM_OP_HOST_FREE] = shim_op_host_free,
    [HIP_SHIM_OP_HOST_MALLOC] = shim_op_host_malloc,
    [HIP_SHIM_OP_MALLOC] = shim_op_malloc,
    [HIP_SHIM_OP_MALLOC_MANAGED] = shim_op_malloc_managed,
    [HIP_SHIM_OP_MEM_ADVISE] = shim_op_mem_advise,
    [HIP_SHIM_OP_MEM_PREFETCH_ASYNC] = shim_op_mem_prefetch_async,
    [HIP_SHIM_OP_MEMCPY_2D_ASYNC] = shim_op_memcpy_2d_async,
    [HIP_SHIM_OP_MEMCPY_3D_ASYNC] = shim_op_memcpy_3d_async,
    [HIP_SHIM_OP_MEMCPY_ASYNC] = shim_op_memcpy_async,
    [HIP_SHIM_OP_MEMSET_ASYNC] = shim_op_memset_async,
    [HIP_SHIM_OP_MODULE_GET_FUNCTION] = shim_op_module_get_function,
    [HIP_SHIM_OP_MODULE_LAUNCH_KERNEL] = shim_op_module_launch_kernel,
    [HIP_SHIM_OP_MODULE_LOAD_DATA] = shim_op_module_load_data,
    [HIP_SHIM_OP_MODULE_UNLOAD] = shim_op_module_unload,
    [HIP_SHIM_OP_POINTER_GET_ATTRIBUTES] = shim_op_pointer_get_attributes,
    [HIP_SHIM_OP_SET_DEVICE] = shim_op_set_device,
    [HIP_SHIM_OP_STREAM_ADD_CALLBACK] = shim_op_stream_add_callback,
    [HIP_SHIM_OP_STREAM_CREATE_WITH_FLAGS] = shim_op_stream_create_with_flags,
    [HIP_SHIM_OP_STREAM_CREATE_WITH_PRIORITY] = shim_op_stream_create_with_priority,
    [HIP_SHIM_OP_STREAM_DESTROY] = shim_op_stream_destroy,
    [HIP_SHIM_OP_STREAM_QUERY] = shim_op_stream_query,
    [HIP_SHIM_OP_STREAM_SYNCHRONIZE] = shim_op_stream_synchronize,
    [HIP_SHIM_OP_STREAM_WAIT_EVENT] = shim_op_stream_wait_event,
    [HIP_SHIM_OP_DEVICE_GET_STREAM_PRIORITY_RANGE] = shim_op_device_get_stream_priority_range,
    [HIP_SHIM_OP_MEM_GET_INFO] = shim_op_mem_get_info,
};
