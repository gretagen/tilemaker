/* dwindle.c - dwindle layout tree for the tilemaker tiling window manager
 *
 *  Window Maker window manager
 *
 *  Copyright (c) 1997-2003 Alfredo K. Kojima
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License along
 *  with this program; if not, see <https://www.gnu.org/licenses/>.
 */

#include "wconfig.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <X11/Xlib.h>

#include "WindowMaker.h"
#include "dwindle.h"
#include "window.h"

#define DEFAULT_RATIO 0.5f

static WTileNode *make_node(void)
{
    WTileNode *node = wmalloc(sizeof(WTileNode));

    memset(node, 0, sizeof(WTileNode));
    return node;
}

WTileNode *wDwindleLeafForWindow(WWindow *wwin, WTileNode *root)
{
    WTileNode *found;

    if (!root)
        return NULL;

    if (!root->first)
        return (root->wwin == wwin) ? root : NULL;

    found = wDwindleLeafForWindow(wwin, root->first);
    if (found)
        return found;

    return wDwindleLeafForWindow(wwin, root->second);
}

static WTileNode *first_leaf(WTileNode *node)
{
    while (node && node->first)
        node = node->first;

    return node;
}

void wDwindleInsert(WTileNode **root, WWindow *wwin, WWindow *neighbor)
{
    WTileNode *leaf, *split, *newleaf, *parent;

    if (!root)
        return;

    if (!*root) {
        /* first window on this workspace/head: it becomes the root */
        *root = make_node();
        (*root)->wwin = wwin;
        (*root)->ratio = DEFAULT_RATIO;
        return;
    }

    /* ignore windows that are already in the tree */
    if (wDwindleLeafForWindow(wwin, *root))
        return;

    /* split the leaf of the window we opened from, if it is tiled */
    leaf = neighbor ? wDwindleLeafForWindow(neighbor, *root) : NULL;
    if (!leaf)
        leaf = first_leaf(*root);
    if (!leaf || leaf->wwin == wwin)
        return;

    newleaf = make_node();
    newleaf->wwin = wwin;

    split = make_node();
    split->ratio = DEFAULT_RATIO;

    /* dwindle: a wide leaf gets a vertical divider (new window to the
     * right), a tall leaf a horizontal one (new window below) */
    split->dir = (leaf->width >= leaf->height) ? WT_COL_SPLIT : WT_ROW_SPLIT;

    /* replace leaf with the split node in the parent */
    parent = leaf->parent;
    split->parent = parent;
    leaf->parent = split;
    newleaf->parent = split;
    split->first = leaf;
    split->second = newleaf;

    if (!parent)
        *root = split;
    else if (parent->first == leaf)
        parent->first = split;
    else
        parent->second = split;
}

Bool wDwindleRemove(WTileNode **root, WWindow *wwin)
{
    WTileNode *leaf, *parent, *sibling, *grandpa;

    if (!root || !*root)
        return False;

    leaf = wDwindleLeafForWindow(wwin, *root);
    if (!leaf)
        return False;

    parent = leaf->parent;
    if (!parent) {
        /* only window in the tree */
        *root = NULL;
        wfree(leaf);
        return True;
    }

    /* the sibling takes the place of the split node */
    sibling = (parent->first == leaf) ? parent->second : parent->first;
    grandpa = parent->parent;
    sibling->parent = grandpa;

    if (!grandpa)
        *root = sibling;
    else if (grandpa->first == parent)
        grandpa->first = sibling;
    else
        grandpa->second = sibling;

    wfree(parent);
    wfree(leaf);

    return True;
}

void wDwindleFreeTree(WTileNode *root)
{
    if (!root)
        return;

    if (root->first)
        wDwindleFreeTree(root->first);
    if (root->second)
        wDwindleFreeTree(root->second);

    wfree(root);
}

/* ------------------------ directional swap ----------------------------- */

typedef struct {
    WTileNode *target;
    WSwapDir dir;
    WTileNode *best;
    int best_dist;
} SwapSearch;

