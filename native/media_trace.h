#pragma once
#ifdef __cplusplus
extern "C" {
#endif

/* Only static stage names and numeric results belong in the installer log. */
void cs_media_trace(const char *stage, int code);

#ifdef __cplusplus
}
#endif
