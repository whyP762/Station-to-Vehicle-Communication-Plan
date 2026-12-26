#ifndef __APP_HTTP_H__
#define __APP_HTTP_H__

#include "esp_http_server.h"

/*
 * 路由表 X-Macro：新增接口只需要加一行
 * X(URI, HTTP_METHOD, HANDLER_FUNC)
 */
#define APP_HTTP_SERVER_LIST(X)                  \
    X("/",             HTTP_GET,  index_get_handler)      \
    X("/status",       HTTP_GET,  status_get_handler)     \
    X("/debug",        HTTP_GET,  debug_page_handler)     \
    X("/debug",        HTTP_POST, debug_post_handler)     \
    X("/debug/info",   HTTP_GET,  debug_info_handler)     \
    X("/debug/config", HTTP_GET,  debug_config_handler)

void app_http_init(void);

/* 主循环调用：处理 /debug 保存后的延迟复位 */
void app_http_poll(void);

#endif // !__APP_HTTP_H__
