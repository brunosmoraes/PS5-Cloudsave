#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Both functions return an HTTP status or a negative local error.
 * CS_NET_CLOCK means certificate validity dates failed verification. */
enum cs_network_error {
    CS_NET_IO = -1,
    CS_NET_DNS = -2,
    CS_NET_CONNECT = -3,
    CS_NET_TLS = -4,
    CS_NET_CLOCK = -5,
    CS_NET_CERT = -6,
    CS_NET_GOOGLE_ZERO = -7,
    CS_NET_MS_ZERO = -8
};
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
