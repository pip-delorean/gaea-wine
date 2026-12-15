/*
 * Windows PE half of the Wine HIP forwarding shims. Exports the HIP entry
 * points imported by Gaea's HIP backend, logs optional diagnostics, and
 * forwards each call to hip_shim_unix.c through Wine's unixlib mechanism.
 */
#include <windef.h>
#include <winbase.h>
#include <winnls.h>
#include <stdio.h>
#include <stdlib.h>
#include <unixlib.h>
#include "hip_shim.h"

/**
 * Log names for the Unix call opcodes, indexed by enum hip_shim_opcode.
 */
static const char *const shim_op_names[HIP_SHIM_OP_COUNT] = {
    "hipRegisterFatBinary", "hipRegisterFunction", "hipUnregisterFatBinary",
    "hipPushCallConfiguration", "hipPopCallConfiguration", "hipLaunchKernel",
    "hipDeviceCanAccessPeer", "hipDeviceEnablePeerAccess", "hipDriverGetVersion",
    "hipEventCreate", "hipEventDestroy", "hipEventElapsedTime",
    "hipEventQuery", "hipEventRecord", "hipEventSynchronize",
    "hipFree", "hipGetDevice", "hipGetDeviceCount",
    "hipGetDevicePropertiesR0600", "hipHostFree", "hipHostMalloc",
    "hipMalloc", "hipMallocManaged", "hipMemAdvise",
    "hipMemPrefetchAsync", "hipMemcpy2DAsync", "hipMemcpy3DAsync",
    "hipMemcpyAsync", "hipMemsetAsync", "hipModuleGetFunction",
    "hipModuleLaunchKernel", "hipModuleLoadData", "hipModuleUnload",
    "hipPointerGetAttributes", "hipSetDevice", "hipStreamAddCallback",
    "hipStreamCreateWithFlags", "hipStreamCreateWithPriority", "hipStreamDestroy",
    "hipStreamQuery", "hipStreamSynchronize", "hipStreamWaitEvent",
    "hipDeviceGetStreamPriorityRange", "hipMemGetInfo"
};

/**
 * Write a one-time process header with timestamp and command line to the shim log.
 *
 * @param file Open shim log file handle.
 */
static void shim_log_process_header(FILE *file)
{
    static int logged;
    SYSTEMTIME st;
    const wchar_t *cmdline;
    char cmd_utf8[1024];
    int len;

    if (logged)
        return;
    logged = 1;
    GetLocalTime(&st);
    cmdline = GetCommandLineW();
    cmd_utf8[0] = '?';
    cmd_utf8[1] = '\0';
    if (cmdline)
    {
        len = WideCharToMultiByte(CP_UTF8, 0, cmdline, -1, cmd_utf8, sizeof(cmd_utf8), NULL, NULL);
        if (len <= 0)
        {
            cmd_utf8[0] = '?';
            cmd_utf8[1] = '\0';
        }
    }
    fprintf(file, "[%02u:%02u:%02u.%03u] %lu PROC %s\n",
            (unsigned)st.wHour, (unsigned)st.wMinute, (unsigned)st.wSecond, (unsigned)st.wMilliseconds,
            (unsigned long)GetCurrentProcessId(), cmd_utf8);
}

/**
 * Append one timestamped HIP shim call record to the configured log file.
 *
 * @param name HIP entry point name.
 * @param call Argument and result block for the forwarded call.
 */
static void shim_log_call(const char *name, const struct hip_shim_call *call)
{
    const char *path = getenv("GAEA_HIP_SHIM_LOG");
    FILE *file;
    SYSTEMTIME st;

    if (!path)
        return;
    file = fopen(path, "a");
    if (!file)
        return;
    shim_log_process_header(file);
    GetLocalTime(&st);
    fprintf(file, "[%02u:%02u:%02u.%03u] %lu/%lu %s(0x%llx, 0x%llx, 0x%llx, 0x%llx) -> %lld\n",
            (unsigned)st.wHour, (unsigned)st.wMinute, (unsigned)st.wSecond, (unsigned)st.wMilliseconds,
            (unsigned long)GetCurrentProcessId(), (unsigned long)GetCurrentThreadId(), name,
            (unsigned long long)call->a[0], (unsigned long long)call->a[1],
            (unsigned long long)call->a[2], (unsigned long long)call->a[3],
            (long long)call->ret);
    fclose(file);
}

