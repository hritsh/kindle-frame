// Load/save persisted preferences to CFG_PATH.
#ifndef KFRAME_CONFIG_H
#define KFRAME_CONFIG_H

#include "app.h"

// Fill c with defaults.
void config_defaults(config_t *c);

// Load prefs from CFG_PATH into c (defaults first, then override). Missing file
// is fine — c is left at defaults.
void config_load(config_t *c);

// Write c to CFG_PATH (creates CFG_DIR). Returns false on I/O error.
bool config_save(const config_t *c);

#endif
