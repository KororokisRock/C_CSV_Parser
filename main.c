#include <stdio.h>
#include <stdlib.h>
#include "types.h"
#include "parser.h"
#include "evaluator.h"
#include "printer.h"

int main(int argc, char* argv[]) {
    // проверяем аргументы командной строки, запускаем парсинг потом вычисление и вывод
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <file.csv>\n", argv[0]);
        return 1;
    }

    TableContext ctx;
    if (load_csv(argv[1], &ctx) != 0) {
        fprintf(stderr, "Error: Failed to load or parse file '%s'\n", argv[1]);
        return 1;
    }

    if (evaluate_cells(&ctx) != 0) {
        fprintf(stderr, "Error: Failed to evaluate cells\n");
        free_context(&ctx);
        return 1;
    }

    print_table(&ctx);
    free_context(&ctx);
    return 0;
}