typedef int hip_shim_error_t;

/**
 * Three-dimensional grid or block dimension matching HIP's dim3 layout.
 */
typedef struct {
    unsigned int x;
    unsigned int y;
    unsigned int z;
} hip_shim_dim3;

/**
 * Clear an argument block before filling in a call's arguments.
 *
 * @param call Call block to initialize.
 */
static void shim_init_call(struct hip_shim_call *call)
{
    unsigned int i;

    for (i = 0; i < HIP_SHIM_MAX_ARGS; ++i)
        call->a[i] = 0;
    call->ret = 0;
}

/**
 * Dispatch an argument block to the Unix half with optional pre/post logging.
 *
 * @param opcode Unix call opcode from enum hip_shim_opcode.
 * @param call Argument and result block.
 * @return HIP error code returned by the Unix half.
 */
static hip_shim_error_t shim_dispatch_error(unsigned int opcode, struct hip_shim_call *call)
{
    const char *name = opcode < HIP_SHIM_OP_COUNT ? shim_op_names[opcode] : "unknown";

    shim_log_call(name, call);
    WINE_UNIX_CALL(opcode, call);
    shim_log_call(name, call);
    return (hip_shim_error_t)(int)call->ret;
}

#define SHIM_ARG(call, index, value) ((call).a[(index)] = (uint64_t)(uintptr_t)(value))

__declspec(dllexport) void **__hipRegisterFatBinary(const void *data)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, data);
    WINE_UNIX_CALL(HIP_SHIM_OP_REGISTER_FATBINARY, &call);
    return (void **)(uintptr_t)call.ret;
}

__declspec(dllexport) void __hipRegisterFunction(void **modules, const void *host_function,
                                                 char *device_function,
                                                 const char *device_name,
                                                 unsigned int thread_limit, void *tid, void *bid,
                                                 void *block_dim, void *grid_dim, int *w_size)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, modules);
    SHIM_ARG(call, 1, host_function);
    SHIM_ARG(call, 2, device_function);
    SHIM_ARG(call, 3, device_name);
    call.a[4] = thread_limit;
    SHIM_ARG(call, 5, tid);
    SHIM_ARG(call, 6, bid);
    SHIM_ARG(call, 7, block_dim);
    SHIM_ARG(call, 8, grid_dim);
    SHIM_ARG(call, 9, w_size);
    WINE_UNIX_CALL(HIP_SHIM_OP_REGISTER_FUNCTION, &call);
}

__declspec(dllexport) void __hipUnregisterFatBinary(void **modules)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, modules);
    WINE_UNIX_CALL(HIP_SHIM_OP_UNREGISTER_FATBINARY, &call);
}

__declspec(dllexport) hip_shim_error_t __hipPushCallConfiguration(hip_shim_dim3 grid_dim,
                                                                  hip_shim_dim3 block_dim,
                                                                  size_t shared_mem,
                                                                  void *stream)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    call.a[0] = grid_dim.x;
    call.a[1] = grid_dim.y;
    call.a[2] = grid_dim.z;
    call.a[3] = block_dim.x;
    call.a[4] = block_dim.y;
    call.a[5] = block_dim.z;
    SHIM_ARG(call, 6, shared_mem);
    SHIM_ARG(call, 7, stream);
    return shim_dispatch_error(HIP_SHIM_OP_PUSH_CALL_CONFIGURATION, &call);
}

__declspec(dllexport) hip_shim_error_t __hipPopCallConfiguration(hip_shim_dim3 *grid_dim,
                                                                 hip_shim_dim3 *block_dim,
                                                                 size_t *shared_mem,
                                                                 void **stream)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, grid_dim);
    SHIM_ARG(call, 1, block_dim);
    SHIM_ARG(call, 2, shared_mem);
    SHIM_ARG(call, 3, stream);
    return shim_dispatch_error(HIP_SHIM_OP_POP_CALL_CONFIGURATION, &call);
}

