#ifndef HMBTN_CRASH_LOG_H
#define HMBTN_CRASH_LOG_H
/* Windows: writes crash.log (exception code and code offsets) next to the saves
 * when the game dies. Other platforms: no-op. */
void hmbtn_crash_log_install(void);
#endif
