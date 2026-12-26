#ifndef PROCESSIK_SEARCH_H
#define PROCESSIK_SEARCH_H

#include <stdbool.h>

#include "process.h"

#define SEARCH_QUERY_SIZE 32

bool search_matches(const Process *process, const char *query);

#endif
