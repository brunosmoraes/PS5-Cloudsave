#pragma once
#ifdef __cplusplus
extern "C" {
#endif

enum {
    CS_MEDIA_REGISTERED = 0,
    CS_MEDIA_PRESENT = 1,
    CS_MEDIA_APP_ROOT = 100,     /* Cannot open /user/app safely. */
    CS_MEDIA_STATE = 101,        /* Cannot open /data/CloudSave safely. */
    CS_MEDIA_CONFLICT = 102,     /* Title exists with different or incomplete assets. */
    CS_MEDIA_CREATE = 103,       /* Failed to create title or sce_sys directory. */
    CS_MEDIA_WRITE = 104,        /* Failed to write or verify embedded files. */
    CS_MEDIA_INIT = 105,         /* Registration service unavailable. */
    CS_MEDIA_REGISTER = 106,     /* Registration rejected by system. */
    CS_MEDIA_MARKER = 107,       /* Registration receipt unreadable or unwritable. */
    CS_MEDIA_IPMI_LIB = 108,     /* IPMI library unavailable. */
    CS_MEDIA_APP_LIB = 109,      /* App installation library unavailable. */
    CS_MEDIA_INIT_API = 110,     /* Missing initialization function. */
    CS_MEDIA_REGISTER_API = 111, /* Missing single-title registration function. */
    CS_MEDIA_TERM_API = 112      /* Missing termination function. */
};
int cs_install_media(void);

#ifdef __cplusplus
}
#endif