__declspec(dllexport) hip_shim_error_t hipLaunchKernel(const void *function_address,
                                                       hip_shim_dim3 num_blocks,
                                                       hip_shim_dim3 block_dims, void **args,
                                                       size_t shared_mem_bytes, void *stream)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, function_address);
    call.a[1] = num_blocks.x;
    call.a[2] = num_blocks.y;
    call.a[3] = num_blocks.z;
    call.a[4] = block_dims.x;
    call.a[5] = block_dims.y;
    call.a[6] = block_dims.z;
    SHIM_ARG(call, 7, args);
    SHIM_ARG(call, 8, shared_mem_bytes);
    SHIM_ARG(call, 9, stream);
    return shim_dispatch_error(HIP_SHIM_OP_LAUNCH_KERNEL, &call);
}

__declspec(dllexport) hip_shim_error_t hipDeviceCanAccessPeer(int *can_access_peer, int device_id,
                                                              int peer_device_id)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, can_access_peer);
    call.a[1] = (uint64_t)(int64_t)device_id;
    call.a[2] = (uint64_t)(int64_t)peer_device_id;
    return shim_dispatch_error(HIP_SHIM_OP_DEVICE_CAN_ACCESS_PEER, &call);
}

__declspec(dllexport) hip_shim_error_t hipDeviceEnablePeerAccess(int peer_device_id,
                                                                 unsigned int flags)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    call.a[0] = (uint64_t)(int64_t)peer_device_id;
    call.a[1] = flags;
    return shim_dispatch_error(HIP_SHIM_OP_DEVICE_ENABLE_PEER_ACCESS, &call);
}

__declspec(dllexport) hip_shim_error_t hipDeviceGetStreamPriorityRange(int *least_priority,
                                                                       int *greatest_priority)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, least_priority);
    SHIM_ARG(call, 1, greatest_priority);
    return shim_dispatch_error(HIP_SHIM_OP_DEVICE_GET_STREAM_PRIORITY_RANGE, &call);
}

__declspec(dllexport) hip_shim_error_t hipDriverGetVersion(int *driver_version)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, driver_version);
    return shim_dispatch_error(HIP_SHIM_OP_DRIVER_GET_VERSION, &call);
}

__declspec(dllexport) hip_shim_error_t hipEventCreate(void **event)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, event);
    return shim_dispatch_error(HIP_SHIM_OP_EVENT_CREATE, &call);
}

__declspec(dllexport) hip_shim_error_t hipEventDestroy(void *event)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, event);
    return shim_dispatch_error(HIP_SHIM_OP_EVENT_DESTROY, &call);
}

__declspec(dllexport) hip_shim_error_t hipEventElapsedTime(float *ms, void *start, void *stop)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, ms);
    SHIM_ARG(call, 1, start);
    SHIM_ARG(call, 2, stop);
    return shim_dispatch_error(HIP_SHIM_OP_EVENT_ELAPSED_TIME, &call);
}

__declspec(dllexport) hip_shim_error_t hipEventQuery(void *event)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, event);
    return shim_dispatch_error(HIP_SHIM_OP_EVENT_QUERY, &call);
}

__declspec(dllexport) hip_shim_error_t hipEventRecord(void *event, void *stream)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, event);
    SHIM_ARG(call, 1, stream);
    return shim_dispatch_error(HIP_SHIM_OP_EVENT_RECORD, &call);
}

__declspec(dllexport) hip_shim_error_t hipEventSynchronize(void *event)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, event);
    return shim_dispatch_error(HIP_SHIM_OP_EVENT_SYNCHRONIZE, &call);
}

__declspec(dllexport) hip_shim_error_t hipFree(void *ptr)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, ptr);
    return shim_dispatch_error(HIP_SHIM_OP_FREE, &call);
}

__declspec(dllexport) hip_shim_error_t hipGetDevice(int *device_id)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, device_id);
    return shim_dispatch_error(HIP_SHIM_OP_GET_DEVICE, &call);
}

__declspec(dllexport) hip_shim_error_t hipGetDeviceCount(int *count)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, count);
    return shim_dispatch_error(HIP_SHIM_OP_GET_DEVICE_COUNT, &call);
}

__declspec(dllexport) hip_shim_error_t hipGetDevicePropertiesR0600(void *prop, int device_id)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, prop);
    call.a[1] = (uint64_t)(int64_t)device_id;
    return shim_dispatch_error(HIP_SHIM_OP_GET_DEVICE_PROPERTIES_R0600, &call);
}

__declspec(dllexport) hip_shim_error_t hipHostFree(void *ptr)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, ptr);
    return shim_dispatch_error(HIP_SHIM_OP_HOST_FREE, &call);
}

