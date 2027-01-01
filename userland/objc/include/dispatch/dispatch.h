#pragma once
typedef long dispatch_once_t;
typedef void *dispatch_queue_t;
#define DISPATCH_CURRENT_QUEUE_LABEL 0
#ifdef __cplusplus
extern "C"
#endif
const char *dispatch_queue_get_label(dispatch_queue_t);
