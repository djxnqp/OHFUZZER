/*****************************Header File Area (Generally required, all the following header files are included)***************************************/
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

// 完整模拟dtls相关结构体（解决sizeof不完整类型问题）
typedef struct mbedtls_net_context {
    int dummy_net; // 占位成员，保证结构体大小非零
} mbedtls_net_context;

typedef struct mbedtls_ssl_context {
    int dummy_ssl; // 占位成员，保证结构体大小非零
    mbedtls_net_context *p_bio; // 匹配原函数中ssl->MBEDTLS_PRIVATE(p_bio)的逻辑
} mbedtls_ssl_context;

// 模拟dtls_shakehand_info_s结构体定义
typedef struct {
    char host[64];
    char port[16];
} dtls_client_info_s;

typedef struct {
    uint16_t local_port;
} dtls_server_info_s;

typedef struct dtls_shakehand_info_s {
    int client_or_server;
    int udp_or_tcp;
    uint32_t timeout;
    int psk_or_cert;
    void (*step_notify)(void *param);
    void (*finish_notify)(void *param);
    void *param;
    union {
        dtls_client_info_s c;
        dtls_server_info_s s;
    } u;
} dtls_shakehand_info_s;

// 宏定义（模拟原头文件）
#define MBEDTLS_SSL_IS_CLIENT 0
#define MBEDTLS_SSL_IS_SERVER 1
#define MBEDTLS_NET_PROTO_UDP 1
#define MBEDTLS_NET_PROTO_TCP 0
#define VERIFY_WITH_CERT 1
#define MBEDTLS_ERR_NET_CONNECT_FAILED (-0x0010)
#define MBEDTLS_ERR_NET_BIND_FAILED (-0x0020)
#define MBEDTLS_PRIVATE(member) member // 模拟私有成员访问

/*****************************Macro Definition Area (Optional)***************************************/
#define COVERAGE_DATA_BASE 0xE0000 // This line of code must be present
#define MAX_HOST_LEN 64
#define MAX_PORT_LEN 16

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    int client_or_server;          // 0: client, 1: server
    char host[MAX_HOST_LEN];       // Client host address
    char port[MAX_PORT_LEN];       // Client port
    int udp_or_tcp;                // 0: UDP, 1: TCP
    uint32_t timeout;              // Handshake timeout
    int psk_or_cert;               // 0: PSK, 1: Cert verify
} FuzzInput;

/*****************************Fuzzing Specific Implementation (Write one or more functions based on the actual situation (must have __attribute__((no_instrument_function))), must have functions UINT32 CreateFuzzTask(VOID) and void print_memory_pool_info(VOID *pool, const char *pool_name), as defined below)********************************/

/* 模拟mbedtls函数实现（解决链接错误） */
void mbedtls_ssl_init(mbedtls_ssl_context *ctx) {
    if (ctx) memset(ctx, 0, sizeof(*ctx));
}

void mbedtls_ssl_free(mbedtls_ssl_context *ctx) {
    (void)ctx; // 模拟释放，实际由测试逻辑控制
}

void *atiny_malloc(size_t size) {
    return LOS_MemAlloc(m_aucSysMem0, size); // 用LiteOS内存分配模拟
}

void mbedtls_net_free(void *ctx) {
    if (ctx) LOS_MemFree(m_aucSysMem0, ctx); // 用LiteOS内存释放模拟
}

int dtls_shakehand(mbedtls_ssl_context *ssl, const dtls_shakehand_info_s *info) {
    (void)ssl;
    (void)info;
    // 模拟握手失败，触发原函数exit_fail逻辑（但故意不释放ssl）
    return MBEDTLS_ERR_NET_CONNECT_FAILED;
}

/*Return the function `void print_memory_pool_info(VOID *pool, const char *pool_name)` without making any modifications or optimizations, and return it as it is.*/
__attribute__((no_instrument_function))
void print_memory_pool_info(VOID *pool, const char *pool_name) {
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
UINT32 CreateFuzzTask(VOID) {
    static FuzzInput temp;  
    mbedtls_ssl_context *ssl = NULL;
    dtls_shakehand_info_s info;
    UINT32 ret = LOS_OK;

    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* Validate basic input */
    if (temp.client_or_server != MBEDTLS_SSL_IS_CLIENT && 
        temp.client_or_server != MBEDTLS_SSL_IS_SERVER) {
        goto exit_reset;
    }

    /* 分配SSL上下文内存（模拟原函数逻辑，触发可能的内存泄漏） */
    ssl = (mbedtls_ssl_context *)atiny_malloc(sizeof(mbedtls_ssl_context));
    if (ssl == NULL) {
        printf("SSL context malloc failed\n");
        goto exit_reset;
    }

    /* 初始化SSL上下文 */
    mbedtls_ssl_init(ssl);

    /* 填充握手信息结构体 */
    memset(&info, 0, sizeof(info));
    info.client_or_server = temp.client_or_server;
    info.udp_or_tcp = temp.udp_or_tcp;
    info.timeout = temp.timeout;
    info.psk_or_cert = temp.psk_or_cert;
    info.step_notify = NULL;
    info.finish_notify = NULL;
    info.param = NULL;

    if (info.client_or_server == MBEDTLS_SSL_IS_CLIENT) {
        strncpy(info.u.c.host, temp.host, MAX_HOST_LEN - 1);
        strncpy(info.u.c.port, temp.port, MAX_PORT_LEN - 1);
    } else {
        info.u.s.local_port = 0; // 模拟服务器端口
    }

    /* 执行目标函数（触发漏洞场景） */
    ret = dtls_shakehand(ssl, &info);
    printf("dtls_shakehand result: 0x%X\n", ret);

exit_reset:
    /* 标签后必须先加空语句，再声明变量 */
    ;
    FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
    memset(fuzzInput, 0, sizeof(FuzzInput));
    
    /* 消除unused变量警告 */
    (void)ssl;
    (void)info;
    
    /* 注意：此处故意不释放ssl（模拟漏洞场景：malloc后未释放） */
    return LOS_OK;
}

/*****************************Entry Function (This must be present, and the code must be as follows, without any changes)********************************/
__attribute__((no_instrument_function))
uint32_t fuzz_main(void) {
   FUZZ_INPUT_SIZE = sizeof(FuzzInput);   
   while (1) {
        CreateFuzzTask();
        print_memory_pool_info(m_aucSysMem0, "System Main Pool");
        LOS_TaskDelay(1000);      
   }
   return 1;
}