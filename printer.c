#include "printer.h"
#include <stdio.h>

void print_table(TableContext* ctx) {
    if (!ctx) return;
    // печатаем заголовок с запятой в начале, как в задании
    printf(",");
    for (int i = 0; i < ctx->col_count; i++) {
        printf("%s%s", ctx->headers[i], (i == ctx->col_count - 1) ? "" : ",");
    }
    printf("\n");

    if (ctx->cell_count == 0) return;

    int cur_row = ctx->cells[0].row_num;
    printf("%d", cur_row);

    // идем по ячейкам, меняем строку когда номер меняется то выводим перенос
    for (int i = 0; i < ctx->cell_count; i++) {
        if (ctx->cells[i].row_num != cur_row) {
            printf("\n%d", ctx->cells[i].row_num);
            cur_row = ctx->cells[i].row_num;
        }
        printf(",");
        // проверяем тип ячейки и печатаем значение или ошибку
        if (ctx->cells[i].type == CELL_ERROR) {
            printf("error");
        } else if (ctx->cells[i].type != CELL_EMPTY) {
            printf("%lld", (long long)ctx->cells[i].value);
        }
    }
    printf("\n");
}