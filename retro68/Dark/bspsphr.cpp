// Thief PPC: src\portal\bspsphr.c (Dromed.exe module bspsphr.obj): the
// cells of the world rep a sphere touches, found by walking the BSP tree.
// The result need not be one connected space (terrain between the cells
// is not checked). C in the original, C++ here for the shared wrdb.h.

#include "wrdb.h"

#define MAX_STACK_SIZE 200

// Dromed.exe 0x00546EA0
int portal_cells_intersecting_sphere(Location *loc, float radius, int *outputList)
{
    const wrBspNode *stack[MAX_STACK_SIZE];
    const PortalCell *cell;
    int stackPos, numCells = 0, i;
    float dist;
    mxs_vector center = loc->vec;

    if (loc->cell == CELL_INVALID && ComputeCellForLocation(loc) == CELL_INVALID)
        return 0;
    // All of the sphere in the location's cell: just that one.
    cell = wr_cell[loc->cell];
    for (i = 0; i < cell->num_planes; ++i) {
        if (PortalDistPointFromPlane(&cell->plane_list[i], &center) < radius)
            break;
    }
    if (i == cell->num_planes) {
        outputList[0] = loc->cell;
        return 1;
    }
    if (g_wrBspTree == NULL)
        return 0;
    stackPos = 0;
    stack[0] = g_wrBspTree;
    while (stackPos != -1) {
        const wrBspNode *node = stack[stackPos--];

        if (wrBspFlags(node) & WRBSP_LEAF) {
            if (node->inside_index != (ulong)-1 && node->inside_index != WRBSP_INVALID) {
                if (numCells == BSPSPHR_OUTPUT_LIMIT - 1)
                    return numCells;
                outputList[numCells++] = (int)node->inside_index;
            }
            continue;
        }
        dist = PortalDistPointFromPlane(node->plane, &center);
        if (wrBspFlags(node) & WRBSP_REVERSED)
            dist = -dist;
        if (dist > -radius && node->inside_index != WRBSP_INVALID && stackPos < MAX_STACK_SIZE - 1)
            stack[++stackPos] = &g_wrBspTree[node->inside_index];
        if (dist < radius && node->outside_index != WRBSP_INVALID && stackPos < MAX_STACK_SIZE - 1)
            stack[++stackPos] = &g_wrBspTree[node->outside_index];
    }
    return numCells;
}
