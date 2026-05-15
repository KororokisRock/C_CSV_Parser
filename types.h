#ifndef TYPES_H
#define TYPES_H
// тут все типы и структуры для ячеек и таблицы, храним данные ячейки и формулы
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#define MAX_COL_NAME 128
typedef enum {
    CELL_CONST,
    CELL_FORMULA,
    CELL_ERROR,
    CELL_EMPTY
} CellType;
typedef enum {
    OP_ADD,
    OP_SUB,
    OP_MUL,
    OP_DIV
} OpType;
typedef struct {
    OpType op;
    int arg1_idx;
    int64_t arg1_val;
    int arg2_idx;
    int64_t arg2_val;
} FormulaData;
typedef struct {
    int row_num;
    int col_index;
    FormulaData formula;
    int64_t value;
    CellType type;
} Cell;
typedef struct {
    Cell* cells;
    int cell_count;
    Cell** sorted_index;
    char** headers;
    int col_count;
    int* indegree;
    int** dependents;
    int* dep_counts;
    int* dep_caps;
    int* queue;
    int queue_head;
    int queue_tail;
} TableContext;
#endif