#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Only HTTP loopback Prospero or HTTPS Microsoft. Never follows redirects.
 * Body may contain binary data. Text replies are always NUL-terminated. */
int cs_request(const char *method,const char *url,const char *headers,const void *body,size_t size,char *reply,size_t capacity);
#ifdef __cplusplus
}
#endif
