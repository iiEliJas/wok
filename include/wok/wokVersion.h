#ifndef WOK_VERSION_H
#define WOK_VERSION_H

// Semantic version of the headers and library in this tree.  Consumers pinned
// to a submodule tag can compare the pieces at compile time and call
// wok_version() when a runtime string is more convenient.
#define WOK_VERSION_MAJOR 0
#define WOK_VERSION_MINOR 1
#define WOK_VERSION_PATCH 0
#define WOK_VERSION_STRING "0.1.0"

#ifdef __cplusplus
extern "C" {
#endif

// Returns WOK_VERSION_STRING.  The pointer is static and must not be freed.
const char *wok_version(void);

#ifdef __cplusplus
}
#endif

#endif // WOK_VERSION_H
