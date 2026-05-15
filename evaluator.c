#include "evaluator.h"
#include <stdlib.h>
#include <stdbool.h>
#include <limits.h>

// безопасная математика, проверяем чтоб не было переполнения int64_t, а то всё сломаеться
static bool safe_add(int64_t a, int64_t b, int64_t* out) {
    if ((b > 0 && a > LLONG_MAX - b) || (b < 0 && a < LLONG_MIN - b)) return false;
    *out = a + b;
    return true;
}

static bool safe_sub(int64_t a, int64_t b, int64_t* out) {
    if ((b < 0 && a > LLONG_MAX + b) || (b > 0 && a < LLONG_MIN + b)) return false;
    *out = a - b;
    return true;
}

static bool safe_mul(int64_t a, int64_t b, int64_t* out) {
    if (a == 0 || b == 0) { *out = 0; return true; }
    if (a > 0) {
        if (b > 0) { if (a > LLONG_MAX / b) return false; }
        else { if (b < LLONG_MIN / a) return false; }
    } else {
        if (b > 0) { if (a < LLONG_MIN / b) return false; }
        else { if (b < LLONG_MAX / a) return false; }
    }
    *out = a * b;
    return true;
}

static bool safe_div(int64_t a, int64_t b, int64_t* out) {
    if (b == 0) return false;
    if (a == LLONG_MIN && b == -1) return false;
    *out = a / b;
    return true;
}

static bool safe_arith(int64_t a, int64_t b, OpType op, int64_t* out) {
    switch(op) {
        case OP_ADD: return safe_add(a, b, out);
        case OP_SUB: return safe_sub(a, b, out);
        case OP_MUL: return safe_mul(a, b, out);
        case OP_DIV: return safe_div(a, b, out);
    }
    return false;
}

int evaluate_cells(TableContext* ctx) {
    if (!ctx || !ctx->cells) return -1;

    ctx->indegree = calloc(ctx->cell_count, sizeof(int));
    ctx->dependents = calloc(ctx->cell_count, sizeof(int*));
    ctx->dep_counts = calloc(ctx->cell_count, sizeof(int));
    ctx->dep_caps = calloc(ctx->cell_count, sizeof(int));
    ctx->queue = malloc(ctx->cell_count * sizeof(int));
    if (!ctx->indegree || !ctx->dependents || !ctx->dep_counts || !ctx->dep_caps || !ctx->queue) return -1;

    ctx->queue_head = 0;
    ctx->queue_tail = 0;

    for (int i = 0; i < ctx->cell_count; i++) {
        ctx->dep_caps[i] = 4;
        ctx->dependents[i] = malloc(ctx->dep_caps[i] * sizeof(int));
        if (!ctx->dependents[i]) return -1;
    }

    // строим граф зависимостей, считаем indegree для каждой формулы
    for (int i = 0; i < ctx->cell_count; i++) {
        if (ctx->cells[i].type == CELL_FORMULA) {
            if (ctx->cells[i].formula.arg1_idx >= 0) {
                int src = ctx->cells[i].formula.arg1_idx;
                if (src >= ctx->cell_count || ctx->cells[src].type == CELL_ERROR) {
                    ctx->cells[i].type = CELL_ERROR;
                } else if (ctx->cells[src].type != CELL_EMPTY) {
                    ctx->indegree[i]++;
                    if (ctx->dep_counts[src] == ctx->dep_caps[src]) {
                        ctx->dep_caps[src] *= 2;
                        ctx->dependents[src] = realloc(ctx->dependents[src], ctx->dep_caps[src] * sizeof(int));
                    }
                    ctx->dependents[src][ctx->dep_counts[src]++] = i;
                }
            }
            if (ctx->cells[i].type == CELL_FORMULA && ctx->cells[i].formula.arg2_idx >= 0) {
                int src = ctx->cells[i].formula.arg2_idx;
                if (src >= ctx->cell_count || ctx->cells[src].type == CELL_ERROR) {
                    ctx->cells[i].type = CELL_ERROR;
                } else if (ctx->cells[src].type != CELL_EMPTY) {
                    ctx->indegree[i]++;
                    if (ctx->dep_counts[src] == ctx->dep_caps[src]) {
                        ctx->dep_caps[src] *= 2;
                        ctx->dependents[src] = realloc(ctx->dependents[src], ctx->dep_caps[src] * sizeof(int));
                    }
                    ctx->dependents[src][ctx->dep_counts[src]++] = i;
                }
            }
        }
    }

    // заполняем очередь ячейками где indegree 0, готово к вычислению
    for (int i = 0; i < ctx->cell_count; i++) {
        if (ctx->indegree[i] == 0 && ctx->cells[i].type != CELL_ERROR) {
            ctx->queue[ctx->queue_tail++] = i;
        }
    }

    // алгоритм Кана, берем ячейки с indegree 0 и вычисляем значения
    while (ctx->queue_head < ctx->queue_tail) {
        int u = ctx->queue[ctx->queue_head++];
        if (ctx->cells[u].type == CELL_FORMULA) {
            int64_t v1, v2;
            bool err = false;

            if (ctx->cells[u].formula.arg1_idx >= 0) {
                int src = ctx->cells[u].formula.arg1_idx;
                if (ctx->cells[src].type == CELL_ERROR) err = true;
                else v1 = ctx->cells[src].value;
            } else {
                v1 = ctx->cells[u].formula.arg1_val;
            }

            if (!err && ctx->cells[u].formula.arg2_idx >= 0) {
                int src = ctx->cells[u].formula.arg2_idx;
                if (ctx->cells[src].type == CELL_ERROR) err = true;
                else v2 = ctx->cells[src].value;
            } else if (!err) {
                v2 = ctx->cells[u].formula.arg2_val;
            }

            if (!err) {
                if (!safe_arith(v1, v2, ctx->cells[u].formula.op, &ctx->cells[u].value)) {
                    err = true;
                }
            }

            if (err) {
                ctx->cells[u].type = CELL_ERROR;
            } else {
                ctx->cells[u].type = CELL_CONST;
            }
        }
        for (int k = 0; k < ctx->dep_counts[u]; k++) {
            int v = ctx->dependents[u][k];
            ctx->indegree[v]--;
            if (ctx->indegree[v] == 0 && ctx->cells[v].type != CELL_ERROR) {
                ctx->queue[ctx->queue_tail++] = v;
            }
        }
    }

    // если после очереди остались indegree > 0, значит цикл, ставим ошибку
    for (int i = 0; i < ctx->cell_count; i++) {
        if (ctx->indegree[i] > 0 && ctx->cells[i].type != CELL_ERROR) {
            ctx->cells[i].type = CELL_ERROR;
        }
    }

    return 0;
}