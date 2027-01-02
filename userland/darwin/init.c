/* starts CoreFoundation when it is loaded */
extern void __CFInitialize(void);
__attribute__((constructor)) static void start(void) { __CFInitialize(); }