static void search_neighbor(WTileNode *node, SwapSearch *s)
{
    int qualify = 0;

    if (!node)
        return;

    if (node->first) {
        search_neighbor(node->first, s);
        search_neighbor(node->second, s);
        return;
    }

    if (node == s->target || !node->wwin)
        return;

    {
        int tx = s->target->x + (int) s->target->width / 2;
        int ty = s->target->y + (int) s->target->height / 2;
        int cx = node->x + (int) node->width / 2;
        int cy = node->y + (int) node->height / 2;

        /* the neighbor must overlap the target on the perpendicular
         * axis, i.e. be reachable in a straight line */
        switch (s->dir) {
        case WT_SWAP_LEFT:
            qualify = (cx < tx &&
                       node->y < s->target->y + (int) s->target->height &&
                       node->y + (int) node->height > s->target->y);
            break;
        case WT_SWAP_RIGHT:
            qualify = (cx > tx &&
                       node->y < s->target->y + (int) s->target->height &&
                       node->y + (int) node->height > s->target->y);
            break;
        case WT_SWAP_UP:
            qualify = (cy < ty &&
                       node->x < s->target->x + (int) s->target->width &&
                       node->x + (int) node->width > s->target->x);
            break;
        case WT_SWAP_DOWN:
            qualify = (cy > ty &&
                       node->x < s->target->x + (int) s->target->width &&
                       node->x + (int) node->width > s->target->x);
            break;
        }

        if (qualify) {
            int dx = cx - tx;
            int dy = cy - ty;
            int dist = dx * dx + dy * dy;

            if (dist < s->best_dist) {
                s->best_dist = dist;
                s->best = node;
            }
        }
    }
}

Bool wDwindleSwap(WTileNode *root, WWindow *wwin, WSwapDir dir)
{
    WTileNode *target;
    SwapSearch s;
    WWindow *tmp;

    if (!root || !wwin)
        return False;

    target = wDwindleLeafForWindow(wwin, root);
    if (!target || !target->wwin)
        return False;

    s.target = target;
    s.dir = dir;
    s.best = NULL;
    s.best_dist = 1 << 30;

    search_neighbor(root, &s);

    if (!s.best)
        return False;

    /* exchange the windows between the two leaves; the tree geometry
     * stays as-is, the caller re-applies the layout */
    tmp = target->wwin;
    target->wwin = s.best->wwin;
    s.best->wwin = tmp;

    return True;
}

void wDwindleLayout(WTileNode *node, int x, int y, unsigned int width,
                    unsigned int height, int gap)
{
    unsigned int g, avail, first_size;

    if (!node)
        return;

    node->x = x;
    node->y = y;
    node->width = width;
    node->height = height;

    if (!node->first || !node->second)
        return;

    if (node->dir == WT_COL_SPLIT) {
        g = (width > (unsigned int)(4 * gap + 32)) ? (unsigned int)gap : 0;
        avail = (width > g) ? width - g : width;

        first_size = (unsigned int)(avail * node->ratio + 0.5f);
        if (first_size < 1)
            first_size = 1;
        if (avail > 1 && avail - first_size < 1)
            first_size = avail - 1;

        wDwindleLayout(node->first, x, y, first_size, height, gap);
        wDwindleLayout(node->second, x + (int)first_size + (int)g, y,
                       avail - first_size, height, gap);
    } else {
        g = (height > (unsigned int)(4 * gap + 32)) ? (unsigned int)gap : 0;
        avail = (height > g) ? height - g : height;

        first_size = (unsigned int)(avail * node->ratio + 0.5f);
        if (first_size < 1)
            first_size = 1;
        if (avail > 1 && avail - first_size < 1)
            first_size = avail - 1;

        wDwindleLayout(node->first, x, y, width, first_size, gap);
        wDwindleLayout(node->second, x, y + (int)first_size + (int)g,
                       width, avail - first_size, gap);
    }
}
