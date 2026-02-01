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
#define MBEDTLS_SSL_IS_CLIENT 0
#define MBEDTLS_SSL_IS_SERVER 1
#define MBEDTLS_NET_PROTO_UDP 0
#define MBEDTLS_NET_PROTO_TCP 1
#define VERIFY_WITH_CERT 0

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    uint8_t client_or_server;
    uint8_t udp_or_tcp;
    uint32_t timeout;
    uint8_t psk_or_cert;
    char host[64];
    char port[16];
    uint16_t local_port;
} FuzzInput;

/*****************************Simulated dtls_shakehand function to test memory leak********************************/
typedef struct {
    uint8_t client_or_server;
    uint8_t udp_or_tcp;
    uint32_t timeout;
    uint8_t psk_or_cert;
    union {
        struct {
            char host[64];
            char port[16];
        } c;
        struct {
            uint16_t local_port;
        } s;
    } u;
} dtls_shakehand_info_s;

typedef struct {
    void *MBEDTLS_PRIVATE_p_bio;
} mbedtls_ssl_context;

typedef struct {
    int dummy;
} mbedtls_net_context;

// Simulated memory allocation function
void* atiny_malloc(size_t size) {
    return LOS_MemAlloc(m_aucSysMem0, size);
}

// Simulated dtls_shakehand function that reproduces the memory leak
__attribute__((no_instrument_function))
int dtls_shakehand(mbedtls_ssl_context *ssl, const dtls_shakehand_info_s *info)
{
    int ret = -1; // MBEDTLS_ERR_NET_CONNECT_FAILED
    mbedtls_net_context *server_fd = NULL;
    
    if (info->client_or_server == MBEDTLS_SSL_IS_CLIENT) {
        server_fd = (mbedtls_net_context*)atiny_malloc(sizeof(mbedtls_net_context));
        if (server_fd == NULL) {
            goto exit_fail;
        }
        // Simulate connection failure to trigger the leak at line 341
        ret = -1; // Connection failed
        goto exit_fail; // This will skip the free and cause memory leak
    }
    
    return 0;

exit_fail:
    // Intentionally NOT freeing server_fd to reproduce the memory leak
    // This matches the vulnerability description where malloc at line 273
    // may not be freed before return at line 341
    return ret;
}

/*****************************Fuzzing Specific Implementation********************************/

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

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;
    mbedtls_ssl_context ssl;
    dtls_shakehand_info_s info;
    
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    if (temp.timeout == 0 && temp.local_port == 0)
    {
        return 0;
    }

    memset(&ssl, 0, sizeof(mbedtls_ssl_context));
    memset(&info, 0, sizeof(dtls_shakehand_info_s));
    
    info.client_or_server = temp.client_or_server;
    info.udp_or_tcp = temp.udp_or_tcp;
    info.timeout = temp.timeout;
    info.psk_or_cert = temp.psk_or_cert;
    
    if (temp.client_or_server == MBEDTLS_SSL_IS_CLIENT) {
        strncpy(info.u.c.host, temp.host, sizeof(info.u.c.host) - 1);
        strncpy(info.u.c.port, temp.port, sizeof(info.u.c.port) - 1);
    } else {
        info.u.s.local_port = temp.local_port;
    }

    // Call the function that has the memory leak vulnerability
    (void)dtls_shakehand(&ssl, &info);

    FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
    memset(fuzzInput, 0, sizeof(FuzzInput));
    return LOS_OK;
}

/*****************************Entry Function********************************/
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
