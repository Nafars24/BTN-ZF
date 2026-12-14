#ifndef HMBTN_UPDATER_H
#define HMBTN_UPDATER_H
#include <stdbool.h>
/* Windows only. Compares this build with the rolling GitHub release "latest" and, if the
 * player agrees, downloads and runs the new installer silently, then relaunches the game.
 * Returns true when the installer was started and the caller must exit now. */
bool hmbtn_updater_check_and_install(void);
#endif
