#ifndef WOK_RUNTIME_INTERNAL_H
#define WOK_RUNTIME_INTERNAL_H

#include "wok/wokBasic.h"

// Returns true when WOK_OP_<OP> is set to a non-empty value.  In that case
// *out receives the resolved backend and *st the resolution status.
bool wok_runtime_op_override(const wok_runtime *rt, const char *op_name, wok_backend *out, wok_status *st);

#endif // WOK_RUNTIME_INTERNAL_H