__declspec(dllexport) hip_shim_error_t hipHostMalloc(void **ptr, size_t size, unsigned int flags)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, ptr);
    SHIM_ARG(call, 1, size);
    call.a[2] = flags;
    return shim_dispatch_error(HIP_SHIM_OP_HOST_MALLOC, &call);
}

__declspec(dllexport) hip_shim_error_t hipMalloc(void **ptr, size_t size)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, ptr);
    SHIM_ARG(call, 1, size);
    return shim_dispatch_error(HIP_SHIM_OP_MALLOC, &call);
}

__declspec(dllexport) hip_shim_error_t hipMallocManaged(void **ptr, size_t size, unsigned int flags)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, ptr);
    SHIM_ARG(call, 1, size);
    call.a[2] = flags;
    return shim_dispatch_error(HIP_SHIM_OP_MALLOC_MANAGED, &call);
}

__declspec(dllexport) hip_shim_error_t hipMemAdvise(const void *dev_ptr, size_t count, int advice,
                                                     int device_id)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, dev_ptr);
    SHIM_ARG(call, 1, count);
    call.a[2] = (uint64_t)(int64_t)advice;
    call.a[3] = (uint64_t)(int64_t)device_id;
    return shim_dispatch_error(HIP_SHIM_OP_MEM_ADVISE, &call);
}

__declspec(dllexport) hip_shim_error_t hipMemGetInfo(size_t *free_bytes, size_t *total_bytes)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, free_bytes);
    SHIM_ARG(call, 1, total_bytes);
    return shim_dispatch_error(HIP_SHIM_OP_MEM_GET_INFO, &call);
}

__declspec(dllexport) hip_shim_error_t hipMemPrefetchAsync(const void *dev_ptr, size_t count,
                                                            int device_id, void *stream)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, dev_ptr);
    SHIM_ARG(call, 1, count);
    call.a[2] = (uint64_t)(int64_t)device_id;
    SHIM_ARG(call, 3, stream);
    return shim_dispatch_error(HIP_SHIM_OP_MEM_PREFETCH_ASYNC, &call);
}

__declspec(dllexport) hip_shim_error_t hipMemcpy2DAsync(void *dst, size_t dpitch, const void *src,
                                                         size_t spitch, size_t width, size_t height,
                                                         int kind, void *stream)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, dst);
    SHIM_ARG(call, 1, dpitch);
    SHIM_ARG(call, 2, src);
    SHIM_ARG(call, 3, spitch);
    SHIM_ARG(call, 4, width);
    SHIM_ARG(call, 5, height);
    call.a[6] = (uint64_t)(int64_t)kind;
    SHIM_ARG(call, 7, stream);
    return shim_dispatch_error(HIP_SHIM_OP_MEMCPY_2D_ASYNC, &call);
}

__declspec(dllexport) hip_shim_error_t hipMemcpy3DAsync(const void *copy_params, void *stream)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, copy_params);
    SHIM_ARG(call, 1, stream);
    return shim_dispatch_error(HIP_SHIM_OP_MEMCPY_3D_ASYNC, &call);
}

__declspec(dllexport) hip_shim_error_t hipMemcpyAsync(void *dst, const void *src, size_t size_bytes,
                                                       int kind, void *stream)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, dst);
    SHIM_ARG(call, 1, src);
    SHIM_ARG(call, 2, size_bytes);
    call.a[3] = (uint64_t)(int64_t)kind;
    SHIM_ARG(call, 4, stream);
    return shim_dispatch_error(HIP_SHIM_OP_MEMCPY_ASYNC, &call);
}

__declspec(dllexport) hip_shim_error_t hipMemsetAsync(void *dst, int value, size_t size_bytes,
                                                       void *stream)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, dst);
    call.a[1] = (uint64_t)(int64_t)value;
    SHIM_ARG(call, 2, size_bytes);
    SHIM_ARG(call, 3, stream);
    return shim_dispatch_error(HIP_SHIM_OP_MEMSET_ASYNC, &call);
}

__declspec(dllexport) hip_shim_error_t hipModuleGetFunction(void **function, void *module,
                                                             const char *name)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, function);
    SHIM_ARG(call, 1, module);
    SHIM_ARG(call, 2, name);
    return shim_dispatch_error(HIP_SHIM_OP_MODULE_GET_FUNCTION, &call);
}

