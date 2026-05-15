#ifndef PARSER_H
#define PARSER_H
#include "types.h"

int load_csv(const char* filepath, TableContext* ctx);
void free_context(TableContext* ctx);

#endif