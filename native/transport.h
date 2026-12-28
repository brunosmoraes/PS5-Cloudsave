#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Only approved Microsoft and Google services over HTTPS. Never follows redirects.
 * Body may contain binary data. Text replies are always NUL-terminated. */
int cs_request(const char *method,const char *url,const char *headers,const void *body,size_t size,char *reply,size_t capacity);
/* Capture the Location of a Google upload session without following it.
 * The caller must validate its origin and path before making another request. */
int cs_request_location(const char *method,const char *url,const char *headers,const void *body,size_t size,
                        char *reply,size_t capacity,char *location,size_t locationCapacity);
#ifdef __cplusplus
}
#endif
