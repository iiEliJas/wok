#ifndef WOK_H
#define WOK_H

/*
 * Umbrella header.  Include the individual headers if you want a smaller
 * dependency surface; this is for applications that use several modules.
 *
 * wokTest.h is included for convenience in test programs.  Library code
 * should include the module it needs instead.
 */
#include "wok/wokBasic.h"
#include "wok/wokArena.h"
#include "wok/wokDtype.h"
#include "wok/wokTensor.h"
#include "wok/wokParity.h"
#include "wok/wokBench.h"
#include "wok/wokTest.h"

#endif // WOK_H
