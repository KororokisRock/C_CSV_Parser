#define _POSIX_C_SOURCE 200809L
#include "parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>

// убираем пробелы с краев строки, чтоб не мешали парсингу
static void trim(char* s) {
    while (isspace((unsigned char)*s)) s++;
    if (*s == 0) return;
    char* e = s + strlen(s) - 1;
    while (e > s && isspace((unsigned char)*e)) e--;
    *(e + 1) = '\0';
}

// сортировка для массива указателей, сравниваем ячейку по строке и колонке
static int cmp_cells(const void* a, const void* b) {
    const Cell* ca = *(const Cell* const*)a;
    const Cell* cb = *(const Cell* const*)b;
    if (ca->row_num != cb->row_num) return ca->row_num - cb->row_num;
    return ca->col_index - cb->col_index;
}

// переводим символ в тип операции, просто маппинг
static OpType char_to_op(char c) {
    if (c == '+') return OP_ADD;
    if (c == '-') return OP_SUB;
    if (c == '*') return OP_MUL;
    return OP_DIV;
}

// ищем ячейку по адресу типа "A1", сначала парсим имя и номера
static Cell* resolve_address(const char* addr, TableContext* ctx) {
    if (!addr || !*addr || !ctx || !ctx->sorted_index || ctx->cell_count == 0) return NULL;

    const char* p = addr;
    while (*p && !isdigit((unsigned char)*p)) p++;
    if (!*p) return NULL;

    char name[128];
    int nlen = (int)(p - addr);
    if (nlen >= 128) nlen = 127;
    memcpy(name, addr, nlen);
    name[nlen] = '\0';

    char* endp;
    errno = 0;
    long rnum = strtol(p, &endp, 10);
    if (errno != 0 || *endp != '\0' || rnum <= 0) return NULL;

    int cidx = -1;
    for (int i = 0; i < ctx->col_count; i++) {
        if (ctx->headers[i] && strcmp(ctx->headers[i], name) == 0) {
            cidx = i;
            break;
        }
    }
    if (cidx == -1) return NULL;

    Cell key;
    key.row_num = (int)rnum;
    key.col_index = cidx;
    
    Cell* key_ptr = &key;
    Cell** found = bsearch(&key_ptr, ctx->sorted_index, ctx->cell_count, sizeof(Cell*), cmp_cells);
    return found ? *found : NULL;
}