__declspec(dllexport) hip_shim_error_t hipModuleLaunchKernel(void *function, unsigned int grid_x,
                                                              unsigned int grid_y,
                                                              unsigned int grid_z,
                                                              unsigned int block_x,
                                                              unsigned int block_y,
                                                              unsigned int block_z,
                                                              unsigned int shared_mem_bytes,
                                                              void *stream, void **kernel_params,
                                                              void **extra)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, function);
    call.a[1] = grid_x;
    call.a[2] = grid_y;
    call.a[3] = grid_z;
    call.a[4] = block_x;
    call.a[5] = block_y;
    call.a[6] = block_z;
    call.a[7] = shared_mem_bytes;
    SHIM_ARG(call, 8, stream);
    SHIM_ARG(call, 9, kernel_params);
    SHIM_ARG(call, 10, extra);
    return shim_dispatch_error(HIP_SHIM_OP_MODULE_LAUNCH_KERNEL, &call);
}

__declspec(dllexport) hip_shim_error_t hipModuleLoadData(void **module, const void *image)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, module);
    SHIM_ARG(call, 1, image);
    return shim_dispatch_error(HIP_SHIM_OP_MODULE_LOAD_DATA, &call);
}

__declspec(dllexport) hip_shim_error_t hipModuleUnload(void *module)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, module);
    return shim_dispatch_error(HIP_SHIM_OP_MODULE_UNLOAD, &call);
}

__declspec(dllexport) hip_shim_error_t hipPointerGetAttributes(void *attributes, const void *ptr)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, attributes);
    SHIM_ARG(call, 1, ptr);
    return shim_dispatch_error(HIP_SHIM_OP_POINTER_GET_ATTRIBUTES, &call);
}

__declspec(dllexport) hip_shim_error_t hipSetDevice(int device_id)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    call.a[0] = (uint64_t)(int64_t)device_id;
    return shim_dispatch_error(HIP_SHIM_OP_SET_DEVICE, &call);
}

__declspec(dllexport) hip_shim_error_t hipStreamAddCallback(void *stream, void *callback,
                                                             void *user_data, unsigned int flags)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, stream);
    SHIM_ARG(call, 1, callback);
    SHIM_ARG(call, 2, user_data);
    call.a[3] = flags;
    return shim_dispatch_error(HIP_SHIM_OP_STREAM_ADD_CALLBACK, &call);
}

__declspec(dllexport) hip_shim_error_t hipStreamCreateWithFlags(void **stream, unsigned int flags)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, stream);
    call.a[1] = flags;
    return shim_dispatch_error(HIP_SHIM_OP_STREAM_CREATE_WITH_FLAGS, &call);
}

__declspec(dllexport) hip_shim_error_t hipStreamCreateWithPriority(void **stream, unsigned int flags,
                                                                    int priority)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, stream);
    call.a[1] = flags;
    call.a[2] = (uint64_t)(int64_t)priority;
    return shim_dispatch_error(HIP_SHIM_OP_STREAM_CREATE_WITH_PRIORITY, &call);
}

__declspec(dllexport) hip_shim_error_t hipStreamDestroy(void *stream)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, stream);
    return shim_dispatch_error(HIP_SHIM_OP_STREAM_DESTROY, &call);
}

__declspec(dllexport) hip_shim_error_t hipStreamQuery(void *stream)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, stream);
    return shim_dispatch_error(HIP_SHIM_OP_STREAM_QUERY, &call);
}

__declspec(dllexport) hip_shim_error_t hipStreamSynchronize(void *stream)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, stream);
    return shim_dispatch_error(HIP_SHIM_OP_STREAM_SYNCHRONIZE, &call);
}

__declspec(dllexport) hip_shim_error_t hipStreamWaitEvent(void *stream, void *event,
                                                           unsigned int flags)
{
    struct hip_shim_call call;
    shim_init_call(&call);
    SHIM_ARG(call, 0, stream);
    SHIM_ARG(call, 1, event);
    call.a[2] = flags;
    return shim_dispatch_error(HIP_SHIM_OP_STREAM_WAIT_EVENT, &call);
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    (void)instance;
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        if (__wine_init_unix_call() != 0)
            return FALSE;
    }
    return TRUE;
}
