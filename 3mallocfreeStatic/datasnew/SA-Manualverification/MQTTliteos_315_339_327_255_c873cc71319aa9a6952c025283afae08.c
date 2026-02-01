/*****************************Header File Area (required, all the following header files are included)***************************************/
#include "my_fuzz.h"
#include "los_task.h"
#include <string.h>
#include "los_ramfs.h"
#include "cJSON.h"
#include <unistd.h>
#include <crypt.h>
#include <wchar.h>
#include "los_memory.h"
#include "los_sys.h"
/*****************************Macro Definition Area (Optional)***************************************/
#define COVERAGE_DATA_BASE 0xE0000 // This line of code must be present
#define MAX_ADDR_LEN 256
#define MAX_PORT_STR_LEN 16

/* Define necessary types and constants to avoid external dependencies */
typedef enum {
    MQTT_SECURITY_TYPE_NONE = 0,
    MQTT_SECURITY_TYPE_PSK,
    MQTT_SECURITY_TYPE_CA
} mqtt_security_type_e;

typedef struct {
    mqtt_security_type_e security_type;
} mqtt_security_info_s;

typedef struct atiny_net_context {
    void *dummy;
} atiny_net_context;

typedef struct Network {
    void *ctx;
    mqtt_security_info_s* (*get_security_info)(void* param);
    void *param;
} Network;

typedef enum {
    ATINY_PROTO_TCP = 0
} atiny_proto_e;

#define ATINY_NET_OK 0
#define ATINY_NET_ERR -1

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    char addr[MAX_ADDR_LEN];
    int port;
    int security_type;
    int nameLen;
} FuzzInput;

/*****************************Fuzzing Specific Implementation (Write one or more functions based on the actual situation (must have __attribute__((no_instrument_function))), must have functions UINT32 CreateFuzzTask(VOID) and void print_memory_pool_info(VOID *pool, const char *pool_name), as defined below)********************************/

/*Return the function `void print_memory_pool_info(VOID *pool, const char *pool_name)` without making any modifications or optimizations, and return it as it is.*/
__attribute__((no_instrument_function))
void print_memory_pool_info(VOID *pool, const char *pool_name)
{
    UINT32 ret;
    LOS_MEM_POOL_STATUS status = {0};
    
    if (pool == NULL) {
        pool = m_aucSysMem0; 
    }
    
    ret = LOS_MemInfoGet(pool, &status);
    if (ret != LOS_OK) {
        printf("Get memory info failed for pool %s\n", pool_name);
        return;
    }
    
    printf("=== Memory Pool: %s ===\n", pool_name);
    printf("Total Used Size:    %u bytes\n", status.uwTotalUsedSize);
    printf("Total Free Size:    %u bytes\n", status.uwTotalFreeSize);
    printf("Max Free Node Size: %u bytes\n", status.uwMaxFreeNodeSize);
    printf("Used Node Number:   %u\n", status.uwUsedNodeNum);
    printf("Free Node Number:   %u\n", status.uwFreeNodeNum);
    
    UINT32 totalSize = status.uwTotalUsedSize + status.uwTotalFreeSize;
    if (totalSize > 0) {
        printf("Memory Usage:       %.2f%%\n", 
               (float)status.uwTotalUsedSize * 100 / totalSize);
    }
    
#ifdef LOSCFG_MEM_TASK_STAT
    printf("Usage Water Line:   %u bytes\n", status.uwUsageWaterLine);
#endif
    printf("\n");
}

/* Stub functions to avoid external dependencies */
__attribute__((no_instrument_function))
void* atiny_malloc(size_t size)
{
    return LOS_MemAlloc(m_aucSysMem0, size);
}

__attribute__((no_instrument_function))
int atiny_net_connect(atiny_net_context *ctx, char *addr, char *port_str, atiny_proto_e proto)
{
    /* Stub implementation - always return success to test the memory leak path */
    return 0;
}

__attribute__((no_instrument_function))
mqtt_security_info_s* get_security_info_stub(void* param)
{
    static mqtt_security_info_s security_info;
    security_info.security_type = MQTT_SECURITY_TYPE_NONE;
    return &security_info;
}

__attribute__((no_instrument_function))
int los_mqtt_tls_connect(Network *n, char *addr, int port)
{
    /* Stub implementation to avoid TLS dependencies */
    printf("los_mqtt_tls_connect stub called\n");
    return -1;
}

/* The actual vulnerable function being tested */
__attribute__((no_instrument_function))
int los_mqtt_connect(Network *n, char *addr, int port)
{
    char port_str[16];
    
    (void)snprintf(port_str, sizeof(port_str), "%u", port);
    port_str[sizeof(port_str) - 1] = '\0';
    
    atiny_net_context *ctx = (atiny_net_context*)atiny_malloc(sizeof(atiny_net_context));
    int ret = atiny_net_connect(ctx, addr, port_str, ATINY_PROTO_TCP);
    
    if (ret == -1) {
        printf("atiny_net_connect fail\n");
        return ATINY_NET_ERR;
    } else {
        n->ctx = (void*)ctx;
    }
    
    return ATINY_NET_OK;
}

/* Simplified NetworkConnect implementation */
__attribute__((no_instrument_function))
int NetworkConnect_stub(Network *n, char *addr, int port)
{
    int ret = -1;
    mqtt_security_info_s *info = NULL;
    
    if ((n == NULL) || (addr == NULL)) {
        printf("invalid params.\n");
        return -1;
    }
    
    info = n->get_security_info(n->param);
    switch (info->security_type) {
        case MQTT_SECURITY_TYPE_NONE:
            /* Directly test the vulnerable function los_mqtt_connect */
            ret = los_mqtt_connect(n, addr, port);
            break;
        case MQTT_SECURITY_TYPE_PSK:
        case MQTT_SECURITY_TYPE_CA:
            ret = los_mqtt_tls_connect(n, addr, port);
            break;
        default:
            printf("unknow proto : %d\n", info->security_type);
            break;
    }
    
    return ret;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    /* Local variable definition (optional) */
    static FuzzInput temp;  
    Network network;
    int ret;
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.nameLen == 0 && temp.port == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    network.get_security_info = get_security_info_stub;
    network.param = NULL;
    network.ctx = NULL;
    
    /* Ensure null-terminated string */
    if (temp.nameLen > 0 && temp.nameLen < MAX_ADDR_LEN) {
        temp.addr[temp.nameLen] = '\0';
    } else {
        temp.addr[MAX_ADDR_LEN - 1] = '\0';
    }
    
    /* Execution (required, write based on actual situation) */
    ret = NetworkConnect_stub(&network, temp.addr, temp.port);
    
    printf("NetworkConnect returned: %d\n", ret);
    
    /*At any time when ending, the following two lines of code must be executed to notify the test case generator that the current test has ended*/
    FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
    memset(fuzzInput, 0, sizeof(FuzzInput));
    
    return LOS_OK;
}

/*****************************Entry Function (This must be present, and the code must be as follows, without any changes)********************************/
__attribute__((no_instrument_function))
uint32_t fuzz_main(void)
{
   FUZZ_INPUT_SIZE = sizeof(FuzzInput);   
   while (1) {
        CreateFuzzTask();
        print_memory_pool_info(m_aucSysMem0, "System Main Pool");
        LOS_TaskDelay(1000);      
   }
   return 1;
}
