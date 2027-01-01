#pragma once
#ifndef __ASSEMBLER__
static inline void CRSetCrashLogMessage(const char *m) { (void)m; }
static inline void CRSetCrashLogMessage2(const char *m) { (void)m; }
static inline const char *CRGetCrashLogMessage(void) { return 0; }
#endif