int load_csv(const char* filepath, TableContext* ctx) {
    if (!filepath || !ctx) return -1;
    FILE* fp = fopen(filepath, "r");
    if (!fp) return -1;
    memset(ctx, 0, sizeof(TableContext));

    char buf[4096];
    if (!fgets(buf, sizeof(buf), fp)) { fclose(fp); return -1; }
    buf[strcspn(buf, "\r\n")] = '\0';

    // читаем заголовок, пропускаем первую пустую запятую и сохраняем названия
    int h_cap = 16;
    ctx->headers = calloc(h_cap, sizeof(char*));
    if (!ctx->headers) { fclose(fp); return -1; }

    char* p = buf;
    int skip = 1;
    while (*p) {
        char* comma = strchr(p, ',');
        if (comma) *comma = '\0';
        char* tok = p;
        trim(tok);
        if (!skip) {
            if (ctx->col_count >= h_cap) {
                h_cap *= 2;
                ctx->headers = realloc(ctx->headers, h_cap * sizeof(char*));
            }
            ctx->headers[ctx->col_count++] = strdup(tok);
        }
        skip = 0;
        if (comma) p = comma + 1;
        else break;
    }

    int cell_cap = 1024;
    ctx->cells = calloc(cell_cap, sizeof(Cell));
    char** raw_a1 = calloc(cell_cap, sizeof(char*));
    char** raw_a2 = calloc(cell_cap, sizeof(char*));

    // бежим по файлу, разбираем строки и заполняем массив ячеек
    while (fgets(buf, sizeof(buf), fp)) {
        buf[strcspn(buf, "\r\n")] = '\0';
        if (!*buf) continue;

        p = buf;
        char* comma = strchr(p, ',');
        if (!comma) continue;
        *comma = '\0';
        char* rstr = p;
        trim(rstr);
        
        char* endp;
        errno = 0;
        long rnum = strtol(rstr, &endp, 10);
        if (*endp || rnum <= 0) continue;

        p = comma + 1;
        int cidx = 0;
        while (*p) {
            if (ctx->cell_count >= cell_cap) {
                cell_cap *= 2;
                ctx->cells = realloc(ctx->cells, cell_cap * sizeof(Cell));
                raw_a1 = realloc(raw_a1, cell_cap * sizeof(char*));
                raw_a2 = realloc(raw_a2, cell_cap * sizeof(char*));
            }
            comma = strchr(p, ',');
            if (comma) *comma = '\0';
            char* tok = p;
            trim(tok);

            Cell* c = &ctx->cells[ctx->cell_count];
            c->row_num = (int)rnum;
            c->col_index = cidx;
            c->value = 0;
            c->type = CELL_CONST;
            memset(&c->formula, 0, sizeof(c->formula));

            if (*tok == '\0') {
                c->type = CELL_EMPTY;
            } else if (*tok == '=') {
                // если начинается с равно, значит формула, ищем оператор + - * /
                c->type = CELL_FORMULA;
                tok++;
                char* op_ptr = NULL;
                char op_c = 0;
                for (char* s = tok; *s; s++) {
                    if (*s == '+' || *s == '*' || *s == '/') {
                        op_ptr = s; op_c = *s; break;
                    }
                    if (*s == '-' && s != tok && !op_ptr) {
                        op_ptr = s; op_c = *s;
                    }
                }
                
                if (!op_ptr) {
                    c->type = CELL_ERROR;
                } else {
                    c->formula.op = char_to_op(op_c);
                    *op_ptr = '\0';
                    char* a1 = tok; char* a2 = op_ptr + 1;
                    trim(a1); trim(a2);

                    long long v1 = strtoll(a1, &endp, 10);
                    if (*endp == '\0' && endp != a1) {
                        c->formula.arg1_idx = -1;
                        c->formula.arg1_val = v1;
                    } else {
                        c->formula.arg1_idx = -2;
                        raw_a1[ctx->cell_count] = strdup(a1);
                    }

                    long long v2 = strtoll(a2, &endp, 10);
                    if (*endp == '\0' && endp != a2) {
                        c->formula.arg2_idx = -1;
                        c->formula.arg2_val = v2;
                    } else {
                        c->formula.arg2_idx = -2;
                        raw_a2[ctx->cell_count] = strdup(a2);
                    }
                }
            } else {
                long long v = strtoll(tok, &endp, 10);
                if (*endp == '\0' && endp != tok) {
                    c->value = v;
                } else {
                    c->type = CELL_ERROR;
                }
            }
            ctx->cell_count++;
            cidx++;
            if (comma) p = comma + 1;
            else break;
        }
        while (cidx < ctx->col_count) {
            if (ctx->cell_count >= cell_cap) {
                cell_cap *= 2;
                ctx->cells = realloc(ctx->cells, cell_cap * sizeof(Cell));
            }
            Cell* c = &ctx->cells[ctx->cell_count];
            c->row_num = (int)rnum;
            c->col_index = cidx;
            c->type = CELL_EMPTY;
            c->value = 0;
            memset(&c->formula, 0, sizeof(c->formula));
            ctx->cell_count++;
            cidx++;
        }
    }
    fclose(fp);

    if (ctx->cell_count > 0) {
        ctx->sorted_index = malloc(ctx->cell_count * sizeof(Cell*));
        if (!ctx->sorted_index) {
            free(raw_a1);
            free(raw_a2);
            return -1;
        }
        for (int i = 0; i < ctx->cell_count; i++) ctx->sorted_index[i] = &ctx->cells[i];
        qsort(ctx->sorted_index, ctx->cell_count, sizeof(Cell*), cmp_cells);

        // резолвим адреса формул, заменяем сырые строки на индексы массива
        for (int i = 0; i < ctx->cell_count; i++) {
            Cell* c = &ctx->cells[i];
            if (c->type == CELL_FORMULA) {
                if (c->formula.arg1_idx == -2 && raw_a1[i]) {
                    Cell* ref = resolve_address(raw_a1[i], ctx);
                    free(raw_a1[i]);
                    if (!ref) {
                        c->type = CELL_ERROR;
                    } else {
                        c->formula.arg1_idx = (int)(ref - ctx->cells);
                    }
                }
                if (c->type == CELL_FORMULA && c->formula.arg2_idx == -2 && raw_a2[i]) {
                    Cell* ref = resolve_address(raw_a2[i], ctx);
                    free(raw_a2[i]);
                    if (!ref) {
                        c->type = CELL_ERROR;
                    } else {
                        c->formula.arg2_idx = (int)(ref - ctx->cells);
                    }
                }
            }
        }
    }
    free(raw_a1);
    free(raw_a2);
    return 0;
}

// освобождаем всю память, чтоб не было утечек и проблем
void free_context(TableContext* ctx) {
    if (!ctx) return;
    free(ctx->cells);
    free(ctx->sorted_index);
    if (ctx->headers) {
        for (int i = 0; i < ctx->col_count; i++) free(ctx->headers[i]);
        free(ctx->headers);
    }
    free(ctx->indegree);
    if (ctx->dependents) {
        for (int i = 0; i < ctx->cell_count; i++) free(ctx->dependents[i]);
        free(ctx->dependents);
    }
    free(ctx->dep_counts);
    free(ctx->dep_caps);
    free(ctx->queue);
    memset(ctx, 0, sizeof(TableContext));
}